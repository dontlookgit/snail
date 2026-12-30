#include "MainWindow.h"

#include "DesignTokens.h"
#include "EngineClient.h"
#include "KeychainStore.h"
#include "LoginDialog.h"
#include "RetroScrollBar.h"
#include "SeekSlider.h"
#include "Sidebar.h"
#include "SpectrumWidget.h"
#include "Theme.h"
#include "TrackTableModel.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QStandardPaths>
#include <QTabBar>
#include <QTabWidget>
#include <QTableView>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <array>

namespace {

using namespace Tokens;

QString uiString(const char *hex)
{
    return QString::fromLatin1(hex);
}

snail::FormatInfo demoFormatInfo()
{
    snail::FormatInfo f;
    f.rawFormat = QStringLiteral("FLAC");
    f.codec = QStringLiteral("flac");
    f.lossless = true;
    f.sampleRate = 44100;
    f.bitDepth = 16;
    f.channels = 2;
    f.bitrateKbps = 904;
    f.preview = false;
    return f;
}

QVector<snail::Track> referenceTracks()
{
    struct Row {
        const char *id;
        const char *title;
        qint64 durationMs;
    };
    constexpr std::array<Row, 8> rows = {{
        {"demo-after-dark", "After Dark", 257000},
        {"demo-destroy-me", "Destroy Me", 259000},
        {"demo-in-your-arms", "In Your Arms", 277000},
        {"demo-a-new-hour", "A New Hour", 249000},
        {"demo-time", "Time", 314000},
        {"demo-into-nothing", "Into Nothing", 266000},
        {"demo-forgotten", "Forgotten", 230000},
        {"demo-mother-mary", "Mother Mary", 295000},
    }};
    QVector<snail::Track> tracks;
    tracks.reserve(static_cast<int>(rows.size()));
    for (const Row &row : rows) {
        snail::Track t;
        t.id = QString::fromLatin1(row.id);
        t.title = QString::fromLatin1(row.title);
        t.artist = QStringLiteral("Mr.Kitty");
        t.album = QStringLiteral("Time");
        t.durationMs = row.durationMs;
        tracks.push_back(t);
    }
    return tracks;
}

QVector<snail::Track> subsetOf(const QVector<snail::Track> &all, std::initializer_list<int> indices)
{
    QVector<snail::Track> out;
    for (int index : indices) {
        if (index >= 0 && index < static_cast<int>(all.size())) {
            out.push_back(all.at(index));
        }
    }
    return out;
}

QString codecLabel(const snail::FormatInfo &format)
{
    if (format.lossless) {
        return QStringLiteral("FLAC");
    }
    if (format.rawFormat.contains(QStringLiteral("MP3")) || format.codec.compare(QStringLiteral("mp3"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("MP3");
    }
    return format.codec.toUpper();
}

QString cycleRepeatMode(const QString &current)
{
    if (current == QStringLiteral("off")) {
        return QStringLiteral("all");
    }
    if (current == QStringLiteral("all")) {
        return QStringLiteral("one");
    }
    return QStringLiteral("off");
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    qRegisterMetaType<snail::Account>("snail::Account");
    setWindowTitle(tr("Snail"));
    setWindowIcon(QIcon(uiString(":/icons/logo.svg")));
    setMinimumSize(Metric::kMinWindowWidth, Metric::kMinWindowHeight);

    m_demoMusic = referenceTracks();
    m_engine = new EngineClient(this);
    m_keychain = new KeychainStore(this);
    m_network = new QNetworkAccessManager(this);

    buildWindow();
    buildMenus();
    wireUi();

    resize(Metric::kDefaultWindowWidth, Metric::kDefaultWindowHeight);
    setHeroText(nullptr, QStringLiteral("—"));
    enterDemoMode();
    refreshEqState();

    m_tickTimer.setInterval(Metric::kPlaybackTickMs);
    connect(&m_tickTimer, &QTimer::timeout, this, &MainWindow::onPositionTick);
    m_tickTimer.start();

    connect(m_engine, &EngineClient::processStarted, this, &MainWindow::onProcessStarted);
    connect(m_engine, &EngineClient::processStopped, this, &MainWindow::onProcessStopped);
    connect(m_engine, &EngineClient::eventReceived, this, &MainWindow::onEngineEvent);
    QTimer::singleShot(0, this, &MainWindow::startEngine);
}

MainWindow::~MainWindow() = default;

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_shuttingDown = true;
    if (m_engine) {
        m_engine->shutdown();
    }
    event->accept();
}

// ============================================================================
// Layout skeleton
// ============================================================================

void MainWindow::buildWindow()
{
    auto *frame = new QWidget(this);
    frame->setObjectName(QStringLiteral("windowFrame"));
    setCentralWidget(frame);

    auto *outer = new QVBoxLayout(frame);
    outer->setContentsMargins(Space::k0, Space::k0, Space::k0, Space::k0);
    outer->setSpacing(Space::k0);

    // The window title, icon and minimize/maximize/close buttons are supplied by
    // the native Windows or Linux desktop-environment title bar.
    m_menuBar = new TexturedMenuBar(frame);
    m_menuBar->setFixedHeight(Metric::kMenuBarHeight);
    outer->addWidget(m_menuBar);

    auto *content = new QWidget(frame);
    content->setObjectName(QStringLiteral("contentArea"));
    outer->addWidget(content, 1);

    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(Metric::kContentGutter, Space::k6, Metric::kContentGutter, Space::k6);
    contentLayout->setSpacing(Space::k0);

    contentLayout->addWidget(buildHeroPanel());
    contentLayout->addSpacing(Metric::kHeroGapAfter);

    auto *workspace = new QWidget(content);
    workspace->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    workspace->setMinimumHeight(Metric::kWorkspaceHeight);
    auto *workspaceLayout = new QHBoxLayout(workspace);
    workspaceLayout->setContentsMargins(0, 0, 0, 0);
    workspaceLayout->setSpacing(0);

    m_sidebar = new Sidebar(workspace);
    workspaceLayout->addWidget(m_sidebar);
    workspaceLayout->addSpacing(Metric::kWorkspaceGap);

    m_tabs = new QTabWidget(workspace);
    m_tabs->setObjectName(QStringLiteral("contentTabs"));
    m_tabs->setDocumentMode(true);
    m_tabs->setUsesScrollButtons(false);
    m_tabs->tabBar()->setObjectName(QStringLiteral("contentTabBar"));
    m_tabs->tabBar()->setExpanding(false);
    m_tabs->tabBar()->setFixedHeight(Metric::kTabBarHeight);
    m_tabs->tabBar()->setDrawBase(false);
    m_tabs->addTab(buildTablePanel(), tr("Playlist"));
    m_tabs->addTab(buildPlaceholderPage(), tr("Library"));
    workspaceLayout->addWidget(m_tabs, 1);

    contentLayout->addWidget(workspace, 1);
    contentLayout->addSpacing(Metric::kStatusGapBefore);
    contentLayout->addWidget(buildStatusBar());
}

QFrame *MainWindow::buildHeroPanel()
{
    m_heroPanel = new QFrame(this);
    m_heroPanel->setObjectName(QStringLiteral("heroPanel"));
    m_heroPanel->setAttribute(Qt::WA_StyledBackground, true);
    m_heroPanel->setFixedHeight(Metric::kHeroHeight);
    m_heroPanel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto *heroLayout = new QHBoxLayout(m_heroPanel);
    heroLayout->setContentsMargins(Metric::kHeroPadH, Metric::kHeroPadV, Metric::kHeroPadH, Metric::kHeroPadV);
    heroLayout->setSpacing(0);

    m_artwork = new QLabel(m_heroPanel);
    m_artwork->setObjectName(QStringLiteral("artwork"));
    m_artwork->setFixedSize(Metric::kArtworkWidth, Metric::kArtworkHeight);
    m_artwork->setAlignment(Qt::AlignCenter);
    m_artwork->setAccessibleName(tr("Album artwork"));
    heroLayout->addWidget(m_artwork, 0, Qt::AlignTop);
    heroLayout->addSpacing(Metric::kHeroArtGap);

    auto *rightColumn = new QVBoxLayout();
    rightColumn->setContentsMargins(0, 0, 0, 0);
    rightColumn->setSpacing(0);

    auto *topBand = new QWidget(m_heroPanel);
    topBand->setFixedHeight(Metric::kHeroTopBandHeight);
    topBand->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *topLayout = new QVBoxLayout(topBand);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(0);

    auto *upperRow = new QHBoxLayout();
    upperRow->setContentsMargins(0, 0, 0, 0);
    upperRow->setSpacing(0);

    auto *metaColumn = new QWidget(topBand);
    metaColumn->setFixedWidth(Metric::kHeroMetaMaxWidth);
    auto *metaLayout = new QVBoxLayout(metaColumn);
    metaLayout->setContentsMargins(0, 0, 0, 0);
    metaLayout->setSpacing(0);

    m_titleLabel = new QLabel(metaColumn);
    m_titleLabel->setObjectName(QStringLiteral("heroTitle"));
    m_titleLabel->setTextFormat(Qt::PlainText);
    m_titleLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    Theme::applyTextShadow(m_titleLabel, Shadow::kHeroTitleBlur, Shadow::kHeroTitleDy, Shadow::kHeroTitleAlpha);
    metaLayout->addWidget(m_titleLabel);
    metaLayout->addSpacing(Metric::kHeroLabelGap);

    m_artistLabel = new QLabel(metaColumn);
    m_artistLabel->setObjectName(QStringLiteral("heroArtist"));
    m_artistLabel->setTextFormat(Qt::PlainText);
    m_artistLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    Theme::applyTextShadow(m_artistLabel, Shadow::kHeroMetaBlur, Shadow::kHeroMetaDy, Shadow::kHeroMetaAlpha);
    metaLayout->addWidget(m_artistLabel);
    metaLayout->addSpacing(Metric::kHeroLabelGap);

    m_albumLabel = new QLabel(metaColumn);
    m_albumLabel->setObjectName(QStringLiteral("heroAlbum"));
    m_albumLabel->setTextFormat(Qt::PlainText);
    m_albumLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    Theme::applyTextShadow(m_albumLabel, Shadow::kHeroMetaBlur, Shadow::kHeroMetaDy, Shadow::kHeroMetaAlpha);
    metaLayout->addWidget(m_albumLabel);
    metaLayout->addSpacing(Metric::kHeroFormatTopGap);

    m_formatLabel = new QLabel(metaColumn);
    m_formatLabel->setObjectName(QStringLiteral("heroFormat"));
    m_formatLabel->setTextFormat(Qt::PlainText);
    m_formatLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    Theme::applyTextShadow(m_formatLabel, Shadow::kHeroMetaBlur, Shadow::kHeroMetaDy, Shadow::kHeroMetaAlpha);
    metaLayout->addWidget(m_formatLabel);
    metaLayout->addStretch(1);
    upperRow->addWidget(metaColumn, 0, Qt::AlignTop);
    upperRow->addSpacing(Metric::kHeroMetaSpectrumGap);

    auto *spectrumColumn = new QVBoxLayout();
    spectrumColumn->setContentsMargins(0, 0, 0, 0);
    spectrumColumn->setSpacing(0);
    spectrumColumn->addSpacing(Metric::kSpectrumTopInset);
    m_spectrum = new SpectrumWidget(topBand);
    auto *spectrumRow = new QHBoxLayout();
    spectrumRow->setContentsMargins(0, 0, 0, 0);
    spectrumRow->setSpacing(0);
    spectrumRow->addWidget(m_spectrum, 1);
    spectrumRow->addSpacing(Metric::kSpectrumRightInset);
    spectrumColumn->addLayout(spectrumRow);
    spectrumColumn->addStretch(1);
    upperRow->addLayout(spectrumColumn, 1);
    topLayout->addLayout(upperRow, 1);

    auto *seekRow = new QHBoxLayout();
    seekRow->setContentsMargins(0, 0, 0, 0);
    seekRow->setSpacing(0);
    m_posLabel = new QLabel(QStringLiteral("2:14"), topBand);
    m_posLabel->setObjectName(QStringLiteral("timeLabel"));
    m_posLabel->setFixedWidth(Metric::kHeroSeekLabelWidth);
    m_posLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    Theme::applyTextShadow(m_posLabel, Shadow::kTimeBlur, Shadow::kTimeDy, Shadow::kTimeAlpha);
    seekRow->addWidget(m_posLabel);
    seekRow->addSpacing(Metric::kHeroSeekGap);

    m_seek = new SeekSlider(topBand);
    m_seek->setObjectName(QStringLiteral("seekSlider"));
    m_seek->setRange(0, 1);
    m_seek->setValue(0);
    m_seek->setFixedHeight(Metric::kHeroSeekRowHeight);
    m_seek->setAccessibleName(tr("Seek"));
    seekRow->addWidget(m_seek, 1);
    seekRow->addSpacing(Metric::kHeroSeekGap);

    m_durLabel = new QLabel(QStringLiteral("4:17"), topBand);
    m_durLabel->setObjectName(QStringLiteral("timeLabel"));
    m_durLabel->setFixedWidth(Metric::kHeroSeekLabelWidth);
    m_durLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    Theme::applyTextShadow(m_durLabel, Shadow::kTimeBlur, Shadow::kTimeDy, Shadow::kTimeAlpha);
    seekRow->addWidget(m_durLabel);
    topLayout->addLayout(seekRow);
    topBand->setFixedHeight(Metric::kHeroTopBandHeight);
    rightColumn->addWidget(topBand);
    rightColumn->addSpacing(Metric::kHeroControlGap);

    auto *controls = new QHBoxLayout();
    controls->setContentsMargins(0, 0, 0, 0);
    controls->setSpacing(0);
    const QSize transportIcon(Metric::kControlIconSize, Metric::kControlIconSize);
    m_prevBtn = makeTransportButton(QStringLiteral("prev"), tr("Previous"), MetalButton::Kind::Transport, transportIcon);
    m_playBtn = makeTransportButton(QStringLiteral("pause"), tr("Pause"), MetalButton::Kind::Transport, transportIcon);
    m_nextBtn = makeTransportButton(QStringLiteral("next"), tr("Next"), MetalButton::Kind::Transport, transportIcon);
    m_stopBtn = makeTransportButton(QStringLiteral("stop"), tr("Stop"), MetalButton::Kind::Transport, transportIcon);
    m_shuffleBtn = makeTransportButton(QStringLiteral("shuffle"), tr("Shuffle"), MetalButton::Kind::Mode, transportIcon);
    m_repeatBtn = makeTransportButton(QStringLiteral("repeat"), tr("Repeat"), MetalButton::Kind::Mode, transportIcon);
    m_shuffleBtn->setCheckable(true);
    m_repeatBtn->setCheckable(true);

    controls->addWidget(m_prevBtn);
    controls->addSpacing(Metric::kTransportButtonGap);
    controls->addWidget(m_playBtn);
    controls->addSpacing(Metric::kTransportButtonGap);
    controls->addWidget(m_nextBtn);
    controls->addSpacing(Metric::kTransportButtonGap);
    controls->addWidget(m_stopBtn);

    // Classic toolbar separators between transport groups, shuffle/repeat, and
    // the volume group.
    auto makeDivider = [this]() {
        auto *line = new QFrame(m_heroPanel);
        line->setObjectName(QStringLiteral("controlDivider"));
        line->setFixedSize(Stroke::k1, Metric::kControlDividerHeight);
        return line;
    };
    controls->addSpacing(Metric::kTransportGroupGap);
    controls->addWidget(makeDivider(), 0, Qt::AlignVCenter);
    controls->addSpacing(Metric::kTransportGroupGap);
    controls->addWidget(m_shuffleBtn);
    controls->addSpacing(Metric::kTransportButtonGap);
    controls->addWidget(m_repeatBtn);
    controls->addSpacing(Metric::kControlDividerGap);
    controls->addWidget(makeDivider(), 0, Qt::AlignVCenter);
    controls->addSpacing(Metric::kVolumeGroupGap);

    auto *volumeIcon = new QLabel(m_heroPanel);
    volumeIcon->setFixedSize(Metric::kVolumeIconSize, Metric::kVolumeIconSize);
    volumeIcon->setPixmap(QIcon(uiString(":/icons/volume.svg"))
                              .pixmap(Metric::kVolumeIconSize, Metric::kVolumeIconSize));
    controls->addWidget(volumeIcon, 0, Qt::AlignVCenter);
    controls->addSpacing(Space::k4);

    m_volume = new QSlider(Qt::Horizontal, m_heroPanel);
    m_volume->setObjectName(QStringLiteral("volumeSlider"));
    m_volume->setRange(0, 100);
    m_volume->setValue(100);
    m_volume->setFixedWidth(Metric::kVolumeSliderWidth);
    m_volume->setAccessibleName(tr("Volume"));
    controls->addWidget(m_volume, 0, Qt::AlignVCenter);
    controls->addSpacing(Space::k4);

    m_volumeLabel = new QLabel(QStringLiteral("100%"), m_heroPanel);
    m_volumeLabel->setObjectName(QStringLiteral("volumeValue"));
    m_volumeLabel->setFixedWidth(Metric::kVolumeLabelWidth);
    m_volumeLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    Theme::applyTextShadow(m_volumeLabel, Shadow::kControlBlur, Shadow::kControlDy, Shadow::kControlAlpha);
    controls->addWidget(m_volumeLabel, 0, Qt::AlignVCenter);
    controls->addStretch(1);

    m_eqBtn = new MetalButton(MetalButton::Kind::Eq, QString(), m_heroPanel);
    m_eqBtn->setCheckable(true);
    m_eqBtn->setFixedSize(Metric::kEqButtonWidth, Metric::kTransportButtonHeight);
    m_eqBtn->setAccessibleName(tr("Equalizer"));
    m_eqBtn->setToolTip(tr("Equalizer"));
    auto *eqLayout = new QHBoxLayout(m_eqBtn);
    eqLayout->setContentsMargins(0, 0, 0, 0);
    eqLayout->setSpacing(Metric::kEqIconGap);
    eqLayout->addStretch(1);
    auto *eqIcon = new QLabel(m_eqBtn);
    eqIcon->setFixedSize(Metric::kEqIconSize, Metric::kEqIconSize);
    eqIcon->setPixmap(QIcon(uiString(":/icons/eq.svg")).pixmap(Metric::kEqIconSize, Metric::kEqIconSize));
    eqIcon->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    eqLayout->addWidget(eqIcon, 0, Qt::AlignVCenter);
    auto *eqText = new QLabel(QStringLiteral("EQ"), m_eqBtn);
    eqText->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    eqText->setStyleSheet(QStringLiteral("color: %1; font-size: %2pt; font-weight: %3; background: transparent;")
                              .arg(uiString(Color::kTextControl))
                              .arg(Font::kControlSize)
                              .arg(Font::kControlWeight));
    Theme::applyTextShadow(eqText, Shadow::kControlBlur, Shadow::kControlDy, Shadow::kControlAlpha);
    eqLayout->addWidget(eqText, 0, Qt::AlignVCenter);
    eqLayout->addStretch(1);
    controls->addWidget(m_eqBtn, 0, Qt::AlignVCenter);

    rightColumn->addLayout(controls);
    heroLayout->addLayout(rightColumn, 1);
    return m_heroPanel;
}

QPushButton *MainWindow::makeTransportButton(const QString &iconResource, const QString &accessibleName,
                                             MetalButton::Kind kind, const QSize &iconSize)
{
    auto *button = new MetalButton(kind, iconResource, m_heroPanel);
    button->setFixedSize(Metric::kTransportButtonWidth, Metric::kTransportButtonHeight);
    button->setIconSize(iconSize);
    button->setAccessibleName(accessibleName);
    button->setToolTip(accessibleName);
    return button;
}

QFrame *MainWindow::buildTablePanel()
{
    m_tablePanel = new QFrame(m_tabs);
    m_tablePanel->setObjectName(QStringLiteral("tablePanel"));
    m_tablePanel->setAttribute(Qt::WA_StyledBackground, true);
    auto *panelLayout = new QHBoxLayout(m_tablePanel);
    panelLayout->setContentsMargins(Metric::kTablePanelInset, Metric::kTablePanelInset,
                                    Metric::kTablePanelInset, Metric::kTablePanelInset);
    panelLayout->setSpacing(0);

    m_tableView = new QTableView(m_tablePanel);
    m_tableView->setObjectName(QStringLiteral("trackTable"));
    auto *texturedHeader = new TexturedHeaderView(m_tableView);
    texturedHeader->setObjectName(QStringLiteral("trackHeader"));
    m_tableView->setHorizontalHeader(texturedHeader);
    m_tableModel = new TrackTableModel(this);
    m_tableView->setModel(m_tableModel);
    m_tableView->setAlternatingRowColors(true);
    m_tableView->setShowGrid(false);
    m_tableView->setWordWrap(false);
    m_tableView->setTextElideMode(Qt::ElideRight);
    m_tableView->setSelectionMode(QAbstractItemView::NoSelection);
    m_tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tableView->setFocusPolicy(Qt::StrongFocus);
    m_tableView->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_tableView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // The visible scrollbar is the custom sibling below; the native one stays
    // available to the view for wheel/keyboard/drag scrolling.
    m_tableView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_tableView->setContextMenuPolicy(Qt::NoContextMenu);

    QHeaderView *header = m_tableView->horizontalHeader();
    header->setFixedHeight(Metric::kTableHeaderHeight);
    header->setMinimumSectionSize(0);
    // Compact, information-dense columns: Title absorbs spare width; numbers,
    // duration and format stay narrow like a classic library table.
    header->setSectionResizeMode(TrackTableModel::NumberColumn, QHeaderView::Fixed);
    header->setSectionResizeMode(TrackTableModel::TitleColumn, QHeaderView::Stretch);
    header->setSectionResizeMode(TrackTableModel::ArtistColumn, QHeaderView::Fixed);
    header->setSectionResizeMode(TrackTableModel::AlbumColumn, QHeaderView::Fixed);
    header->setSectionResizeMode(TrackTableModel::DurationColumn, QHeaderView::Fixed);
    header->setSectionResizeMode(TrackTableModel::FormatColumn, QHeaderView::Fixed);
    m_tableView->setColumnWidth(TrackTableModel::NumberColumn, Metric::kColNumber);
    m_tableView->setColumnWidth(TrackTableModel::ArtistColumn, Metric::kColArtist);
    m_tableView->setColumnWidth(TrackTableModel::AlbumColumn, Metric::kColAlbum);
    m_tableView->setColumnWidth(TrackTableModel::DurationColumn, Metric::kColDuration);
    m_tableView->setColumnWidth(TrackTableModel::FormatColumn, Metric::kColFormat);

    QHeaderView *vheader = m_tableView->verticalHeader();
    vheader->hide();
    vheader->setSectionResizeMode(QHeaderView::Fixed);
    vheader->setDefaultSectionSize(Metric::kTableRowHeight);
    vheader->setMinimumSectionSize(Metric::kTableRowHeight);

    panelLayout->addWidget(m_tableView, 1);
    panelLayout->addWidget(new RetroScrollBar(m_tableView, m_tablePanel), 0);

    // QTabWidget adds pages directly; wrap the panel so the 4 px tab-to-table
    // gap is part of the Playlist page.
    auto *page = new QFrame(m_tabs);
    auto *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(0, Metric::kTabTableGap, 0, 0);
    pageLayout->setSpacing(0);
    pageLayout->addWidget(m_tablePanel);
    return page;
}

QFrame *MainWindow::buildPlaceholderPage()
{
    m_placeholderPage = new QFrame(m_tabs);
    m_placeholderPage->setObjectName(QStringLiteral("libraryPlaceholderPage"));
    m_placeholderPage->setAttribute(Qt::WA_StyledBackground, true);
    auto *layout = new QVBoxLayout(m_placeholderPage);
    layout->setContentsMargins(Space::k12, Space::k12, Space::k12, Space::k12);
    layout->setSpacing(Space::k4);
    layout->addStretch(1);

    auto *heading = new QLabel(tr("TODO: Library tab"), m_placeholderPage);
    heading->setObjectName(QStringLiteral("placeholderHeading"));
    heading->setAlignment(Qt::AlignCenter);
    layout->addWidget(heading);

    auto *body = new QLabel(tr("TODO: [UNCLEAR] — the reference screenshot does not show the contents of the Library tab."),
                            m_placeholderPage);
    body->setObjectName(QStringLiteral("placeholderBody"));
    body->setAlignment(Qt::AlignCenter);
    body->setWordWrap(true);
    layout->addWidget(body);
    layout->addStretch(1);
    return m_placeholderPage;
}

QFrame *MainWindow::buildStatusBar()
{
    m_statusBar = new QFrame(this);
    m_statusBar->setObjectName(QStringLiteral("statusBar"));
    m_statusBar->setAttribute(Qt::WA_StyledBackground, true);
    m_statusBar->setFixedHeight(Metric::kStatusHeight);
    auto *layout = new QHBoxLayout(m_statusBar);
    layout->setContentsMargins(Metric::kStatusPadL, 0, Space::k4, 0);
    layout->setSpacing(0);

    m_statusLeft = new QLabel(m_statusBar);
    m_statusLeft->setObjectName(QStringLiteral("statusLeft"));
    m_statusLeft->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->addWidget(m_statusLeft, 1);

    m_statusFormat = new QLabel(m_statusBar);
    m_statusFormat->setObjectName(QStringLiteral("statusMeta"));
    m_statusFormat->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    layout->addWidget(m_statusFormat);

    layout->addSpacing(Metric::kStatusDividerGap);
    auto *divider = new QFrame(m_statusBar);
    divider->setObjectName(QStringLiteral("statusDivider"));
    divider->setFixedSize(Stroke::k1, Metric::kStatusDividerHeight);
    layout->addWidget(divider, 0, Qt::AlignVCenter);
    layout->addSpacing(Metric::kStatusDividerGap);

    m_statusCount = new QLabel(m_statusBar);
    m_statusCount->setObjectName(QStringLiteral("statusMeta"));
    m_statusCount->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    layout->addWidget(m_statusCount);
    // Native window decorations provide resizing; no custom size grip is needed.
    return m_statusBar;
}

void MainWindow::buildMenus()
{
    QMenu *file = m_menuBar->addMenu(tr("File"));
    m_loginAction = file->addAction(QIcon(uiString(":/icons/music.svg")), tr("Log in with Deezer…"));
    m_loginAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+L")));
    m_logoutAction = file->addAction(tr("Log out"));
    file->addSeparator();
    QAction *quit = file->addAction(tr("Quit"));
    quit->setShortcut(QKeySequence(QStringLiteral("Ctrl+Q")));
    connect(m_loginAction, &QAction::triggered, this, &MainWindow::showLoginDialog);
    connect(m_logoutAction, &QAction::triggered, this, &MainWindow::logout);
    connect(quit, &QAction::triggered, this, &QWidget::close);

    QMenu *library = m_menuBar->addMenu(tr("Library"));
    QAction *refresh = library->addAction(tr("Refresh"));
    refresh->setShortcut(QKeySequence(QStringLiteral("F5")));
    connect(refresh, &QAction::triggered, this, [this]() {
        if (m_loggedIn) {
            // Pull the account playlists again, then reload the selected view.
            loadDeezerPlaylists();
        }
        onSidebarItem(m_sidebarKey);
    });

    QMenu *playback = m_menuBar->addMenu(tr("Playback"));
    QAction *playPause = playback->addAction(tr("Play / Pause"));
    playPause->setShortcut(QKeySequence(QStringLiteral("Ctrl+Space")));
    connect(playPause, &QAction::triggered, this, &MainWindow::onPlayPause);
    connect(playback->addAction(tr("Previous")), &QAction::triggered, this, &MainWindow::onPrevious);
    connect(playback->addAction(tr("Next")), &QAction::triggered, this, &MainWindow::onNext);
    connect(playback->addAction(tr("Stop")), &QAction::triggered, this, &MainWindow::onStop);
    playback->addSeparator();
    connect(playback->addAction(tr("Toggle shuffle")), &QAction::triggered, this, &MainWindow::toggleShuffle);
    connect(playback->addAction(tr("Cycle repeat mode")), &QAction::triggered, this, &MainWindow::cycleRepeat);
    playback->addSeparator();
    connect(playback->addAction(QIcon(uiString(":/icons/eq.svg")), tr("Equalizer…")), &QAction::triggered,
            this, &MainWindow::showEqualizerDialog);

    QMenu *view = m_menuBar->addMenu(tr("View"));
    connect(view->addAction(tr("Restore reference size (1536 × 1024)")), &QAction::triggered,
            this, &MainWindow::restoreReferenceSize);

    QMenu *tools = m_menuBar->addMenu(tr("Tools"));
    connect(tools->addAction(tr("Equalizer…")), &QAction::triggered, this, &MainWindow::showEqualizerDialog);
    connect(tools->addAction(tr("Settings…")), &QAction::triggered, this, &MainWindow::showSettingsDialog);

    QMenu *help = m_menuBar->addMenu(tr("Help"));
    connect(help->addAction(tr("About Snail")), &QAction::triggered, this, &MainWindow::showAbout);
}

void MainWindow::wireUi()
{
    connect(m_prevBtn, &QPushButton::clicked, this, &MainWindow::onPrevious);
    connect(m_playBtn, &QPushButton::clicked, this, &MainWindow::onPlayPause);
    connect(m_nextBtn, &QPushButton::clicked, this, &MainWindow::onNext);
    connect(m_stopBtn, &QPushButton::clicked, this, &MainWindow::onStop);
    connect(m_shuffleBtn, &QPushButton::clicked, this, &MainWindow::toggleShuffle);
    connect(m_repeatBtn, &QPushButton::clicked, this, &MainWindow::cycleRepeat);
    connect(m_eqBtn, &QPushButton::clicked, this, &MainWindow::showEqualizerDialog);

    connect(m_volume, &QSlider::sliderPressed, this, [this]() { m_volumeDragging = true; });
    connect(m_volume, &QSlider::sliderReleased, this, [this]() { m_volumeDragging = false; });
    connect(m_volume, &QSlider::valueChanged, this, &MainWindow::onVolumeChanged);
    connect(m_seek, &SeekSlider::seekRequested, this, &MainWindow::onSeekRequested);

    connect(m_sidebar, &Sidebar::itemActivated, this, &MainWindow::onSidebarItem);
    connect(m_tableView, &QTableView::clicked, this, [this](const QModelIndex &index) {
        if (index.isValid()) {
            playRow(index.row());
        }
    });
}

// ============================================================================
// Engine lifecycle and credentials
// ============================================================================

void MainWindow::startEngine()
{
    QString error;
    if (m_engine && !m_engine->start(&error)) {
        QMessageBox::warning(this, tr("Audio engine"), error);
    }
}

void MainWindow::onProcessStarted()
{
    if (!m_engine) {
        return;
    }
    m_engine->request(QStringLiteral("engine.hello"), [this](const QJsonValue &, const RpcError &error) {
        if (error.failed) {
            return;
        }
        applySettingsToEngine();
        refreshEqState();
        loadStoredSession();
    });
}

void MainWindow::onProcessStopped(const QString &reason)
{
    Q_UNUSED(reason)
    // EngineClient restarts the sidecar automatically. The demo UI remains
    // interactive while it is unavailable; real playback requests report errors.
}

void MainWindow::send(const QString &method, const QJsonObject &params)
{
    if (!m_engine || !m_engine->isRunning()) {
        reportRpcError(tr("The audio engine is not running"),
                       RpcError{true, QStringLiteral("engine_stopped"), tr("The audio engine is not running."), true});
        return;
    }
    m_engine->request(method, params, [this](const QJsonValue &, const RpcError &error) {
        if (error.failed && error.code != QStringLiteral("cancelled")) {
            reportRpcError(tr("Playback request failed"), error);
        }
    });
}

void MainWindow::reportRpcError(const QString &context, const RpcError &error)
{
    const QString message = error.message.isEmpty() ? tr("Unknown engine error.") : error.message;
    if (error.code == QStringLiteral("auth_expired")) {
        if (m_keychain) {
            m_keychain->removeArl([](bool, const QString &) {});
        }
        enterDemoMode();
    }
    QMessageBox::warning(this, context, message);
}

void MainWindow::applySettingsToEngine()
{
    if (!m_engine || !m_engine->isRunning()) {
        return;
    }
    QSettings settings;
    const QString level = settings.value(QStringLiteral("quality/level"), QStringLiteral("lossless")).toString();
    const bool allowPreview = settings.value(QStringLiteral("quality/allowPreview"), false).toBool();
    m_engine->request(QStringLiteral("quality.set"),
                      QJsonObject{{QStringLiteral("level"), level}, {QStringLiteral("allowPreview"), allowPreview}});
    m_engine->request(QStringLiteral("settings.set"),
                      QJsonObject{{QStringLiteral("gapless"), settings.value(QStringLiteral("audio/gapless"), true).toBool()},
                                  {QStringLiteral("replayGain"), settings.value(QStringLiteral("audio/replayGain"), false).toBool()},
                                  {QStringLiteral("crossfadeMs"), settings.value(QStringLiteral("audio/crossfadeMs"), 0).toInt()},
                                  {QStringLiteral("spectrumEnabled"), settings.value(QStringLiteral("ui/spectrum"), true).toBool()}});
}

void MainWindow::loadStoredSession()
{
    // Developer/support switch: SNAIL_DEMO_MODE=1 skips the keychain session so
    // the reference demo data can be inspected without touching real account data.
    if (qEnvironmentVariableIsSet("SNAIL_DEMO_MODE")) {
        return;
    }
    if (!m_keychain || !m_engine || !m_engine->isRunning()) {
        return;
    }
    const QPointer<MainWindow> self(this);
    m_keychain->readArl([this, self](bool found, const QString &arl, const QString &) {
        if (!self || !found || arl.isEmpty() || !m_engine || !m_engine->isRunning()) {
            return;
        }
        m_engine->request(QStringLiteral("auth.login"), QJsonObject{{QStringLiteral("arl"), arl}},
                          [this, self, arl](const QJsonValue &result, const RpcError &error) {
                              if (!self) {
                                  return;
                              }
                              if (!error.failed) {
                                  const snail::Account account = snail::Account::fromJson(
                                      result.toObject().value(QStringLiteral("account")).toObject());
                                  onLoginSucceeded(account, arl);
                                  return;
                              }
                              if (error.code == QStringLiteral("auth_expired") || error.code == QStringLiteral("invalid_credentials")) {
                                  if (m_keychain) {
                                      m_keychain->removeArl([](bool, const QString &) {});
                                  }
                              }
                              // Stay in signed-out demo mode; no blocking dialog at startup.
                          });
    });
}

void MainWindow::showLoginDialog()
{
    if (m_loggedIn) {
        return;
    }
    if (!m_engine || !m_engine->isRunning()) {
        QMessageBox::warning(this, tr("Log in"), tr("The audio engine is still starting. Try again in a moment."));
        return;
    }
    LoginDialog dialog(m_engine, this);
    connect(&dialog, &LoginDialog::loginSucceeded, this, &MainWindow::onLoginSucceeded);
    dialog.exec();
}

void MainWindow::onLoginSucceeded(const snail::Account &account, const QString &arl)
{
    m_account = account;
    m_loggedIn = true;
    m_account.loggedIn = true;
    if (m_keychain) {
        const QPointer<MainWindow> self(this);
        m_keychain->writeArl(arl, [self](bool, const QString &) {
            Q_UNUSED(self)
        });
    }
    enterRealMode();
    loadFavorites();
    loadDeezerPlaylists();
}

void MainWindow::logout()
{
    if (!m_loggedIn) {
        return;
    }
    send(QStringLiteral("auth.logout"));
    if (m_keychain) {
        m_keychain->removeArl([](bool, const QString &) {});
    }
    enterDemoMode();
}

void MainWindow::enterDemoMode()
{
    m_loggedIn = false;
    m_account = snail::Account();
    m_state = snail::PlayerState();
    m_basePositionMs = 0;
    m_positionClockRunning = false;
    m_searchSeq++;
    m_searchSequenceGuard = true;

    if (m_loginAction) {
        m_loginAction->setVisible(true);
    }
    if (m_logoutAction) {
        m_logoutAction->setVisible(false);
    }

    // Signed-out placeholder playlists. Signed-in mode replaces these with the
    // account's real Deezer playlists fetched at startup.
    m_sidebarKey = QStringLiteral("deezer.liked");
    if (m_sidebar) {
        m_sidebar->setDeezerEntries({
            {QStringLiteral("deezer.liked"), tr("Liked Songs"), QStringLiteral("heart")},
            {QStringLiteral("deezer.demo.nightdrive"), tr("Night Drive"), QStringLiteral("list")},
            {QStringLiteral("deezer.demo.afterdark"), tr("After Dark Mix"), QStringLiteral("list")},
            {QStringLiteral("deezer.demo.chill"), tr("Chill Mix"), QStringLiteral("list")},
        });
        m_sidebar->selectKey(m_sidebarKey);
    }

    m_tracks = m_demoMusic;
    m_demoIndex = 0;
    m_demoPositionMs = 134000; // confirmed reference capture: 2:14
    m_demoDurationMs = m_tracks.isEmpty() ? 0 : m_tracks.first().durationMs;
    m_demoPlaying = true;
    m_demoShuffle = false;
    m_demoRepeat = QStringLiteral("off");
    m_demoVolume = 1.0;
    m_demoClock.restart();

    m_tableModel->setTracks(m_tracks, QStringLiteral("FLAC"));
    m_tableModel->setPlayingTrack(m_tracks.isEmpty() ? QString() : m_tracks.first().id, true);
    m_tabs->setCurrentIndex(0);
    setCoverPlaceholder();
    if (m_spectrum != nullptr) {
        m_spectrum->setVisible(true);
        m_spectrum->setActive(true);
        m_spectrum->setDemoProfile();
    }
    {
        const QSignalBlocker blocker(m_volume);
        m_volume->setValue(100);
    }
    m_volumeLabel->setText(QStringLiteral("100%"));
    updatePlayIcon(true);
    updateShuffleButton();
    updateRepeatButton();
    updateEqButton(m_eqEnabled);
    updateDemoHero();
    updateDemoPositionDisplay();
    updateTrackCount();
}

void MainWindow::enterRealMode()
{
    m_loggedIn = true;
    m_state = snail::PlayerState();
    m_basePositionMs = 0;
    m_positionClockRunning = false;
    m_searchSequenceGuard = false;

    if (m_loginAction) {
        m_loginAction->setVisible(false);
    }
    if (m_logoutAction) {
        m_logoutAction->setVisible(true);
    }

    m_sidebarKey = QStringLiteral("deezer.liked");
    m_playlistsCache.clear();
    m_playlistByKey.clear();
    if (m_sidebar) {
        // Clear demo playlists immediately; loadDeezerPlaylists() replaces this
        // minimal entry with the account's real playlists as soon as they arrive.
        m_sidebar->setDeezerEntries({
            {QStringLiteral("deezer.liked"), tr("Liked Songs"), QStringLiteral("heart")},
        });
        m_sidebar->selectKey(m_sidebarKey);
    }
    m_tracks.clear();
    m_tableModel->setTracks({}, QStringLiteral("—"));
    m_tabs->setCurrentIndex(0);

    if (m_spectrum != nullptr) {
        QSettings settings;
        const bool enabled = settings.value(QStringLiteral("ui/spectrum"), true).toBool();
        m_spectrum->setVisible(enabled);
        m_spectrum->setActive(enabled);
        m_spectrum->clearBins();
    }

    setCoverPlaceholder();
    setHeroText(nullptr, QStringLiteral("—"));
    {
        const QSignalBlocker blocker(m_volume);
        m_volume->setValue(100);
    }
    m_volumeLabel->setText(QStringLiteral("100%"));
    updatePlayIcon(false);
    updateShuffleButton();
    updateRepeatButton();
    setStatusText(tr("Stopped"), QString(), QString(), QStringLiteral("—"), false);
    updateTrackCount();
    refreshEqState();
}

// ============================================================================
// Sidebar, library, search and table data
// ============================================================================

void MainWindow::onSidebarItem(const QString &key)
{
    m_sidebarKey = key;

    if (!m_loggedIn) {
        if (key == QStringLiteral("explore.search")) {
            bool ok = false;
            const QString query = QInputDialog::getText(this, tr("Search — demo placeholder"),
                                                        tr("Search placeholder tracks:"), QLineEdit::Normal,
                                                        QString(), &ok);
            if (!ok || query.trimmed().isEmpty()) {
                return;
            }
            QVector<snail::Track> matches;
            for (const snail::Track &t : m_demoMusic) {
                if (t.title.contains(query.trimmed(), Qt::CaseInsensitive) ||
                    t.artist.contains(query.trimmed(), Qt::CaseInsensitive) ||
                    t.album.contains(query.trimmed(), Qt::CaseInsensitive)) {
                    matches.push_back(t);
                }
            }
            if (matches.isEmpty()) {
                QMessageBox::information(this, tr("Search — demo placeholder"),
                                         tr("No placeholder tracks match “%1”.").arg(query.trimmed()));
                return;
            }
            m_tracks = matches;
            m_demoIndex = 0;
            m_demoPositionMs = 0;
            m_demoDurationMs = matches.first().durationMs;
            m_demoPlaying = true;
            m_demoClock.restart();
            m_tableModel->setTracks(m_tracks, QStringLiteral("FLAC"));
            m_tableModel->setPlayingTrack(m_tracks.first().id, true);
            setCoverPlaceholder();
            if (m_spectrum != nullptr) {
                m_spectrum->setVisible(true);
                m_spectrum->setActive(true);
                m_spectrum->setDemoProfile();
            }
            updatePlayIcon(true);
            updateDemoHero();
            updateDemoPositionDisplay();
            updateTrackCount();
            return;
        }
        if (key == QStringLiteral("explore.browse")) {
            loadDemoBrowse();
            return;
        }
        if (key == QStringLiteral("explore.radio")) {
            loadDemoRadio();
            return;
        }
        loadDemoList(key);
        return;
    }

    // Signed-in mode: Liked Songs is the special first Deezer entry; every
    // account playlist is addressed by its "deezer.playlist.<id>" key.
    if (key == QStringLiteral("deezer.liked")) {
        loadFavorites();
        return;
    }
    if (key.startsWith(QStringLiteral("deezer.playlist."))) {
        openPlaylistByKey(key);
        return;
    }
    if (key == QStringLiteral("explore.search")) {
        runRealSearch();
        return;
    }
    if (key == QStringLiteral("explore.browse") || key == QStringLiteral("explore.radio")) {
        QMessageBox::information(this, tr("TODO: [UNCLEAR]"),
                                 key == QStringLiteral("explore.browse")
                                     ? tr("TODO: [UNCLEAR] — Browse is not shown in the reference and has no engine "
                                          "endpoint yet. Placeholder content is available while signed out.")
                                     : tr("TODO: [UNCLEAR] — Radio is not shown in the reference and has no engine "
                                          "endpoint yet. Placeholder content is available while signed out."));
    }
}

void MainWindow::loadDemoList(const QString &key)
{
    QVector<snail::Track> list;
    if (key == QStringLiteral("deezer.liked")) {
        // Initial signed-out demo view keeps the full reference track list.
        list = m_demoMusic;
    } else if (key == QStringLiteral("deezer.demo.nightdrive")) {
        list = subsetOf(m_demoMusic, {5, 6, 2, 1});
    } else if (key == QStringLiteral("deezer.demo.afterdark")) {
        list = subsetOf(m_demoMusic, {0, 3, 4, 7});
    } else if (key == QStringLiteral("deezer.demo.chill")) {
        list = subsetOf(m_demoMusic, {4, 0, 7, 3, 2});
    } else if (key == QStringLiteral("explore.radio")) {
        list = subsetOf(m_demoMusic, {4, 0, 7, 3, 2, 5, 6, 1});
    } else if (key == QStringLiteral("explore.browse")) {
        list = subsetOf(m_demoMusic, {6, 0, 4, 7, 1, 5, 3, 2});
    } else {
        list = m_demoMusic;
    }
    if (list.isEmpty()) {
        return;
    }

    m_tracks = list;
    m_demoIndex = 0;
    m_demoPositionMs = 0;
    m_demoDurationMs = m_tracks.first().durationMs;
    m_demoPlaying = true;
    m_demoClock.restart();
    m_tableModel->setTracks(m_tracks, QStringLiteral("FLAC"));
    m_tableModel->setPlayingTrack(m_tracks.first().id, true);
    setCoverPlaceholder();
    if (m_spectrum != nullptr) {
        m_spectrum->setVisible(true);
        m_spectrum->setActive(true);
        m_spectrum->setDemoProfile();
    }
    updatePlayIcon(true);
    updateDemoHero();
    updateDemoPositionDisplay();
    updateTrackCount();
}

void MainWindow::loadDemoBrowse()
{
    loadDemoList(QStringLiteral("explore.browse"));
}

void MainWindow::loadDemoRadio()
{
    loadDemoList(QStringLiteral("explore.radio"));
}

void MainWindow::setTableTracks(QVector<snail::Track> tracks, const QString &defaultFormat)
{
    m_tracks = std::move(tracks);
    m_tableModel->setTracks(m_tracks, defaultFormat);
    if (m_loggedIn && m_state.track.has_value()) {
        m_tableModel->setPlayingTrack(m_state.track->id, m_state.isPlaying());
        if (m_state.format.has_value() && !m_state.format->summary().isEmpty()) {
            m_tableModel->setTrackFormat(m_state.track->id, codecLabel(*m_state.format));
        }
    }
    updateTrackCount();
}

void MainWindow::updateTrackCount()
{
    qint64 totalMs = 0;
    for (const snail::Track &t : m_tracks) {
        totalMs += t.durationMs;
    }
    m_statusCount->setText(tr("%1 tracks, %2").arg(m_tracks.size()).arg(snail::formatDuration(totalMs)));
}

void MainWindow::loadFavorites()
{
    if (!m_loggedIn || !m_engine || !m_engine->isRunning()) {
        return;
    }
    const QPointer<MainWindow> self(this);
    m_engine->request(QStringLiteral("library.favorites"), [this, self](const QJsonValue &result, const RpcError &error) {
        if (!self) {
            return;
        }
        if (!m_loggedIn) {
            return;
        }
        if (error.failed) {
            reportRpcError(tr("Could not load Liked Songs"), error);
            return;
        }
        m_favoritesCache = snail::tracksFromArray(result.toObject().value(QStringLiteral("tracks")).toArray());
        m_likeIds.clear();
        for (const snail::Track &t : m_favoritesCache) {
            m_likeIds.insert(t.id);
        }
        setTableTracks(m_favoritesCache, QStringLiteral("—"));
        updateRealUiFromState();
    });
}

void MainWindow::loadDeezerPlaylists()
{
    if (!m_loggedIn || !m_engine || !m_engine->isRunning()) {
        return;
    }
    const QPointer<MainWindow> self(this);
    m_engine->request(QStringLiteral("library.playlists"), [this, self](const QJsonValue &result, const RpcError &error) {
        if (!self || !m_loggedIn) {
            return;
        }
        if (error.failed) {
            reportRpcError(tr("Could not load your Deezer playlists"), error);
            return;
        }
        m_playlistsCache.clear();
        m_playlistByKey.clear();
        QVector<Sidebar::Entry> entries;
        entries.push_back({QStringLiteral("deezer.liked"), tr("Liked Songs"), QStringLiteral("heart")});
        for (const QJsonValue &v : result.toObject().value(QStringLiteral("playlists")).toArray()) {
            const snail::Playlist p = snail::Playlist::fromJson(v.toObject());
            if (p.id.isEmpty()) {
                continue;
            }
            const QString key = QStringLiteral("deezer.playlist.") + p.id;
            if (m_playlistByKey.contains(key)) {
                continue;
            }
            m_playlistsCache.push_back(p);
            m_playlistByKey.insert(key, p);
            entries.push_back({key, p.name.isEmpty() ? tr("Untitled playlist") : p.name, QStringLiteral("list")});
        }
        m_sidebar->setDeezerEntries(entries);

        // If the previously open playlist disappeared after a refresh, follow
        // the sidebar's fallback selection (Liked Songs) instead of leaving the
        // old playlist's tracks on screen.
        const QString selected = m_sidebar->selectedKey();
        if (!selected.isEmpty() && selected != m_sidebarKey) {
            m_sidebarKey = selected;
            onSidebarItem(selected);
        }
    });
}

void MainWindow::openPlaylistByKey(const QString &key)
{
    const auto it = m_playlistByKey.constFind(key);
    if (it == m_playlistByKey.constEnd() || !m_loggedIn || !m_engine || !m_engine->isRunning()) {
        return;
    }
    const QString playlistId = it->id;
    const QPointer<MainWindow> self(this);
    m_engine->request(QStringLiteral("library.playlistTracks"), QJsonObject{{QStringLiteral("id"), playlistId}},
                      [this, self, key](const QJsonValue &result, const RpcError &error) {
                          if (!self || !m_loggedIn) {
                              return;
                          }
                          if (error.failed) {
                              reportRpcError(tr("Could not open the playlist"), error);
                              return;
                          }
                          // Ignore a stale response if another sidebar entry was selected meanwhile.
                          if (m_sidebarKey != key) {
                              return;
                          }
                          const QVector<snail::Track> tracks =
                              snail::tracksFromArray(result.toObject().value(QStringLiteral("tracks")).toArray());
                          setTableTracks(tracks, QStringLiteral("\u2014"));
                          updateRealUiFromState();
                      });
}
void MainWindow::runRealSearch()
{
    if (!m_engine || !m_engine->isRunning()) {
        return;
    }
    bool ok = false;
    const QString query = QInputDialog::getText(this, tr("Search Deezer"), tr("Search for:"), QLineEdit::Normal,
                                                QString(), &ok);
    if (!ok || query.trimmed().isEmpty()) {
        return;
    }
    const quint64 seq = ++m_searchSeq;
    m_searchSequenceGuard = true;
    const QPointer<MainWindow> self(this);
    m_engine->request(QStringLiteral("catalog.search"), QJsonObject{{QStringLiteral("query"), query.trimmed()}},
                      [this, self, seq](const QJsonValue &result, const RpcError &error) {
                          if (!self || seq != m_searchSeq) {
                              return;
                          }
                          if (error.failed) {
                              reportRpcError(tr("Search failed"), error);
                              return;
                          }
                          const snail::SearchResults results = snail::SearchResults::fromJson(result.toObject());
                          setTableTracks(results.tracks, QStringLiteral("—"));
                          updateRealUiFromState();
                          if (results.tracks.isEmpty()) {
                              QMessageBox::information(this, tr("Search Deezer"), tr("No tracks were returned for that search."));
                          }
                      });
}

void MainWindow::playRow(int row)
{
    const snail::Track *track = m_tableModel->trackAt(row);
    if (track == nullptr) {
        return;
    }
    if (m_loggedIn) {
        playRealRow(row);
    } else {
        playDemoRow(row);
    }
}

void MainWindow::playDemoRow(int row)
{
    const snail::Track *track = m_tableModel->trackAt(row);
    if (track == nullptr) {
        return;
    }
    m_demoIndex = row;
    m_demoDurationMs = track->durationMs;
    m_demoPositionMs = 0;
    m_demoPlaying = true;
    m_demoClock.restart();
    m_tableModel->setPlayingTrack(track->id, true);
    updatePlayIcon(true);
    updateDemoHero();
    updateDemoPositionDisplay();
    if (m_spectrum != nullptr) {
        m_spectrum->setVisible(true);
        m_spectrum->setActive(true);
        m_spectrum->setDemoProfile();
    }
}

void MainWindow::playRealRow(int row)
{
    if (!m_loggedIn || !m_engine || !m_engine->isRunning()) {
        return;
    }
    if (row < 0 || row >= static_cast<int>(m_tracks.size())) {
        return;
    }
    QJsonArray array;
    for (const snail::Track &t : m_tracks) {
        array.push_back(t.toJson());
    }
    send(QStringLiteral("player.playTracks"),
         QJsonObject{{QStringLiteral("tracks"), array}, {QStringLiteral("startIndex"), row}});
}

// ============================================================================
// Playback controls and display updates
// ============================================================================

void MainWindow::onPlayPause()
{
    if (!m_loggedIn) {
        if (m_tracks.isEmpty()) {
            return;
        }
        m_demoPlaying = !m_demoPlaying;
        if (m_demoPlaying && m_demoPositionMs >= m_demoDurationMs && m_demoDurationMs > 0) {
            m_demoPositionMs = 0;
        }
        m_demoClock.restart();
        updatePlayIcon(m_demoPlaying);
        updateDemoHero();
        updateDemoPositionDisplay();
        return;
    }

    if (m_state.queueLength == 0 && !m_tracks.isEmpty()) {
        playRealRow(0);
        return;
    }
    send(QStringLiteral("player.togglePause"));
}

void MainWindow::onPrevious()
{
    if (!m_loggedIn) {
        if (m_tracks.isEmpty()) {
            return;
        }
        if (m_demoPositionMs > 3000) {
            m_demoPositionMs = 0;
            m_demoClock.restart();
            updateDemoPositionDisplay();
            return;
        }
        const int n = static_cast<int>(m_tracks.size());
        playDemoRow((m_demoIndex - 1 + n) % n);
        return;
    }
    send(QStringLiteral("player.prev"));
}

void MainWindow::onNext()
{
    if (!m_loggedIn) {
        if (m_tracks.isEmpty()) {
            return;
        }
        if (m_demoIndex + 1 < static_cast<int>(m_tracks.size())) {
            playDemoRow(m_demoIndex + 1);
        } else if (m_demoRepeat == QStringLiteral("all") || m_demoRepeat == QStringLiteral("one")) {
            playDemoRow(0);
        } else {
            onStop();
        }
        return;
    }
    send(QStringLiteral("player.next"));
}

void MainWindow::onStop()
{
    if (!m_loggedIn) {
        m_demoPlaying = false;
        m_demoPositionMs = 0;
        m_demoClock.restart();
        updatePlayIcon(false);
        updateDemoHero();
        updateDemoPositionDisplay();
        return;
    }
    send(QStringLiteral("player.stop"));
}

void MainWindow::toggleShuffle()
{
    if (!m_loggedIn) {
        m_demoShuffle = !m_demoShuffle;
        updateShuffleButton();
        return;
    }
    send(QStringLiteral("player.shuffle"), QJsonObject{{QStringLiteral("on"), !m_state.shuffle}});
}

void MainWindow::cycleRepeat()
{
    if (!m_loggedIn) {
        m_demoRepeat = cycleRepeatMode(m_demoRepeat);
        updateRepeatButton();
        return;
    }
    const QString current = m_state.repeat.isEmpty() ? QStringLiteral("off") : m_state.repeat;
    send(QStringLiteral("player.repeat"), QJsonObject{{QStringLiteral("mode"), cycleRepeatMode(current)}});
}

void MainWindow::onVolumeChanged(int value)
{
    if (m_updatingVolume) {
        return;
    }
    m_volumeLabel->setText(QStringLiteral("%1%").arg(value));
    if (!m_loggedIn) {
        m_demoVolume = static_cast<double>(value) / 100.0;
        return;
    }
    send(QStringLiteral("player.volume"), QJsonObject{{QStringLiteral("value"), static_cast<double>(value) / 100.0}});
}

void MainWindow::onSeekRequested(int positionMs)
{
    if (!m_loggedIn) {
        m_demoPositionMs = std::clamp<qint64>(positionMs, 0, std::max<qint64>(0, m_demoDurationMs));
        if (m_demoPlaying) {
            m_demoClock.restart();
        }
        updateDemoPositionDisplay();
        return;
    }
    if (!m_state.track.has_value()) {
        return;
    }
    const qint64 duration = m_state.durationMs > 0 ? m_state.durationMs : m_state.track->durationMs;
    m_basePositionMs = std::clamp<qint64>(positionMs, 0, std::max<qint64>(0, duration));
    m_positionClock.restart();
    send(QStringLiteral("player.seek"), QJsonObject{{QStringLiteral("positionMs"), m_basePositionMs}});
    updateRealPositionDisplay();
}

void MainWindow::onPositionTick()
{
    if (!m_loggedIn) {
        if (m_demoPlaying) {
            const qint64 delta = m_demoClock.restart();
            m_demoPositionMs += delta;
            if (m_demoDurationMs > 0 && m_demoPositionMs >= m_demoDurationMs) {
                if (m_demoRepeat == QStringLiteral("one")) {
                    m_demoPositionMs %= m_demoDurationMs;
                } else if (m_demoIndex + 1 < static_cast<int>(m_tracks.size())) {
                    playDemoRow(m_demoIndex + 1);
                    return;
                } else if (m_demoRepeat == QStringLiteral("all") && !m_tracks.isEmpty()) {
                    playDemoRow(0);
                    return;
                } else {
                    m_demoPositionMs = m_demoDurationMs;
                    m_demoPlaying = false;
                    m_demoClock.restart();
                    updatePlayIcon(false);
                    updateDemoHero();
                }
            }
        } else {
            m_demoClock.restart();
        }
        updateDemoPositionDisplay();
        return;
    }
    updateRealPositionDisplay();
}

void MainWindow::updatePlayIcon(bool playing)
{
    m_playBtn->setIcon(QIcon(playing ? uiString(":/icons/pause.svg") : uiString(":/icons/play.svg")));
    m_playBtn->setAccessibleName(playing ? tr("Pause") : tr("Play"));
    m_playBtn->setToolTip(playing ? tr("Pause") : tr("Play"));
}

void MainWindow::updateShuffleButton()
{
    const bool on = m_loggedIn ? m_state.shuffle : m_demoShuffle;
    m_shuffleBtn->setChecked(on);
    m_shuffleBtn->setToolTip(on ? tr("Shuffle: on") : tr("Shuffle: off"));
}

void MainWindow::updateRepeatButton()
{
    QString mode = m_loggedIn ? m_state.repeat : m_demoRepeat;
    if (mode.isEmpty()) {
        mode = QStringLiteral("off");
    }
    m_repeatBtn->setChecked(mode != QStringLiteral("off"));
    m_repeatBtn->setIcon(QIcon(mode == QStringLiteral("one") ? uiString(":/icons/repeat-one.svg")
                                                              : uiString(":/icons/repeat.svg")));
    const QString label = mode == QStringLiteral("one") ? tr("Repeat: one")
                          : mode == QStringLiteral("all") ? tr("Repeat: all")
                                                          : tr("Repeat: off");
    m_repeatBtn->setToolTip(label);
    m_repeatBtn->setAccessibleName(label);
}

void MainWindow::updateEqButton(bool enabled)
{
    m_eqEnabled = enabled;
    if (m_eqBtn != nullptr) {
        const QSignalBlocker blocker(m_eqBtn);
        m_eqBtn->setChecked(enabled);
        m_eqBtn->setToolTip(enabled ? tr("Equalizer: on") : tr("Equalizer: off"));
    }
}

void MainWindow::setHeroText(const snail::Track *track, const QString &formatLine)
{
    if (track != nullptr) {
        m_titleLabel->setText(track->title);
        m_artistLabel->setText(track->artist);
        m_albumLabel->setText(track->album.isEmpty() ? QStringLiteral("—") : track->album);
    } else {
        m_titleLabel->setText(tr("Nothing playing"));
        m_artistLabel->setText(tr("Select a track to begin"));
        m_albumLabel->clear();
    }
    m_formatLabel->setText(formatLine.isEmpty() ? QStringLiteral("—") : formatLine);
}

void MainWindow::setStatusText(const QString &prefix, const QString &title, const QString &artist,
                               const QString &formatLine, bool hasTrack)
{
    if (hasTrack) {
        m_statusLeft->setText(tr("%1: %2 — %3").arg(prefix, title, artist));
    } else {
        m_statusLeft->setText(prefix);
    }
    m_statusFormat->setText(formatLine.isEmpty() ? QStringLiteral("—") : formatLine);
}

void MainWindow::updateDemoHero()
{
    if (m_tracks.isEmpty() || m_demoIndex < 0 || m_demoIndex >= static_cast<int>(m_tracks.size())) {
        setHeroText(nullptr, QStringLiteral("—"));
        setStatusText(tr("Stopped"), QString(), QString(), QStringLiteral("—"), false);
        return;
    }
    const snail::Track &track = m_tracks.at(m_demoIndex);
    const QString formatLine = demoFormatInfo().summary();
    setHeroText(&track, formatLine);
    QString prefix = tr("Playing");
    if (!m_demoPlaying) {
        prefix = m_demoPositionMs <= 0 ? tr("Stopped") : tr("Paused");
    }
    setStatusText(prefix, track.title, track.artist, formatLine, true);
}

void MainWindow::updateDemoPositionDisplay()
{
    if (m_seek == nullptr) {
        return;
    }
    const qint64 duration = std::max<qint64>(1, m_demoDurationMs);
    const qint64 pos = std::clamp<qint64>(m_demoPositionMs, 0, duration);
    if (!m_seek->isDragging() && !m_seek->isSliderDown()) {
        m_seek->setRange(0, static_cast<int>(std::min<qint64>(duration, 2147483647)));
        m_seek->setValue(static_cast<int>(pos));
        m_posLabel->setText(snail::formatDuration(pos));
    }
    m_durLabel->setText(snail::formatDuration(duration));
}

void MainWindow::updateRealPositionDisplay()
{
    if (m_seek == nullptr) {
        return;
    }
    qint64 duration = m_state.durationMs;
    if (duration <= 0 && m_state.track.has_value()) {
        duration = m_state.track->durationMs;
    }
    if (duration <= 0) {
        if (!m_seek->isSliderDown()) {
            m_seek->setRange(0, 1);
            m_seek->setValue(0);
        }
        m_posLabel->setText(QStringLiteral("0:00"));
        m_durLabel->setText(QStringLiteral("0:00"));
        return;
    }
    qint64 pos = m_basePositionMs;
    if (m_positionClockRunning) {
        pos += m_positionClock.elapsed();
    }
    pos = std::clamp<qint64>(pos, 0, duration);
    if (!m_seek->isDragging() && !m_seek->isSliderDown()) {
        m_seek->setRange(0, static_cast<int>(std::min<qint64>(duration, 2147483647)));
        m_seek->setValue(static_cast<int>(pos));
        m_posLabel->setText(snail::formatDuration(pos));
    }
    m_durLabel->setText(snail::formatDuration(duration));
}

void MainWindow::handlePlayerState(const QJsonObject &payload)
{
    if (!m_loggedIn) {
        return;
    }
    m_state = snail::PlayerState::fromJson(payload);
    m_basePositionMs = m_state.positionMs;
    if (m_state.isPlaying()) {
        m_positionClock.restart();
        m_positionClockRunning = true;
    } else {
        m_positionClockRunning = false;
    }
    updateRealUiFromState();
    updateRealPositionDisplay();
}

void MainWindow::updateRealUiFromState()
{
    const bool hasTrack = m_state.track.has_value();
    QString formatLine = QStringLiteral("—");
    if (m_state.format.has_value() && !m_state.format->summary().isEmpty()) {
        formatLine = m_state.format->summary();
    } else if (m_state.state == QStringLiteral("loading")) {
        formatLine = tr("Resolving stream…");
    }

    if (hasTrack) {
        const snail::Track &track = *m_state.track;
        setHeroText(&track, formatLine);
        if (track.artworkUrl.isEmpty()) {
            m_currentCoverUrl.clear();
            setCoverPlaceholder();
        } else {
            requestCover(track.artworkUrl);
        }
        m_tableModel->setPlayingTrack(track.id, m_state.isPlaying());
        if (m_state.format.has_value() && !codecLabel(*m_state.format).isEmpty()) {
            m_tableModel->setTrackFormat(track.id, codecLabel(*m_state.format));
        }
    } else {
        setHeroText(nullptr, formatLine);
        m_currentCoverUrl.clear();
        setCoverPlaceholder();
        m_tableModel->setPlayingTrack(QString(), false);
    }

    updatePlayIcon(m_state.state == QStringLiteral("playing"));
    updateShuffleButton();
    updateRepeatButton();

    if (!m_volumeDragging) {
        const int value = std::clamp(static_cast<int>(m_state.volume * 100.0 + 0.5), 0, 100);
        m_updatingVolume = true;
        m_volume->setValue(value);
        m_updatingVolume = false;
        m_volumeLabel->setText(QStringLiteral("%1%").arg(value));
    }

    if (m_spectrum != nullptr) {
        m_spectrum->setVisible(m_state.spectrumEnabled);
        m_spectrum->setActive(m_state.spectrumEnabled);
    }

    QString prefix = tr("Stopped");
    if (m_state.state == QStringLiteral("playing")) {
        prefix = tr("Playing");
    } else if (m_state.state == QStringLiteral("paused")) {
        prefix = tr("Paused");
    } else if (m_state.state == QStringLiteral("loading")) {
        prefix = tr("Loading");
    } else if (m_state.state == QStringLiteral("errored")) {
        prefix = m_state.error.isEmpty() ? tr("Playback error") : m_state.error;
    }
    if (hasTrack) {
        setStatusText(prefix, m_state.track->title, m_state.track->artist, formatLine, true);
    } else {
        setStatusText(prefix, QString(), QString(), formatLine, false);
    }
}

// ============================================================================
// Engine events
// ============================================================================

void MainWindow::onEngineEvent(const QString &name, const QJsonObject &payload)
{
    if (name == QStringLiteral("player.state")) {
        handlePlayerState(payload);
    } else if (name == QStringLiteral("spectrum.frame")) {
        if (m_loggedIn && m_spectrum != nullptr) {
            const QJsonArray bins = payload.value(QStringLiteral("bins")).toArray();
            if (!bins.isEmpty()) {
                m_spectrum->setBins(bins);
            }
        }
    } else if (name == QStringLiteral("quality.unavailable")) {
        if (m_loggedIn) {
            handleQualityOffer(payload);
        }
    } else if (name == QStringLiteral("auth.changed")) {
        const bool loggedIn = payload.value(QStringLiteral("loggedIn")).toBool();
        if (!loggedIn && m_loggedIn) {
            if (m_keychain) {
                m_keychain->removeArl([](bool, const QString &) {});
            }
            enterDemoMode();
        }
    }
}

// ============================================================================
// Artwork
// ============================================================================

void MainWindow::setCoverPlaceholder()
{
    if (m_artwork == nullptr) {
        return;
    }
    const QPixmap pixmap = QIcon(uiString(":/cover_placeholder.svg")).pixmap(Metric::kArtworkWidth, Metric::kArtworkHeight);
    m_artwork->setPixmap(pixmap);
}

void MainWindow::requestCover(const QString &url)
{
    if (url == m_currentCoverUrl) {
        return;
    }
    m_currentCoverUrl = url;
    if (url.isEmpty()) {
        setCoverPlaceholder();
        return;
    }
    const QUrl parsed(url);
    if (parsed.scheme() != QStringLiteral("https")) {
        setCoverPlaceholder();
        return;
    }
    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/artwork");
    QDir().mkpath(cacheDir);
    const QString fileName = QString::fromLatin1(
        QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256).toHex()) + QStringLiteral(".img");
    const QString cachePath = cacheDir + QLatin1Char('/') + fileName;
    QFile cacheFile(cachePath);
    if (cacheFile.open(QIODevice::ReadOnly) && cacheFile.size() > 0 && cacheFile.size() < 6 * 1024 * 1024) {
        const QByteArray cached = cacheFile.readAll();
        cacheFile.close();
        applyCoverImage(cached, url);
        return;
    }
    if (m_network == nullptr) {
        setCoverPlaceholder();
        return;
    }
    QNetworkRequest request(parsed);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setMaximumRedirectsAllowed(3);
    request.setTransferTimeout(15000);
    request.setRawHeader("User-Agent", "Snail/0.1");
    QNetworkReply *reply = m_network->get(request);
    const QPointer<MainWindow> self(this);
    connect(reply, &QNetworkReply::finished, this, [this, self, reply, url, cachePath]() {
        reply->deleteLater();
        if (!self) {
            return;
        }
        const QByteArray bytes = reply->readAll();
        if (reply->error() != QNetworkReply::NoError || bytes.isEmpty() || bytes.size() > 6 * 1024 * 1024) {
            if (url == m_currentCoverUrl) {
                setCoverPlaceholder();
            }
            return;
        }
        if (url != m_currentCoverUrl) {
            return;
        }
        QFile out(cachePath);
        if (out.open(QIODevice::WriteOnly)) {
            out.write(bytes);
        }
        applyCoverImage(bytes, url);
    });
}

void MainWindow::applyCoverImage(const QByteArray &bytes, const QString &url)
{
    if (url != m_currentCoverUrl || m_artwork == nullptr) {
        return;
    }
    QPixmap pixmap;
    if (!pixmap.loadFromData(bytes)) {
        setCoverPlaceholder();
        return;
    }
    m_artwork->setPixmap(pixmap.scaled(Metric::kArtworkWidth, Metric::kArtworkHeight,
                                       Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
}

// ============================================================================
// Window actions
// ============================================================================

void MainWindow::restoreReferenceSize()
{
    if (isMaximized()) {
        showNormal();
    }
    resize(Metric::kCanvasWidth, Metric::kCanvasHeight);
}
