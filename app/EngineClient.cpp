#include "EngineClient.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QMetaObject>
#include <QPointer>
#include <QTimer>

namespace {

constexpr int kMaxProtocolLine = 8 * 1024 * 1024;
constexpr qint64 kRequestTimeoutMs = 95000;

#ifdef Q_OS_WIN
constexpr auto kEngineName = "snail-engine.exe";
#else
constexpr auto kEngineName = "snail-engine";
#endif

} // namespace

EngineClient::EngineClient(QObject *parent)
    : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::SeparateChannels);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &EngineClient::onReadyReadStdout);
    connect(&m_process, &QProcess::readyReadStandardError, this, &EngineClient::onReadyReadStderr);
    connect(&m_process, &QProcess::finished, this, &EngineClient::onFinished);
    connect(&m_process, &QProcess::errorOccurred, this, &EngineClient::onErrorOccurred);
    m_timeoutSweep.setInterval(5000);
    connect(&m_timeoutSweep, &QTimer::timeout, this, [this]() {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QList<qint64> expired;
        for (auto it = m_pending.constBegin(); it != m_pending.constEnd(); ++it) {
            if (it->expiresAtMs <= now) {
                expired.push_back(it.key());
            }
        }
        QVector<RpcCallback> callbacks;
        callbacks.reserve(expired.size());
        for (qint64 id : expired) {
            const auto it = m_pending.find(id);
            if (it != m_pending.end()) {
                callbacks.push_back(std::move(it->callback));
                m_pending.erase(it);
            }
        }
        for (const RpcCallback &callback : callbacks) {
            if (callback) {
                callback(QJsonValue(), RpcError{true, QStringLiteral("timeout"),
                                                tr("The audio engine did not answer in time."), true});
            }
        }
        if (m_pending.isEmpty()) {
            m_timeoutSweep.stop();
        }
    });
}

EngineClient::~EngineClient()
{
    shutdown();
}

QString EngineClient::enginePath() const
{
    const QDir dir(QCoreApplication::applicationDirPath());
    const QString beside = dir.filePath(QString::fromLatin1(kEngineName));
    if (QFileInfo::exists(beside)) {
        return beside;
    }
    // Development build-tree fallback.
    const QString dev = dir.filePath(QStringLiteral("../engine/") + QString::fromLatin1(kEngineName));
    if (QFileInfo::exists(dev)) {
        return QDir::cleanPath(dev);
    }
    return beside;
}

bool EngineClient::start(QString *errorMessage)
{
    m_shuttingDown = false;
    const QString path = enginePath();
    if (!QFileInfo::exists(path)) {
        if (errorMessage != nullptr) {
            *errorMessage = tr("The audio engine executable was not found next to Snail (%1).")
                                .arg(QDir::toNativeSeparators(path));
        }
        return false;
    }
    launch();
    return true;
}

void EngineClient::launch()
{
    m_restartScheduled = false;
    m_buffer.clear();
    m_process.setProgram(enginePath());
    m_process.setArguments(QStringList());
    m_process.start();
    if (!m_process.waitForStarted(5000)) {
        const QString reason = tr("Could not start the audio engine: %1").arg(m_process.errorString());
        emit processStopped(reason);
        return;
    }
    m_wasStarted = true;
    emit processStarted();
}

void EngineClient::shutdown()
{
    m_shuttingDown = true;
    m_timeoutSweep.stop();
    m_buffer.clear();
    failAllPending(QStringLiteral("engine_stopped"), tr("The audio engine is shutting down."));
    if (m_process.state() != QProcess::NotRunning) {
        m_process.closeWriteChannel();
        if (!m_process.waitForFinished(1500)) {
            m_process.kill();
            m_process.waitForFinished(1000);
        }
    }
}

bool EngineClient::isRunning() const
{
    return m_process.state() == QProcess::Running;
}

void EngineClient::request(const QString &method, RpcCallback callback)
{
    sendRequest(method, QJsonObject(), std::move(callback));
}

void EngineClient::request(const QString &method, const QJsonObject &params, RpcCallback callback)
{
    sendRequest(method, params, std::move(callback));
}

void EngineClient::sendRequest(const QString &method, const QJsonObject &params, RpcCallback callback)
{
    if (m_process.state() != QProcess::Running) {
        if (callback) {
            QPointer<EngineClient> self(this);
            QTimer::singleShot(0, this, [callback, self]() {
                if (self) {
                    callback(QJsonValue(), RpcError{true, QStringLiteral("engine_stopped"),
                                                    tr("The audio engine is not running."), true});
                }
            });
        }
        return;
    }
    const qint64 id = m_nextId++;
    QJsonObject frame;
    frame.insert(QStringLiteral("id"), static_cast<double>(id));
    frame.insert(QStringLiteral("method"), method);
    if (!params.isEmpty()) {
        frame.insert(QStringLiteral("params"), params);
    }
    QByteArray line = QJsonDocument(frame).toJson(QJsonDocument::Compact);
    line.append('\n');
    m_pending.insert(id, Pending{std::move(callback), QDateTime::currentMSecsSinceEpoch() + kRequestTimeoutMs});
    if (!m_timeoutSweep.isActive()) {
        m_timeoutSweep.start();
    }
    const qint64 written = m_process.write(line);
    if (written != line.size()) {
        m_pending.remove(id);
        emit engineLog(tr("Failed to send the complete request to the engine."));
    }
}

void EngineClient::onReadyReadStdout()
{
    m_buffer.append(m_process.readAllStandardOutput());
    if (m_buffer.size() > kMaxProtocolLine && !m_buffer.contains('\n')) {
        // A malformed or hostile engine stream must not grow the frontend's
        // memory without bound. Drop the stream and let supervision restart it.
        m_buffer.clear();
        emit engineLog(tr("Engine protocol frame exceeded the size limit."));
        m_process.kill();
        return;
    }
    forever {
        const qsizetype newline = m_buffer.indexOf('\n');
        if (newline < 0) {
            break;
        }
        QByteArray line = m_buffer.left(newline).trimmed();
        m_buffer.remove(0, newline + 1);
        if (!line.isEmpty()) {
            handleLine(line);
        }
    }
}

void EngineClient::handleLine(const QByteArray &line)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(line, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        emit engineLog(tr("Engine sent a malformed protocol frame."));
        return;
    }
    const QJsonObject obj = doc.object();
    if (obj.contains(QStringLiteral("event"))) {
        const QString name = obj.value(QStringLiteral("event")).toString();
        const QJsonObject data = obj.value(QStringLiteral("data")).toObject();
        emit eventReceived(name, data);
        return;
    }
    if (!obj.contains(QStringLiteral("id"))) {
        return;
    }
    const qint64 id = static_cast<qint64>(obj.value(QStringLiteral("id")).toDouble());
    const auto it = m_pending.find(id);
    if (it == m_pending.end()) {
        return;
    }
    const RpcCallback cb = std::move(it->callback);
    m_pending.erase(it);
    if (!cb) {
        return;
    }
    RpcError error;
    const QJsonValue errorVal = obj.value(QStringLiteral("error"));
    if (errorVal.isObject()) {
        const QJsonObject eo = errorVal.toObject();
        error.failed = true;
        error.code = eo.value(QStringLiteral("code")).toString();
        error.message = eo.value(QStringLiteral("message")).toString();
        error.retryable = eo.value(QStringLiteral("retryable")).toBool();
        cb(QJsonValue(), error);
        return;
    }
    cb(obj.value(QStringLiteral("result")), error);
}

void EngineClient::onReadyReadStderr()
{
    const QByteArray data = m_process.readAllStandardError();
    const QString text = QString::fromUtf8(data).trimmed();
    if (!text.isEmpty()) {
        const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            emit engineLog(line.trimmed());
        }
    }
}

void EngineClient::onFinished(int exitCode, QProcess::ExitStatus status)
{
    Q_UNUSED(exitCode)
    Q_UNUSED(status)
    m_buffer.clear();
    failAllPending(QStringLiteral("engine_stopped"), tr("The audio engine stopped unexpectedly."));
    if (m_shuttingDown) {
        return;
    }
    emit processStopped(tr("The audio engine stopped. Restarting…"));
    if (!m_wasStarted || m_restartScheduled) {
        return;
    }
    m_restartScheduled = true;
    QTimer::singleShot(1000, this, [this]() {
        if (!m_shuttingDown) {
            emit engineLog(tr("Restarting the audio engine."));
            launch();
        }
    });
}

void EngineClient::onErrorOccurred(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        failAllPending(QStringLiteral("engine_unavailable"), tr("The audio engine could not be started."));
        emit processStopped(tr("The audio engine could not be started."));
    }
}

void EngineClient::failAllPending(const QString &code, const QString &message)
{
    const auto pending = std::move(m_pending);
    m_pending.clear();
    for (const auto &entry : pending) {
        if (entry.callback) {
            entry.callback(QJsonValue(), RpcError{true, code, message, true});
        }
    }
}
