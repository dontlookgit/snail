#pragma once

#include "Models.h"

#include <QDialog>
#include <QPointer>

class EngineClient;
class QLabel;
class QLineEdit;
class QPushButton;
class QWebEngineProfile;
class QWebEngineView;

// LoginDialog embeds the real Deezer login page in an off-the-record Chromium
// profile and captures only the `arl` session cookie. The cookie is verified by
// the engine before being accepted, and is never logged or persisted here.
class LoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(EngineClient *engine, QWidget *parent = nullptr);
    ~LoginDialog() override;

signals:
    void loginSucceeded(const snail::Account &account, const QString &arl);

protected:
    void reject() override;

private:
    void openWebLogin();
    void submitManual();
    void tryArl(const QString &arl);
    void setBusy(bool busy);
    void showError(const QString &message);
    void finishCapture();
    QString loginUrl() const;

    QPointer<EngineClient> m_engine;
    QWebEngineProfile *m_profile = nullptr;
    QWebEngineView *m_view = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_hint = nullptr;
    QLineEdit *m_manualEdit = nullptr;
    QPushButton *m_webButton = nullptr;
    QPushButton *m_manualButton = nullptr;
    QPushButton *m_closeButton = nullptr;
    bool m_verifying = false;
    bool m_captured = false;
};
