#pragma once

#include <QObject>
#include <QString>

#include <functional>

// KeychainStore keeps the Deezer ARL in the OS credential store (Windows
// Credential Manager / Freedesktop Secret Service or KWallet). The engine never
// persists credentials and the ARL is never written to plain-text config.
class KeychainStore : public QObject {
    Q_OBJECT
public:
    using ReadCallback = std::function<void(bool found, const QString &arl, const QString &error)>;
    using WriteCallback = std::function<void(bool ok, const QString &error)>;

    explicit KeychainStore(QObject *parent = nullptr);

    void readArl(ReadCallback callback);
    void writeArl(const QString &arl, WriteCallback callback);
    void removeArl(WriteCallback callback);

private:
    QString m_service;
    QString m_key;
};
