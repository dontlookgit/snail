#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

#include <functional>

struct RpcError {
    bool failed = false;
    QString code;
    QString message;
    bool retryable = false;
};

using RpcCallback = std::function<void(const QJsonValue &result, const RpcError &error)>;

// EngineClient supervises the Go sidecar and speaks newline-delimited JSON over
// its stdin/stdout. It contains no authentication logic beyond forwarding RPCs.
class EngineClient : public QObject {
    Q_OBJECT
public:
    explicit EngineClient(QObject *parent = nullptr);
    ~EngineClient() override;

    bool start(QString *errorMessage = nullptr);
    void shutdown();
    bool isRunning() const;
    QString enginePath() const;

    void request(const QString &method, const QJsonObject &params, RpcCallback callback = {});
    void request(const QString &method, RpcCallback callback);

signals:
    void processStarted();
    void processStopped(const QString &reason);
    void eventReceived(const QString &name, const QJsonObject &data);
    void engineLog(const QString &line);

private slots:
    void onReadyReadStdout();
    void onReadyReadStderr();
    void onFinished(int exitCode, QProcess::ExitStatus status);
    void onErrorOccurred(QProcess::ProcessError error);

private:
    struct Pending {
        RpcCallback callback;
        qint64 expiresAtMs = 0;
    };

    void launch();
    void handleLine(const QByteArray &line);
    void failAllPending(const QString &code, const QString &message);
    void sendRequest(const QString &method, const QJsonObject &params, RpcCallback callback);

    QProcess m_process;
    QTimer m_timeoutSweep;
    QByteArray m_buffer;
    QHash<qint64, Pending> m_pending;
    qint64 m_nextId = 1;
    bool m_shuttingDown = false;
    bool m_wasStarted = false;
    bool m_restartScheduled = false;
};
