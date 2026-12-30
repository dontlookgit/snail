#pragma once

#include "ClassicChrome.h"
#include "Models.h"

#include <QElapsedTimer>
#include <QHash>
#include <QMainWindow>
#include <QPointer>
#include <QSet>
#include <QTimer>

struct RpcError;

class EngineClient;
class KeychainStore;
class SeekSlider;
class Sidebar;
class SpectrumWidget;
class TrackTableModel;
class QAction;
class QCheckBox;
class QComboBox;
class QFrame;
class QJsonObject;
class QLabel;
class QLineEdit;
class QMenuBar;
class QNetworkAccessManager;
class QPushButton;
class QSlider;
class QSpinBox;
class QTabWidget;
class QTableView;
class QVBoxLayout;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    // ---- construction (layout skeleton first) ----
    void buildWindow();
    void buildMenus();
    QFrame *buildHeroPanel();
    QFrame *buildTablePanel();
    QFrame *buildPlaceholderPage();
    QFrame *buildStatusBar();
    QPushButton *makeTransportButton(const QString &iconResource, const QString &accessibleName,
                                     MetalButton::Kind kind, const QSize &iconSize);
    void wireUi();

    // ---- engine lifecycle / settings / auth ----
    void startEngine();
    void onProcessStarted();
    void onProcessStopped(const QString &reason);
    void onEngineEvent(const QString &name, const QJsonObject &payload);
    void applySettingsToEngine();
    void loadStoredSession();
    void send(const QString &method, const QJsonObject &params = QJsonObject());
    void reportRpcError(const QString &context, const RpcError &error);
    void showLoginDialog();
    void onLoginSucceeded(const snail::Account &account, const QString &arl);
    void logout();
    void enterDemoMode();
    void enterRealMode();
    void loadFavorites();

    // ---- sidebar / table / search ----
    void onSidebarItem(const QString &key);
    void loadDemoList(const QString &key);
    void loadDemoBrowse();
    void loadDemoRadio();
    void loadDeezerPlaylists();
    void openPlaylistByKey(const QString &key);
    void runRealSearch();
    void setTableTracks(QVector<snail::Track> tracks, const QString &defaultFormat);
    void playRow(int row);
    void playDemoRow(int row);
    void playRealRow(int row);
    void updateTrackCount();

    // ---- playback controls and display ----
    void onPlayPause();
    void onPrevious();
    void onNext();
    void onStop();
    void toggleShuffle();
    void cycleRepeat();
    void onVolumeChanged(int value);
    void onSeekRequested(int positionMs);
    void onPositionTick();
    void handlePlayerState(const QJsonObject &payload);
    void handleQualityOffer(const QJsonObject &offerData);
    void updateRealUiFromState();
    void updateDemoHero();
    void updateDemoPositionDisplay();
    void updateRealPositionDisplay();
    void updatePlayIcon(bool playing);
    void updateRepeatButton();
    void updateShuffleButton();
    void setHeroText(const snail::Track *track, const QString &formatLine);
    void setStatusText(const QString &prefix, const QString &title, const QString &artist,
                       const QString &formatLine, bool hasTrack);
    void updateEqButton(bool enabled);

    // ---- artwork ----
    void setCoverPlaceholder();
    void requestCover(const QString &url);
    void applyCoverImage(const QByteArray &bytes, const QString &url);

    // ---- dialogs / window ----
    void showSettingsDialog();
    void showEqualizerDialog();
    void refreshEqState();
    void showAbout();
    void restoreReferenceSize();

    // ---- engine ----
    QPointer<EngineClient> m_engine;
    KeychainStore *m_keychain = nullptr;
    QNetworkAccessManager *m_network = nullptr;

    // ---- state ----
    bool m_loggedIn = false;
    bool m_shuttingDown = false;
    snail::Account m_account;
    snail::PlayerState m_state;
    QVector<snail::Track> m_tracks;
    QVector<snail::Track> m_demoMusic;
    QVector<snail::Track> m_favoritesCache;
    QVector<snail::Playlist> m_playlistsCache;
    QHash<QString, snail::Playlist> m_playlistByKey;
    QSet<QString> m_likeIds;
    QString m_sidebarKey = QStringLiteral("deezer.liked");

    // Demo (signed-out placeholder) state
    bool m_demoPlaying = true;
    int m_demoIndex = 0;
    qint64 m_demoPositionMs = 0;
    qint64 m_demoDurationMs = 0;
    double m_demoVolume = 1.0;
    bool m_demoShuffle = false;
    QString m_demoRepeat = QStringLiteral("off");
    QElapsedTimer m_demoClock;
    bool m_demoEqEnabled = false;

    // Real engine interpolation
    qint64 m_basePositionMs = 0;
    QElapsedTimer m_positionClock;
    bool m_positionClockRunning = false;

    bool m_volumeDragging = false;
    bool m_updatingVolume = false;
    bool m_eqEnabled = false;
    bool m_searchSequenceGuard = false;
    quint64 m_searchSeq = 0;
    QString m_currentCoverUrl;
    QTimer m_tickTimer;

    // ---- widgets: menu ----
    QMenuBar *m_menuBar = nullptr;

    // ---- widgets: hero ----
    QFrame *m_heroPanel = nullptr;
    QLabel *m_artwork = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_artistLabel = nullptr;
    QLabel *m_albumLabel = nullptr;
    QLabel *m_formatLabel = nullptr;
    SpectrumWidget *m_spectrum = nullptr;
    SeekSlider *m_seek = nullptr;
    QLabel *m_posLabel = nullptr;
    QLabel *m_durLabel = nullptr;
    QPushButton *m_prevBtn = nullptr;
    QPushButton *m_playBtn = nullptr;
    QPushButton *m_nextBtn = nullptr;
    QPushButton *m_stopBtn = nullptr;
    QPushButton *m_shuffleBtn = nullptr;
    QPushButton *m_repeatBtn = nullptr;
    QPushButton *m_eqBtn = nullptr;
    QSlider *m_volume = nullptr;
    QLabel *m_volumeLabel = nullptr;

    // ---- widgets: workspace ----
    Sidebar *m_sidebar = nullptr;
    QTabWidget *m_tabs = nullptr;
    QFrame *m_tablePanel = nullptr;
    QTableView *m_tableView = nullptr;
    TrackTableModel *m_tableModel = nullptr;
    QFrame *m_placeholderPage = nullptr;

    // ---- widgets: status ----
    QFrame *m_statusBar = nullptr;
    QLabel *m_statusLeft = nullptr;
    QLabel *m_statusFormat = nullptr;
    QLabel *m_statusCount = nullptr;

    // ---- menu actions ----
    QAction *m_loginAction = nullptr;
    QAction *m_logoutAction = nullptr;
};
