#include "KeychainStore.h"

#include <QPointer>
#include <qt6keychain/keychain.h>

namespace {

QString describeError(const QKeychain::Job &job)
{
    if (!job.errorString().isEmpty()) {
        return job.errorString();
    }
    return QStringLiteral("Credential store error %1").arg(static_cast<int>(job.error()));
}

} // namespace

KeychainStore::KeychainStore(QObject *parent)
    : QObject(parent)
    , m_service(QStringLiteral("SnailMusicPlayer"))
    , m_key(QStringLiteral("deezer-arl"))
{
}

void KeychainStore::readArl(ReadCallback callback)
{
    auto *job = new QKeychain::ReadPasswordJob(m_service, this);
    job->setAutoDelete(true);
    job->setKey(m_key);
    QPointer<KeychainStore> self(this);
    connect(job, &QKeychain::Job::finished, this, [job, callback = std::move(callback), self]() {
        if (!self) {
            return;
        }
        if (job->error() == QKeychain::NoError) {
            const QString arl = job->textData();
            callback(!arl.isEmpty(), arl, QString());
            return;
        }
        if (job->error() == QKeychain::EntryNotFound) {
            callback(false, QString(), QString());
            return;
        }
        callback(false, QString(), describeError(*job));
    });
    job->start();
}

void KeychainStore::writeArl(const QString &arl, WriteCallback callback)
{
    auto *job = new QKeychain::WritePasswordJob(m_service, this);
    job->setAutoDelete(true);
    job->setKey(m_key);
    job->setTextData(arl);
    QPointer<KeychainStore> self(this);
    connect(job, &QKeychain::Job::finished, this, [job, callback = std::move(callback), self]() {
        if (!self) {
            return;
        }
        callback(job->error() == QKeychain::NoError,
                 job->error() == QKeychain::NoError ? QString() : describeError(*job));
    });
    job->start();
}

void KeychainStore::removeArl(WriteCallback callback)
{
    auto *job = new QKeychain::DeletePasswordJob(m_service, this);
    job->setAutoDelete(true);
    job->setKey(m_key);
    QPointer<KeychainStore> self(this);
    connect(job, &QKeychain::Job::finished, this, [job, callback = std::move(callback), self]() {
        if (!self) {
            return;
        }
        const bool ok = job->error() == QKeychain::NoError || job->error() == QKeychain::EntryNotFound;
        callback(ok, ok ? QString() : describeError(*job));
    });
    job->start();
}
