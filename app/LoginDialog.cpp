#include "LoginDialog.h"

#include "DesignTokens.h"
#include "EngineClient.h"
#include "Theme.h"

#include <QCloseEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMetaObject>
#include <QNetworkCookie>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWebEngineCookieStore>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineView>

namespace {

class HttpsOnlyPage : public QWebEnginePage {
public:
    HttpsOnlyPage(QWebEngineProfile *profile, QObject *parent)
        : QWebEnginePage(profile, parent)
    {
    }

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType type, bool isMainFrame) override
    {
        Q_UNUSED(type)
        if (!isMainFrame) {
            return true;
        }
        if (url.scheme() == QStringLiteral("https") || url.scheme() == QStringLiteral("about")) {
            return true;
        }
        return false;
    }
};

} // namespace

LoginDialog::LoginDialog(EngineClient *engine, QWidget *parent)
    : QDialog(parent)
    , m_engine(engine)
{
    setWindowTitle(tr("Log in — Snail"));
    setModal(true);
    resize(Tokens::Metric::kLoginWidth, Tokens::Metric::kLoginHeight);
    setMinimumSize(Tokens::Metric::kLoginMinWidth, Tokens::Metric::kLoginMinHeight);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(Tokens::Space::k20, Tokens::Space::k18, Tokens::Space::k20, Tokens::Space::k18);
    layout->setSpacing(Tokens::Space::k12);

    auto *title = new QLabel(tr("Sign in to Deezer"), this);
    title->setObjectName(QStringLiteral("loginTitle"));
    layout->addWidget(title);

    auto *blurb = new QLabel(tr("Snail opens Deezer's real login page inside a private, off-the-record browser. "
                                "Complete the sign-in there, including any verification Deezer asks for. "
                                "Only the session cookie is captured; your password is never visible to Snail."),
                             this);
    blurb->setWordWrap(true);
    blurb->setObjectName(QStringLiteral("mutedLabel"));
    layout->addWidget(blurb);

    auto *topRow = new QHBoxLayout();
    m_webButton = new QPushButton(tr("Open Deezer login"), this);
    m_webButton->setObjectName(QStringLiteral("primaryButton"));
    m_webButton->setAutoDefault(false);
    m_webButton->setMinimumHeight(Tokens::Metric::kLoginPrimaryButtonHeight);
    connect(m_webButton, &QPushButton::clicked, this, &LoginDialog::openWebLogin);
    topRow->addWidget(m_webButton);

    m_hint = new QLabel(tr("The private login browser opens only after you click."), this);
    m_hint->setObjectName(QStringLiteral("mutedLabel"));
    topRow->addWidget(m_hint, 1);
    layout->addLayout(topRow);

    m_profile = new QWebEngineProfile(this); // no storage name => off-the-record
    m_view = new QWebEngineView(this);
    m_view->setPage(new HttpsOnlyPage(m_profile, m_view));
    m_view->setMinimumHeight(Tokens::Metric::kLoginBrowserMinHeight);
    m_view->setVisible(false);
    layout->addWidget(m_view, 1);

    auto *separator = new QFrame(this);
    separator->setFrameShape(QFrame::HLine);
    separator->setObjectName(QStringLiteral("separator"));
    layout->addWidget(separator);

    auto *manualLabel = new QLabel(tr("Or paste an existing Deezer ARL cookie"), this);
    manualLabel->setObjectName(QStringLiteral("sectionLabel"));
    layout->addWidget(manualLabel);

    auto *manualRow = new QHBoxLayout();
    m_manualEdit = new QLineEdit(this);
    m_manualEdit->setEchoMode(QLineEdit::Password);
    m_manualEdit->setPlaceholderText(tr("arl cookie…"));
    m_manualEdit->setAccessibleName(tr("Deezer ARL cookie"));
    m_manualEdit->setClearButtonEnabled(true);
    connect(m_manualEdit, &QLineEdit::returnPressed, this, &LoginDialog::submitManual);
    manualRow->addWidget(m_manualEdit, 1);
    m_manualButton = new QPushButton(tr("Use this ARL"), this);
    m_manualButton->setAutoDefault(false);
    connect(m_manualButton, &QPushButton::clicked, this, &LoginDialog::submitManual);
    manualRow->addWidget(m_manualButton);
    layout->addLayout(manualRow);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setVisible(false);
    m_status->setObjectName(QStringLiteral("loginStatus"));
    layout->addWidget(m_status);

    auto *bottomRow = new QHBoxLayout();
    bottomRow->addStretch(1);
    m_closeButton = new QPushButton(tr("Cancel"), this);
    m_closeButton->setAutoDefault(false);
    m_closeButton->setDefault(true);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::reject);
    bottomRow->addWidget(m_closeButton);
    layout->addLayout(bottomRow);

    connect(m_profile->cookieStore(), &QWebEngineCookieStore::cookieAdded, this,
            [this](const QNetworkCookie &cookie) {
                if (m_verifying || m_captured) {
                    return;
                }
                if (cookie.name() != QByteArrayLiteral("arl")) {
                    return;
                }
                const QString domain = cookie.domain();
                if (!domain.contains(QStringLiteral("deezer.com"), Qt::CaseInsensitive)) {
                    return;
                }
                const QString value = QString::fromUtf8(cookie.value());
                if (value.isEmpty()) {
                    return;
                }
                m_captured = true;
                finishCapture();
                tryArl(value);
            });
}

LoginDialog::~LoginDialog()
{
    // Destroy the page/view before its off-the-record profile; a page must never
    // outlive the QWebEngineProfile that owns its storage.
    if (m_view != nullptr) {
        m_view->stop();
        delete m_view;
        m_view = nullptr;
    }
    if (m_profile != nullptr) {
        delete m_profile;
        m_profile = nullptr;
    }
}

QString LoginDialog::loginUrl() const
{
    return QStringLiteral("https://www.deezer.com/login");
}

void LoginDialog::openWebLogin()
{
    if (m_verifying) {
        return;
    }
    m_captured = false;
    m_view->setVisible(true);
    m_hint->setText(tr("Waiting for Deezer sign-in…"));
    m_status->setVisible(false);
    m_view->setUrl(QUrl(loginUrl()));
}

void LoginDialog::finishCapture()
{
    if (m_view != nullptr) {
        m_view->stop();
        m_view->setVisible(false);
    }
    m_hint->setText(tr("Deezer session captured. Verifying account…"));
}

void LoginDialog::submitManual()
{
    if (m_verifying) {
        return;
    }
    const QString arl = m_manualEdit->text().trimmed();
    if (arl.isEmpty()) {
        showError(tr("Paste an ARL cookie or use “Open Deezer login”."));
        return;
    }
    tryArl(arl);
}

void LoginDialog::tryArl(const QString &arl)
{
    if (m_verifying) {
        return;
    }
    if (!m_engine) {
        showError(tr("The audio engine is unavailable."));
        return;
    }
    m_verifying = true;
    setBusy(true);
    m_status->setObjectName(QStringLiteral("loginStatus"));
    m_status->setStyleSheet(QString());
    m_status->setText(tr("Verifying your Deezer account…"));
    m_status->setVisible(true);

    QPointer<LoginDialog> self(this);
    QJsonObject params;
    params.insert(QStringLiteral("arl"), arl);
    m_engine->request(QStringLiteral("auth.login"), params,
                      [this, self, arl](const QJsonValue &result, const RpcError &error) {
                          if (!self) {
                              return;
                          }
                          m_verifying = false;
                          setBusy(false);
                          if (error.failed) {
                              m_captured = false;
                              m_status->setVisible(false);
                              showError(error.message.isEmpty()
                                            ? tr("Sign-in failed. Check the cookie and try again.")
                                            : tr("Sign-in failed: %1").arg(error.message));
                              return;
                          }
                          const QJsonObject obj = result.toObject();
                          const snail::Account account = snail::Account::fromJson(obj.value(QStringLiteral("account")).toObject());
                          if (!account.loggedIn) {
                              showError(tr("Deezer did not confirm the sign-in. Please try again."));
                              return;
                          }
                          m_manualEdit->clear();
                          if (m_view != nullptr) {
                              m_view->stop();
                              m_view->setVisible(false);
                          }
                          emit loginSucceeded(account, arl);
                          accept();
                      });
}

void LoginDialog::setBusy(bool busy)
{
    m_webButton->setEnabled(!busy);
    m_manualButton->setEnabled(!busy);
    m_manualEdit->setEnabled(!busy);
    m_closeButton->setEnabled(!busy);
}

void LoginDialog::showError(const QString &message)
{
    m_status->setStyleSheet(QStringLiteral("color: %1;").arg(Theme::color(Tokens::Color::kErrorText).name()));
    m_status->setText(message);
    m_status->setVisible(true);
}

void LoginDialog::reject()
{
    if (m_verifying) {
        return;
    }
    if (m_view != nullptr) {
        m_view->stop();
    }
    QDialog::reject();
}
