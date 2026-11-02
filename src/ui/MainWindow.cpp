#include "MainWindow.h"
#include "AppIcons.h"
#include "AppStyle.h"
#include "AboutDialog.h"
#include "PreviewWidget.h"
#include "StudioModeWidget.h"
#include "ScenePanel.h"
#include "SourcePanel.h"
#include "AudioMixerPanel.h"
#include "LowerThirdPanel.h"
#include "LowerThirdRenderer.h"
#include "SettingsDialog.h"
#include "AudioPropertiesDialog.h"
#include "../core/CaptureManager.h"
#include "../core/VideoCapture.h"
#include "../core/ScreenCapture.h"
#include "../core/AudioCapture.h"
#include "../core/Source.h"
#include <QToolBar>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QStatusBar>
#include <QMessageBox>
#include <QCloseEvent>
#include <QFileDialog>
#include <QStandardPaths>
#include <QTimer>
#include <QApplication>
#include <QShortcut>
#include <QSettings>
#include <QPainter>
#include <QDateTime>
#include <QFileInfo>
#include <QMetaObject>

namespace UI {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("OBX LIVESTREAM — Professional Broadcast Studio");
    setMinimumSize(1400, 850);
    resize(1600, 950);
    

    
    // Initialize core components
    m_captureManager = std::make_shared<Core::CaptureManager>();
    m_previewCompositor.reset(new Core::SceneCompositor());
    m_programCompositor.reset(new Core::SceneCompositor());
    m_recorder = std::make_shared<Core::Recorder>();
    m_streamer = std::make_shared<Core::Streamer>();
    m_autoSwitcher = std::make_shared<Core::AutoSwitcher>();
    m_micCapture = std::make_shared<Core::AudioCapture>();
    m_desktopCapture = std::make_shared<Core::AudioCapture>();
    m_audioMixer = std::make_shared<Core::AudioMixer>();  // Step 5: audio master clock
    m_frameTiming = std::make_shared<Core::FrameTimingController>();  // Step 8: frame timing
    // Step 2: Move audio capture to dedicated thread
    m_audioCaptureThread = new QThread(this);
    m_micCapture->moveToThread(m_audioCaptureThread);
    m_desktopCapture->moveToThread(m_audioCaptureThread);
    m_audioCaptureThread->start();
    
    // Initialize lower third managers
    m_previewLowerThirdMgr = new LowerThirdManager(this);
    m_programLowerThirdMgr = new LowerThirdManager(this);
    
    // Connect lower third state changes to trigger preview updates
    connect(m_previewLowerThirdMgr, &LowerThirdManager::stateChanged,
            this, &MainWindow::updatePreviews);
    connect(m_programLowerThirdMgr, &LowerThirdManager::stateChanged,
            this, &MainWindow::updatePreviews);
    
    // Setup UI
    setupUI();
    setupMenuBar();
    setupToolBar();
    setupDocks();
    setupStatusBar();

    // Capture clean launch dock layout as reset baseline.
    m_defaultDockState = saveState();
    
    // Set output/canvas size from settings (default 16:9 landscape)
    applyOutputSizeFromSettings();
    
    // Load saved scenes or create defaults
    loadScenesFromSettings();

    // Connect signals
    connectSignals();
    
    // Restore window geometry (dock layout is intentionally reset to default on launch).
    QSettings winSettings;
    QByteArray geom = winSettings.value("mainWindow/geometry").toByteArray();
    if (!geom.isEmpty()) {
        restoreGeometry(geom);
    }

    // Start maximized and always force default dock baseline.
    QTimer::singleShot(0, this, [this]() {
        setWindowState(windowState() | Qt::WindowMaximized);
        onResetDockView();
    });

    // Set initial scenes
    if (!m_scenes.isEmpty()) {
        // Program starts with first scene (live)
        m_programScene = m_scenes.first();
        m_programCompositor->setScene(m_programScene);
        m_studioModeWidget->setProgramScene(m_programScene);
        
        // Preview starts with second scene (if available) or same as program
        m_previewScene = m_scenes.size() > 1 ? m_scenes[1] : m_scenes.first();
        m_previewCompositor->setScene(m_previewScene);
        m_studioModeWidget->setPreviewScene(m_previewScene);
        
        m_scenePanel->setActiveScene(m_programScene->id());
        m_sourcePanel->setScene(m_previewScene);
        
        if (m_autoSwitcher) {
            m_autoSwitcher->setCurrentScene(m_programScene->id());
        }
    }

    // Step 1: Dedicated render thread — compositing runs off main thread
    m_renderPipeline = std::make_shared<Core::RenderPipeline>();
    m_renderPipeline->setCaptureManager(m_captureManager.get());
    m_renderPipeline->setOutputSize(m_previewCompositor->outputSize());
    m_renderPipeline->setPreviewScene(m_previewScene);
    m_renderPipeline->setProgramScene(m_programScene);
    m_renderPipeline->setTransitionStyle(static_cast<int>(m_studioModeWidget->transitionStyle()));
    connect(m_renderPipeline.get(), &Core::RenderPipeline::previewFrameReady, this, [this](const QImage& frame) {
        QImage f = frame;
        if (!f.isNull() && m_previewLowerThirdMgr && m_previewLowerThirdMgr->isActive()) {
            const LowerThirdItem* item = m_previewLowerThirdMgr->getCurrentItem();
            if (item) {
                LowerThirdRenderer renderer;
                QImage overlay = renderer.renderLowerThird(f, item, m_previewLowerThirdMgr->getAnimationProgress());
                if (!overlay.isNull()) f = overlay;
            }
        }
        if (m_studioModeWidget) m_studioModeWidget->updatePreviewFrame(f);
    }, Qt::QueuedConnection);
    connect(m_renderPipeline.get(), &Core::RenderPipeline::programFrameReady, this, [this](const QImage& frame) {
        QImage f = frame;
        if (!f.isNull() && m_programLowerThirdMgr && m_programLowerThirdMgr->isActive()) {
            const LowerThirdItem* item = m_programLowerThirdMgr->getCurrentItem();
            if (item) {
                LowerThirdRenderer renderer;
                QImage overlay = renderer.renderLowerThird(f, item, m_programLowerThirdMgr->getAnimationProgress());
                if (!overlay.isNull()) f = overlay;
            }
        }
        if (m_studioModeWidget) m_studioModeWidget->updateProgramFrame(f);
        // Step 5: Audio master clock; Step 8: Frame timing (no dup, no drop)
        qint64 audioPts = (m_audioMixer && m_audioMixer->isRunning()) ? m_audioMixer->getCurrentPtsMs() : -1;
        if (m_isRecording || m_isStreaming) {
            if (m_frameTiming && m_frameTiming->shouldOutputVideoFrame(audioPts)) {
                qint64 outputPts = m_frameTiming->getOutputPtsMs();
                if (m_isRecording && m_recorder) m_recorder->addVideoFrame(f, outputPts);
                if (m_isStreaming && m_streamer) m_streamer->addVideoFrame(f, outputPts);
                m_frameTiming->onVideoFrameOutput();
            }
        }
    }, Qt::QueuedConnection);
    connect(m_renderPipeline.get(), &Core::RenderPipeline::programSceneChanged, this, [this](std::shared_ptr<Core::Scene> scene) {
        m_programScene = scene;
        m_programCompositor->setScene(m_programScene);
        m_studioModeWidget->setProgramScene(m_programScene);
        m_scenePanel->setActiveScene(m_programScene->id());
        m_autoSwitcher->setCurrentScene(m_programScene->id());
        if (m_renderPipeline) m_renderPipeline->setProgramScene(m_programScene);  // Sync pipeline state
        m_transitionInProgress = false;
        if (scene) m_statusLabel->setText(QString("⚡ TRANSITIONED to: %1").arg(scene->name()));
    }, Qt::QueuedConnection);
    connect(m_studioModeWidget, &StudioModeWidget::transitionStyleChanged, this, [this](TransitionStyle s) {
        if (m_renderPipeline) m_renderPipeline->setTransitionStyle(static_cast<int>(s));
    });
    
    // Apply auto-switcher settings from dialog (which loads from QSettings)
    if (m_autoSwitcher) {
        m_autoSwitcher->setInactivityTimeout(m_settingsDialog->getInactivityTimeout());
        m_autoSwitcher->setCycleInterval(m_settingsDialog->getCycleInterval());
        bool cycleEnabled = m_settingsDialog->isAutoCycleEnabled();
        m_autoSwitcher->setCycleEnabled(cycleEnabled);
        
        bool autoSwitchEnabled = m_settingsDialog->isAutoSwitcherEnabled();
        m_autoSwitchButton->setChecked(autoSwitchEnabled);
        m_autoSwitcher->setEnabled(autoSwitchEnabled);
        if (autoSwitchEnabled) {
             m_autoSwitcher->setCycleEnabled(cycleEnabled);
             m_autoSwitchButton->setText("Auto-Switch: ON");
        }
    }
    
    // Start persistent audio capture for monitoring/meters (with broadcast-quality defaults)
    m_micCapture->ensureBroadcastDefaultFilters();
    m_desktopCapture->ensureBroadcastDefaultFilters();
    
    // Setup Smart Ducking
    m_duckingFilter = std::make_shared<Core::DuckingFilter>();
    m_desktopCapture->addFilter(m_duckingFilter);
    
    // Connect Mic levels to Ducking Filter trigger
    connect(m_micCapture.get(), &Core::AudioCapture::levelReady, this, [this](float level) {
        if (m_duckingFilter) m_duckingFilter->setExternalTriggerLevel(level);
    });

    auto recorderSettings = m_settingsDialog->getRecorderSettings();
    QString micId = recorderSettings.audioInputDeviceId.isEmpty() ? QStringLiteral("default") : recorderSettings.audioInputDeviceId;
    QMetaObject::invokeMethod(m_micCapture.get(), "start", Qt::QueuedConnection,
        Q_ARG(QString, micId), Q_ARG(int, recorderSettings.audioSampleRate), Q_ARG(int, recorderSettings.audioChannels));
    
    // Dedicated render thread (Step 1) — compositing runs off main thread
    QTimer::singleShot(200, this, [this]() {
        if (m_renderPipeline) m_renderPipeline->start();
    });

    m_autoSaveTimer = new QTimer(this);
    connect(m_autoSaveTimer, &QTimer::timeout, this, &MainWindow::saveScenesToSettings);
    m_autoSaveTimer->start(kAutoSaveIntervalMs);

    QShortcut* recordShortcut = new QShortcut(QKeySequence("Ctrl+R"), this);
    connect(recordShortcut, &QShortcut::activated, this, &MainWindow::onStartStopRecording);
    QShortcut* transitionShortcut = new QShortcut(QKeySequence(Qt::Key_T), this);
    connect(transitionShortcut, &QShortcut::activated, this, &MainWindow::onTransitionRequested);
    QShortcut* streamShortcut = new QShortcut(QKeySequence("Ctrl+L"), this);
    connect(streamShortcut, &QShortcut::activated, this, &MainWindow::onStartStopStreaming);
    for (int i = 1; i <= 9; ++i) {
        QShortcut* sceneShortcut = new QShortcut(QKeySequence(QString("Ctrl+%1").arg(i)), this);
        connect(sceneShortcut, &QShortcut::activated, this, [this, i]() {
            if (i <= m_scenes.size()) {
                onSceneSelected(m_scenes[i - 1]->id());
            }
        });
    }
    m_studioModeWidget->setShowFPS(m_settingsDialog->getShowFPS());
}

MainWindow::~MainWindow() {
    if (m_renderPipeline) m_renderPipeline->stop();
    if (m_audioCaptureThread && m_audioCaptureThread->isRunning()) {
        m_audioCaptureThread->quit();
        m_audioCaptureThread->wait(2000);
    }
}

void MainWindow::setupUI() {
    // Create central studio mode widget
    m_studioModeWidget = new StudioModeWidget(this);
    setCentralWidget(m_studioModeWidget);
    
    // Create settings dialog
    m_settingsDialog = new SettingsDialog(this);
}

void MainWindow::setupMenuBar() {
    QMenuBar* menuBar = new QMenuBar(this);
    setMenuBar(menuBar);
    
    // File menu
    QMenu* fileMenu = menuBar->addMenu("&File");
    
    QAction* newSceneAction = fileMenu->addAction("New Scene");
    connect(newSceneAction, &QAction::triggered, this, [this]() {
        m_scenePanel->raise();
    });
    
    fileMenu->addSeparator();
    
    QAction* settingsAction = fileMenu->addAction("Settings...");
    settingsAction->setShortcut(QKeySequence::Preferences);
    connect(settingsAction, &QAction::triggered, this, &MainWindow::onShowSettings);
    
    fileMenu->addSeparator();
    
    QAction* exitAction = fileMenu->addAction("Exit");
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &MainWindow::close);
    
    // View menu
    QMenu* viewMenu = menuBar->addMenu("&View");
    
    QAction* showScenesAction = viewMenu->addAction("Show Scenes");
    connect(showScenesAction, &QAction::triggered, this, [this]() {
        m_sceneDock->show();
    });
    
    QAction* showSourcesAction = viewMenu->addAction("Show Sources");
    connect(showSourcesAction, &QAction::triggered, this, [this]() {
        m_sourceDock->show();
    });
    
    viewMenu->addSeparator();
    
    QAction* resetDockAction = viewMenu->addAction("Reset Dock View");
    resetDockAction->setShortcut(QKeySequence("Ctrl+Shift+R")); // Cmd+Shift+R on macOS
    resetDockAction->setToolTip("Restore dock panels to default layout (bottom, side by side)");
    connect(resetDockAction, &QAction::triggered, this, &MainWindow::onResetDockView);
    
    // Help menu
    QMenu* helpMenu = menuBar->addMenu("&Help");
    
    QAction* shortcutsAction = helpMenu->addAction("Keyboard Shortcuts");
    shortcutsAction->setShortcut(QKeySequence(Qt::Key_F1));
    connect(shortcutsAction, &QAction::triggered, this, [this]() {
        QMessageBox::about(this, "Keyboard Shortcuts",
            "Recording & Streaming\n"
            "  Ctrl+R  Start/Stop Recording\n"
            "  Ctrl+L  Go Live / End Stream\n\n"
            "Studio Mode\n"
            "  T       Transition Preview to Program\n\n"
            "Scene Selection\n"
            "  Ctrl+1–9  Select scene 1–9 for preview\n\n"
            "Panels\n"
            "  Ctrl+Shift+R  Reset dock layout\n"
            "  Ctrl+D       Duplicate (in Scenes/Sources)\n"
            "  Ctrl+C       Copy | Ctrl+V Paste\n"
            "  Ctrl+↑/↓     Move source up/down\n\n"
            "General\n"
            "  Ctrl+,   Settings\n"
            "  Ctrl+Q   Quit");
    });
    helpMenu->addSeparator();
    QAction* aboutAction = helpMenu->addAction("About OBX LIVESTREAM");
    connect(aboutAction, &QAction::triggered, this, [this]() {
        UI::AboutDialog dialog(this);
        dialog.exec();
    });
}

void MainWindow::setupToolBar() {
    QToolBar* toolbar = addToolBar("Main Toolbar");
    toolbar->setObjectName("mainToolbar");
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(20, 20));
    toolbar->setMinimumHeight(44);

    m_recordButton = new QPushButton("● Start Recording", this);
    m_recordButton->setObjectName("recordButton");
    m_recordButton->setCheckable(true);
    m_recordButton->setMinimumSize(160, 32);
    m_recordButton->setToolTip("Start or stop recording (Ctrl+R)");
    connect(m_recordButton, &QPushButton::clicked, this, &MainWindow::onStartStopRecording);
    toolbar->addWidget(m_recordButton);

    m_streamButton = new QPushButton("▶ Go Live", this);
    m_streamButton->setObjectName("streamButton");
    m_streamButton->setCheckable(true);
    m_streamButton->setMinimumSize(120, 32);
    m_streamButton->setToolTip("Go live / End stream (Ctrl+L). Configure in Settings → Streaming.");
    connect(m_streamButton, &QPushButton::clicked, this, &MainWindow::onStartStopStreaming);
    toolbar->addWidget(m_streamButton);

    toolbar->addSeparator();

    m_autoSwitchButton = new QPushButton("Auto-Switch: OFF", this);
    m_autoSwitchButton->setObjectName("autoSwitchButton");
    m_autoSwitchButton->setCheckable(true);
    m_autoSwitchButton->setMinimumHeight(32);
    m_autoSwitchButton->setToolTip("Automatically switch scenes by inactivity or cycle. Configure in Settings → Auto-Switcher.");
    connect(m_autoSwitchButton, &QPushButton::toggled, this, &MainWindow::onAutoSwitcherToggled);
    toolbar->addWidget(m_autoSwitchButton);

    toolbar->addSeparator();

    QPushButton* settingsButton = new QPushButton(this);
    settingsButton->setIcon(AppIcons::settings());
    settingsButton->setIconSize(QSize(18, 18));
    settingsButton->setText("Settings");
    settingsButton->setMinimumHeight(32);
    settingsButton->setToolTip("Recording, streaming, audio, theme, and auto-switcher options");
    connect(settingsButton, &QPushButton::clicked, this, &MainWindow::onShowSettings);
    toolbar->addWidget(settingsButton);
}

void MainWindow::setupDocks() {
    using namespace UI::Dock;

    auto addPanel = [this](QDockWidget*& dock, const QString& title, QWidget* widget, const char* objectName) {
        dock = new QDockWidget(title, this);
        dock->setObjectName(objectName);
        dock->setWidget(widget);
        dock->setMinimumHeight(MinHeight);
        dock->setMaximumHeight(MaxHeight);
        dock->setMinimumWidth(MinWidth);
        dock->setMaximumWidth(MaxWidth);
        dock->setAllowedAreas(Qt::BottomDockWidgetArea | Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
        dock->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
        addDockWidget(Qt::BottomDockWidgetArea, dock);
    };

    m_scenePanel = new ScenePanel(this);
    m_scenePanel->setScenes(m_scenes);
    addPanel(m_sceneDock, QStringLiteral("Scenes"), m_scenePanel, "sceneDock");

    m_sourcePanel = new SourcePanel(this);
    m_sourcePanel->setCaptureManager(m_captureManager);
    
    // Connect per-source filters for real-time adjustments
    connect(m_sourcePanel, &UI::SourcePanel::filtersChanged, this, [this](const QString& sourceId, int skin, int b, int c, int s, int e, int g, int pink, int cine, bool mono, int grind, int qualityStrength, int qualityLowLight) {
        auto scene = m_sourcePanel->currentScene();
        if (!scene) return;
        auto source = scene->getSource(sourceId);
        if (!source) return;
        
        QString captureId = source->data("captureId").toString();
        if (captureId.isEmpty()) return;
        
        m_captureManager->setSkinSmoothing(captureId, skin);
        m_captureManager->setColorGrading(captureId, b, c, s);
        m_captureManager->setLighting(captureId, e, g);
        m_captureManager->setSpecialEffects(captureId, pink, cine, mono, grind);
        m_captureManager->setQualityEnhance(captureId, qualityStrength, qualityLowLight);
    });

    connect(m_sourcePanel, &UI::SourcePanel::sourcePropertiesApplied, this, &MainWindow::onSourcePropertiesApplied);
    addPanel(m_sourceDock, QStringLiteral("Sources"), m_sourcePanel, "sourceDock");

    m_audioMixerPanel = new AudioMixerPanel(this);
    addPanel(m_audioDock, QStringLiteral("Audio Mixer"), m_audioMixerPanel, "audioDock");

    m_lowerThirdPanel = new LowerThirdPanel(this);
    addPanel(m_lowerThirdDock, QStringLiteral("Lower Third"), m_lowerThirdPanel, "lowerThirdDock");

    splitDockWidget(m_sceneDock, m_sourceDock, Qt::Horizontal);
    splitDockWidget(m_sourceDock, m_audioDock, Qt::Horizontal);
    splitDockWidget(m_audioDock, m_lowerThirdDock, Qt::Horizontal);

    // Default launch proportions:
    // Scenes (smallest) < Sources < Audio < Lower Third (largest)
    const int sceneW = MinWidth;
    const int sourceW = qMin(MaxWidth, MinWidth + 80);
    const int audioW = qMin(MaxWidth, MinWidth + 180);
    const int lowerThirdW = qMin(MaxWidth, MinWidth + 280);
    resizeDocks({m_sceneDock, m_sourceDock, m_audioDock, m_lowerThirdDock},
                {sceneW, sourceW, audioW, lowerThirdW}, Qt::Horizontal);
}

void MainWindow::onResetDockView() {
    if (!m_sceneDock || !m_sourceDock || !m_audioDock || !m_lowerThirdDock) {
        return;
    }

    // Match first-launch behavior: maximized + exact dock state captured at startup.
    setWindowState(windowState() | Qt::WindowMaximized);
    if (!m_defaultDockState.isEmpty()) {
        restoreState(m_defaultDockState);
    }

    const QList<QDockWidget*> docks = {m_sceneDock, m_sourceDock, m_audioDock, m_lowerThirdDock};
    for (QDockWidget* dock : docks) {
        if (!dock) continue;
        dock->setFloating(false);
        dock->show();
    }

    if (m_statusLabel) {
        m_statusLabel->setText("Dock layout reset to default");
    }
}

void MainWindow::setupStatusBar() {
    QStatusBar* status = statusBar();
    status->setStyleSheet(""); // use global theme
    m_statusLabel = new QLabel("Ready — Add sources, press T or TRANSITION to put preview on program", this);
    status->addWidget(m_statusLabel, 1);
    m_durationLabel = new QLabel("00:00:00", this);
    m_durationLabel->setObjectName("durationLabel");
    m_durationLabel->setToolTip("Recording duration (updates while recording)");
    status->addPermanentWidget(m_durationLabel);
}

static QString sourceTypeToString(Core::SourceType t) {
    switch (t) {
        case Core::SourceType::VideoCapture:  return QStringLiteral("VideoCapture");
        case Core::SourceType::ScreenCapture: return QStringLiteral("ScreenCapture");
        case Core::SourceType::Image:         return QStringLiteral("Image");
        case Core::SourceType::Media:          return QStringLiteral("Media");
        case Core::SourceType::Text:          return QStringLiteral("Text");
        case Core::SourceType::Color:         return QStringLiteral("Color");
    }
    return QStringLiteral("VideoCapture");
}

static Core::SourceType stringToSourceType(const QString& s) {
    if (s == QStringLiteral("ScreenCapture")) return Core::SourceType::ScreenCapture;
    if (s == QStringLiteral("Image"))         return Core::SourceType::Image;
    if (s == QStringLiteral("Media"))         return Core::SourceType::Media;
    if (s == QStringLiteral("Text"))          return Core::SourceType::Text;
    if (s == QStringLiteral("Color"))        return Core::SourceType::Color;
    return Core::SourceType::VideoCapture;
}

void MainWindow::loadScenesFromSettings() {
    QSettings s;
    s.beginGroup("scenes");
    int count = s.beginReadArray("list");
    if (count <= 0) {
        s.endArray();
        s.endGroup();
        createDefaultScenes();
        return;
    }
    QSize out = m_previewCompositor->outputSize();
    m_scenes.clear();
    for (int i = 0; i < count; ++i) {
        s.setArrayIndex(i);
        QString id = s.value("id").toString();
        QString name = s.value("name").toString();
        if (name.isEmpty()) name = QString("Scene %1").arg(i + 1);
        int cw = s.value("canvasWidth", out.width()).toInt();
        int ch = s.value("canvasHeight", out.height()).toInt();
        if (cw <= 0 || ch <= 0) { cw = out.width(); ch = out.height(); }
        auto scene = std::make_shared<Core::Scene>(name);
        scene->setId(id);
        scene->setCanvasSize(QSize(cw, ch));
        scene->setCaptureManager(m_captureManager.get());
        int srcCount = s.beginReadArray("sources");
        for (int j = 0; j < srcCount; ++j) {
            s.setArrayIndex(j);
            QString sid = s.value("id").toString();
            Core::SourceType stype = stringToSourceType(s.value("type").toString());
            QString sname = s.value("name").toString();
            if (sname.isEmpty()) sname = QString("Source %1").arg(j + 1);
            QMap<QString, QVariant> data;
            int dataCount = s.beginReadArray("data");
            for (int k = 0; k < dataCount; ++k) {
                s.setArrayIndex(k);
                QString key = s.value("key").toString();
                if (!key.isEmpty() && key != QStringLiteral("captureId"))
                    data[key] = s.value("value");
            }
            s.endArray();
            auto src = Core::SourceFactory::create(stype, sname, data);
            if (!sid.isEmpty()) src->setId(sid);
            src->setBounds(s.value("bounds", QRect(0, 0, cw, ch)).toRect());
            src->setOpacity(static_cast<float>(s.value("opacity", 1.0).toDouble()));
            src->setVisible(s.value("visible", true).toBool());
            src->setLocked(s.value("locked", false).toBool());
            scene->addSource(src);
        }
        s.endArray();
        m_scenes.append(scene);
    }
    s.endArray();
    s.endGroup();
    m_scenePanel->setScenes(m_scenes);
    m_autoSwitcher->setAvailableScenes(m_scenes);
    startCapturesForScenes();
}

void MainWindow::saveScenesToSettings() {
    QSettings s;
    s.remove("scenes");
    s.beginGroup("scenes");
    s.beginWriteArray("list", m_scenes.size());
    for (int i = 0; i < m_scenes.size(); ++i) {
        const auto& scene = m_scenes.at(i);
        s.setArrayIndex(i);
        s.setValue("id", scene->id());
        s.setValue("name", scene->name());
        s.setValue("canvasWidth", scene->canvasSize().width());
        s.setValue("canvasHeight", scene->canvasSize().height());
        s.beginWriteArray("sources", scene->sources().size());
        for (int j = 0; j < scene->sources().size(); ++j) {
            const auto& src = scene->sources().at(j);
            s.setArrayIndex(j);
            s.setValue("id", src->id());
            s.setValue("type", sourceTypeToString(src->type()));
            s.setValue("name", src->name());
            s.setValue("bounds", src->bounds());
            s.setValue("opacity", static_cast<double>(src->opacity()));
            s.setValue("visible", src->isVisible());
            s.setValue("locked", src->isLocked());
            QMap<QString, QVariant> data = src->allData();
            int dataCount = 0;
            for (auto it = data.constBegin(); it != data.constEnd(); ++it)
                if (it.key() != QStringLiteral("captureId")) dataCount++;
            s.beginWriteArray("data", dataCount);
            int k = 0;
            for (auto it = data.constBegin(); it != data.constEnd(); ++it) {
                if (it.key() == QStringLiteral("captureId")) continue; // session-only; do not persist
                s.setArrayIndex(k++);
                s.setValue("key", it.key());
                s.setValue("value", it.value());
            }
            s.endArray();
        }
        s.endArray();
    }
    s.endArray();
    s.endGroup();
}

void MainWindow::startCapturesForScenes() {
    // Step 6: init() runs when addSource; fallback for VideoCapture without deviceId
    startDefaultCameras();
}

void MainWindow::createDefaultScenes() {
    QSize out = m_previewCompositor->outputSize();
    int w = out.width();
    int h = out.height();
    int fps = m_settingsDialog ? m_settingsDialog->getRecorderSettings().fps : 30;
    if (fps <= 0) fps = 30;

    // Primary display for screen capture
    auto displays = Core::ScreenCapture::getAvailableDisplays();
    int displayId = 0;
    QRect displayGeometry(0, 0, w, h);
    if (!displays.isEmpty()) {
        displayId = displays.first().displayId;
        displayGeometry = displays.first().geometry;
    }

    // Default camera for video capture
    QString deviceId, deviceName;
    auto devices = Core::VideoCapture::getAvailableDevices();
    if (!devices.isEmpty()) {
        const Core::VideoCapture::DeviceInfo* dev = nullptr;
        for (const auto& d : devices) {
            QString lo = d.name.toLower();
            if (lo.contains("facetime") || lo.contains("built-in") || lo.contains("integrated")) {
                dev = &d;
                break;
            }
        }
        if (!dev) dev = &devices.first();
        deviceId = dev->id;
        deviceName = dev->name;
    }

    // Scene 1: Full Screen
    auto scene1 = std::make_shared<Core::Scene>("Full Screen");
    scene1->setCanvasSize(out);
    scene1->setCaptureManager(m_captureManager.get());
    QMap<QString, QVariant> screenData;
    screenData["displayId"] = displayId;
    screenData["geometry"] = displayGeometry;
    screenData["fps"] = 30;
    auto screenSource = Core::SourceFactory::create(Core::SourceType::ScreenCapture, "Primary Display", screenData);
    screenSource->setBounds(QRect(0, 0, w, h));
    scene1->addSource(screenSource);
    m_scenes.append(scene1);

    // Scene 2: Webcam
    auto scene2 = std::make_shared<Core::Scene>("Webcam");
    scene2->setCanvasSize(out);
    scene2->setCaptureManager(m_captureManager.get());
    QMap<QString, QVariant> camData;
    camData["deviceId"] = deviceId;
    camData["deviceName"] = deviceName;
    camData["resolution"] = out;
    camData["fps"] = fps;
    auto camSource = Core::SourceFactory::create(Core::SourceType::VideoCapture, "Camera", camData);
    camSource->setBounds(QRect(0, 0, w, h));
    scene2->addSource(camSource);
    m_scenes.append(scene2);

    // Scene 3: Picture-in-Picture
    auto scene3 = std::make_shared<Core::Scene>("Picture-in-Picture");
    scene3->setCanvasSize(out);
    scene3->setCaptureManager(m_captureManager.get());
    auto screenSource2 = Core::SourceFactory::create(Core::SourceType::ScreenCapture, "Screen", screenData);
    screenSource2->setBounds(QRect(0, 0, w, h));
    scene3->addSource(screenSource2);
    auto camSource2 = Core::SourceFactory::create(Core::SourceType::VideoCapture, "Webcam", camData);
    int pipW = w * 20 / 100;
    int pipH = pipW * 9 / 16;
    if (pipH > h * 30 / 100) { pipH = h * 30 / 100; pipW = pipH * 16 / 9; }
    camSource2->setBounds(QRect(w - pipW - 24, h - pipH - 24, pipW, pipH));
    scene3->addSource(camSource2);
    m_scenes.append(scene3);

    m_scenePanel->setScenes(m_scenes);
    m_autoSwitcher->setAvailableScenes(m_scenes);
}

void MainWindow::applyOutputSizeFromSettings() {
    if (!m_settingsDialog) return;
    QSize out = m_settingsDialog->getOutputSize();
    if (out.isEmpty()) out = QSize(1920, 1080);
    // Default to landscape 16:9 so camera fills the view horizontally (override saved square)
    if (out.width() == out.height())
        out = QSize(1920, 1080);
    m_previewCompositor->setOutputSize(out);
    m_programCompositor->setOutputSize(out);
    if (m_renderPipeline) m_renderPipeline->setOutputSize(out);
    qDebug() << "MainWindow: Output size set to" << out << "(from settings)";
}

void MainWindow::startDefaultCameras() {
    auto devices = Core::VideoCapture::getAvailableDevices();
    if (devices.isEmpty()) {
        qDebug() << "MainWindow: No camera devices found for default sources";
        return;
    }

    QSize out = m_previewCompositor->outputSize();
    int width = out.width() > 0 ? out.width() : 1920;
    int height = out.height() > 0 ? out.height() : 1080;
    int fps = m_settingsDialog ? m_settingsDialog->getRecorderSettings().fps : 30;
    if (fps <= 0) fps = 30;

    // Prefer built-in camera for default (full horizontal / landscape experience)
    const Core::VideoCapture::DeviceInfo* dev = nullptr;
    for (const auto& d : devices) {
        QString name = d.name.toLower();
        QString desc = d.description.toLower();
        if (name.contains("facetime") || name.contains("built-in") || name.contains("built in") ||
            desc.contains("front") || name.contains("integrated")) {
            dev = &d;
            break;
        }
    }
    if (!dev) {
        dev = &devices.first();
    }

    QString deviceId = dev->id;
    QString deviceName = dev->name;

    QString captureId = m_captureManager->startVideoCapture(deviceId, width, height, fps);
    if (captureId.isEmpty()) {
        qWarning() << "MainWindow: Failed to start default camera";
        return;
    }
    
    qDebug() << "MainWindow: Started default camera" << deviceName << "->" << captureId;
    
    for (const auto& scene : m_scenes) {
        for (const auto& source : scene->sources()) {
            if (source->type() == Core::SourceType::VideoCapture) {
                if (source->data("captureId").toString().isEmpty()) {
                    source->setData("captureId", captureId);
                    source->setData("deviceId", deviceId);
                    source->setData("deviceName", deviceName);
                    qDebug() << "MainWindow: Assigned camera to source" << source->name();
                }
            }
        }
    }

    // Apply auto-switcher settings once (not once per scene).
    if (m_autoSwitcher) {
        m_autoSwitcher->setInactivityTimeout(m_settingsDialog->getInactivityTimeout());
        m_autoSwitcher->setCycleInterval(m_settingsDialog->getCycleInterval());
        m_autoSwitcher->setCycleEnabled(m_settingsDialog->isAutoCycleEnabled());

        // If master switch is ON, restart to reflect changes.
        if (m_autoSwitchButton->isChecked()) {
            m_autoSwitcher->setEnabled(false);
            m_autoSwitcher->setEnabled(true);
        }
    }
}

void MainWindow::connectSignals() {
    // Theme change from Settings → General (apply immediately when user clicks OK)
    connect(m_settingsDialog, &UI::SettingsDialog::themeChanged, this, [](const QString& themeId) {
        if (!themeId.isEmpty()) {
            UI::StyleManager::setCurrentThemeId(themeId);
            qApp->setStyleSheet(UI::getApplicationStyleSheet(themeId));
        }
    });

    // Scene panel - clicking a scene sets it to preview
    connect(m_scenePanel, &ScenePanel::sceneSelected,
            this, &MainWindow::onSceneSelected);
    
    // Scene panel - reorder
    connect(m_scenePanel, &ScenePanel::scenesReordered, this, [this](const QStringList& sceneIds) {
        QList<std::shared_ptr<Core::Scene>> newOrder;
        for (const QString& id : sceneIds) {
            for (const auto& scene : m_scenes) {
                if (scene->id() == id) {
                    newOrder.append(scene);
                    break;
                }
            }
        }
        m_scenes = newOrder;
        m_autoSwitcher->setAvailableScenes(m_scenes);
        saveScenesToSettings();
        m_statusLabel->setText("Scene order updated and saved");
    });
    
    // Scene panel - rename
    connect(m_scenePanel, &ScenePanel::sceneRenamed, 
            this, [this](const QString& sceneId, const QString& newName) {
        for (auto& scene : m_scenes) {
            if (scene->id() == sceneId) {
                scene->setName(newName);
                m_scenePanel->refresh();
                m_studioModeWidget->setPreviewScene(m_previewScene);
                m_studioModeWidget->setProgramScene(m_programScene);
                break;
            }
        }
    });
    
    // Scene panel - duplicate
    connect(m_scenePanel, &ScenePanel::sceneDuplicated,
            this, [this](const QString& sceneId) {
        for (const auto& scene : m_scenes) {
            if (scene->id() == sceneId) {
                auto newScene = std::make_shared<Core::Scene>(scene->name() + " Copy");
                newScene->setCanvasSize(scene->canvasSize());
                newScene->setCaptureManager(m_captureManager.get());
                for (const auto& source : scene->sources()) {
                    QMap<QString, QVariant> data;
                    for (auto it = source->allData().constBegin(); it != source->allData().constEnd(); ++it) {
                        if (it.key() != QStringLiteral("captureId")) data[it.key()] = it.value();
                    }
                    auto newSource = Core::SourceFactory::create(source->type(), source->name(), data);
                    newSource->setBounds(source->bounds());
                    newSource->setOpacity(source->opacity());
                    newSource->setVisible(source->isVisible());
                    newSource->setLocked(source->isLocked());
                    newScene->addSource(newSource);
                }
                
                m_scenes.append(newScene);
                m_scenePanel->setScenes(m_scenes);
                m_autoSwitcher->setAvailableScenes(m_scenes);
                startCapturesForScenes();
                m_statusLabel->setText("Scene duplicated: " + newScene->name());
                break;
            }
        }
    });
    
    // Scene panel - add
    connect(m_scenePanel, &ScenePanel::sceneAdded,
            this, [this](const QString& name) {
        auto newScene = std::make_shared<Core::Scene>(name);
        m_scenes.append(newScene);
        m_scenePanel->setScenes(m_scenes);
        m_autoSwitcher->setAvailableScenes(m_scenes);
        m_statusLabel->setText("Scene added: " + name);
    });
    
    // Scene panel - remove
    connect(m_scenePanel, &ScenePanel::sceneRemoved,
            this, [this](const QString& sceneId) {
        for (int i = 0; i < m_scenes.size(); ++i) {
            if (m_scenes[i]->id() == sceneId) {
                QString name = m_scenes[i]->name();
                for (const auto& source : m_scenes[i]->sources()) {
                    const QString captureId = source->data("captureId").toString();
                    if (!captureId.isEmpty()) {
                        m_captureManager->stopCapture(captureId);
                    }
                }
                m_scenes.removeAt(i);
                m_scenePanel->setScenes(m_scenes);
                m_autoSwitcher->setAvailableScenes(m_scenes);
                m_statusLabel->setText("Scene removed: " + name);
                
                // If removed scene was active, switch to first scene
                if (m_programScene && m_programScene->id() == sceneId) {
                    if (!m_scenes.isEmpty()) {
                        m_programScene = m_scenes.first();
                        m_programCompositor->setScene(m_programScene);
                        m_studioModeWidget->setProgramScene(m_programScene);
                    }
                }
                if (m_previewScene && m_previewScene->id() == sceneId) {
                    if (!m_scenes.isEmpty()) {
                        m_previewScene = m_scenes.first();
                        m_previewCompositor->setScene(m_previewScene);
                        m_studioModeWidget->setPreviewScene(m_previewScene);
                    }
                }
                break;
            }
        }
    });
    
    // Capture manager: refresh preview when new frame arrives (real-time)
    connect(m_captureManager.get(), &Core::CaptureManager::frameUpdated,
            this, &MainWindow::updatePreviews);
    
    // Source panel
    m_sourcePanel->setCaptureManager(m_captureManager);
    connect(m_sourcePanel, &SourcePanel::sourceSelected,
            this, [this](const QString& sourceId) {
        onSourceSelected(sourceId);
        if (m_studioModeWidget) {
            m_studioModeWidget->setPreviewSelectedSourceId(sourceId);
        }
    });
    connect(m_sourcePanel, &SourcePanel::sourcePropertiesApplied,
            this, &MainWindow::onSourcePropertiesApplied);
    
    // Lower Third Panel
    qDebug() << "MainWindow::connectSignals: Setting up lower third connections...";
    qDebug() << "  Lower third panel exists:" << (m_lowerThirdPanel != nullptr);
    
    if (m_lowerThirdPanel) {
        bool connected = connect(m_lowerThirdPanel, &LowerThirdPanel::lowerThirdPlayed,
                this, [this](const QString& itemId) {
            qDebug() << "╔═══════════════════════════════════════════════════════";
            qDebug() << "║ MainWindow: lowerThirdPlayed signal RECEIVED!";
            qDebug() << "║ Item ID:" << itemId;
            qDebug() << "╚═══════════════════════════════════════════════════════";
            
            // Find the lower third item
            auto items = m_lowerThirdPanel->getAllItems();
            qDebug() << "  Total items:" << items.size();
            
            for (auto* item : items) {
                qDebug() << "    Checking item:" << item->name << "ID:" << item->id;
                if (item->id == itemId) {
                    qDebug() << "    ✓✓✓ MATCH FOUND!";
                    
                    // Always show in preview
                    qDebug() << "    Calling showLowerThird on preview manager...";
                    m_previewLowerThirdMgr->showLowerThird(item);
                    qDebug() << "    Preview manager activated:" << m_previewLowerThirdMgr->isActive();
                    
                    // Show in program only if enabled
                    if (item->enabledForProgram) {
                        m_programLowerThirdMgr->showLowerThird(item);
                        qDebug() << "MainWindow: Showing lower third on BOTH preview and program:" << item->name;
                    } else {
                        qDebug() << "MainWindow: Showing lower third on PREVIEW only:" << item->name;
                    }
                    return;
                }
            }
            qDebug() << "    ERROR: No matching item found!";
        });
        
        qDebug() << "MainWindow: Lower third 'lowerThirdPlayed' connected:" << connected;
        
        // Connect program state toggle
        connect(m_lowerThirdPanel, &LowerThirdPanel::lowerThirdProgramStateChanged,
                this, [this](const QString& itemId, bool enabled) {
            qDebug() << "MainWindow: Lower third program state changed:" << itemId << enabled;
            // If a lower third is currently active and was toggled off, hide it from program
            if (!enabled && m_programLowerThirdMgr->isActive()) {
                auto* currentItem = m_programLowerThirdMgr->getCurrentItem();
                if (currentItem && currentItem->id == itemId) {
                    m_programLowerThirdMgr->hideLowerThird();
                }
            }
        });
        
        qDebug() << "MainWindow: All lower third signals connected!";
    } else {
        qDebug() << "MainWindow: ERROR - Lower third panel is NULL!";
    }

    connect(m_audioMixerPanel, &AudioMixerPanel::audioConfigurationRequested, this, [this]() {
        m_settingsDialog->showAudioTab();
        m_settingsDialog->show();
        m_settingsDialog->raise();
        m_settingsDialog->activateWindow();
    });
    connect(m_audioMixerPanel, &AudioMixerPanel::monitoringToggled, this, [this](bool enabled) {
        m_statusLabel->setText(enabled ? "Audio monitoring enabled — level meters active" : "Audio monitoring disabled");
        QTimer::singleShot(2500, this, [this]() {
            if (!m_isRecording && !m_isStreaming && m_statusLabel->text().contains("monitoring"))
                m_statusLabel->setText("Ready — Add sources, press T or TRANSITION to put preview on program");
        });
    });

    // Connect AudioMixerPanel to AudioCapture for Mic control
    connect(m_audioMixerPanel, &AudioMixerPanel::channelVolumeChanged, this, [this](const QString& name, int volume) {
        if (name == "Microphone" && m_micCapture) {
            m_micCapture->setVolume(volume);
        } else if (name == "Desktop Audio" && m_desktopCapture) {
            m_desktopCapture->setVolume(volume);
        }
    });

    connect(m_audioMixerPanel, &AudioMixerPanel::channelMuteToggled, this, [this](const QString& name, bool muted) {
        if (name == "Microphone" && m_micCapture) {
            m_micCapture->setMuted(muted);
        } else if (name == "Desktop Audio" && m_desktopCapture) {
            m_desktopCapture->setMuted(muted);
        }
    });

    connect(m_audioMixerPanel, &AudioMixerPanel::channelFilterRequested, this, [this](const QString& name) {
        if (name == "Microphone" && m_micCapture) {
            UI::AudioPropertiesDialog dialog(name, m_micCapture.get(), this);
            dialog.exec();
        } else if (name == "Desktop Audio" && m_desktopCapture) {
            UI::AudioPropertiesDialog dialog(name, m_desktopCapture.get(), this);
            dialog.exec();
        }
    });

    connect(m_micCapture.get(), &Core::AudioCapture::levelReady, this, [this](float level) {
        m_audioMixerPanel->setChannelLevel("Microphone", level);
    });

    connect(m_desktopCapture.get(), &Core::AudioCapture::levelReady, this, [this](float level) {
        m_audioMixerPanel->setChannelLevel("Desktop Audio", level);
    });

    // Route system audio from CaptureManager to Desktop Audio filter chain
    connect(m_captureManager.get(), &Core::CaptureManager::audioUpdated, this, [this](const QString& id, const QByteArray& data, int sampleCount) {
        if (m_desktopCapture) {
            QMetaObject::invokeMethod(m_desktopCapture.get(), "pushAudioData", Qt::QueuedConnection,
                Q_ARG(QByteArray, data), Q_ARG(int, sampleCount));
        }
    });

    // Studio mode - transition button
    connect(m_studioModeWidget, &StudioModeWidget::previewRefreshRequested,
            this, &MainWindow::updatePreviews);
    connect(m_studioModeWidget, &StudioModeWidget::sourceSelected,
            this, &MainWindow::onSourceSelected);
    connect(m_studioModeWidget, &StudioModeWidget::transitionRequested,
            this, &MainWindow::onTransitionRequested);
    
    // Step 5: Audio — mic to mixer (for UI/streaming) and direct mic to recorder (bypass mixer for recording)
    connect(m_micCapture.get(), &Core::AudioCapture::audioReady, this, [this](const QByteArray& data, int count) {
        const int ch = (m_micCapture && m_micCapture->channels() > 0) ? m_micCapture->channels() : 2;
        if (m_audioMixer) {
            m_audioMixer->pushAudio("mic", data, count, m_micCapture->sampleRate(), ch);
        }
        if (m_isRecording && m_recorder && count > 0) {
            m_recorder->addRawAudio(data, count, m_micCapture->sampleRate(), ch, -1);
        }
    });
    connect(m_desktopCapture.get(), &Core::AudioCapture::audioReady, this, [this](const QByteArray& data, int count) {
        if (m_audioMixer) {
            const int ch = (m_desktopCapture && m_desktopCapture->channels() > 0) ? m_desktopCapture->channels() : 2;
            m_audioMixer->pushAudio("desktop", data, count, m_desktopCapture->sampleRate(), ch);
        }
    });
    connect(m_audioMixer.get(), &Core::AudioMixer::mixedAudioReady, this, [this](const QByteArray& data, int samples, qint64 ptsMs) {
        if (!m_isStreaming) return;
        if (m_streamer) m_streamer->addAudioData(data, samples, ptsMs);
    });

    // Step 5: Route per-source audio (ScreenCaptureKit app/window audio) to mixer
    connect(m_captureManager.get(), &Core::CaptureManager::audioUpdated, this, [this](const QString& captureId, const QByteArray& data, int samples) {
        if (m_audioMixer && !data.isEmpty()) {
            // SCK audio from ScreenCapture_mac.mm is currently fixed at 48kHz stereo in config
            m_audioMixer->pushAudio(captureId, data, samples, 48000, 2);
        }
    });

    connect(m_captureManager.get(), &Core::CaptureManager::captureStopped, this, [this](const QString& captureId) {
        if (m_audioMixer) {
            m_audioMixer->removeSource(captureId);
        }
    });

    // Recorder signals
    connect(m_recorder.get(), &Core::Recorder::durationChanged,
            this, &MainWindow::updateDuration);
    connect(m_recorder.get(), &Core::Recorder::started, this, [this]() {
        if (m_isRecording && m_lastRecordingPath.size() > 0) {
            m_statusLabel->setText("REC ● Recording to: " + QFileInfo(m_lastRecordingPath).fileName());
        }
    });
    connect(m_recorder.get(), &Core::Recorder::error,
            this, &MainWindow::onRecorderError);

    connect(m_streamer.get(), &Core::Streamer::error,
            this, &MainWindow::onStreamerError);
    connect(m_streamer.get(), &Core::Streamer::stopped, this, [this]() {
        m_isStreaming = false;
        if (m_streamButton) {
            m_streamButton->setText("▶ Go Live");
            m_streamButton->setChecked(false);
        }
        m_statusLabel->setText("Stream ended");
    });
    
    // Auto-switcher - transitions to program automatically
    connect(m_autoSwitcher.get(), &Core::AutoSwitcher::switchToScene,
            this, [this](const QString& sceneId, const QString& reason) {
        for (const auto& scene : m_scenes) {
            if (scene->id() == sceneId) {
                // Set to preview regardless of current state
                m_previewScene = scene;
                m_previewCompositor->setScene(m_previewScene);
                m_studioModeWidget->setPreviewScene(m_previewScene);
                m_sourcePanel->setScene(m_previewScene);
                if (m_renderPipeline) m_renderPipeline->setPreviewScene(m_previewScene);
                
                // If it's already the program scene, just ensure the switcher state is synced
                // but usually the cycle will find a DIFFERENT scene next time.
                // We force transition anyway if it's different, or just refresh.
                onTransitionRequested();
                
                m_statusLabel->setText("Auto-switched: " + reason);
                break;
            }
        }
    });

    // Recording/streaming now receives frames from RenderPipeline (programFrameReady)
}

void MainWindow::onStartStopRecording() {
    if (!m_isRecording) {
        // Start recording
        auto settings = m_settingsDialog->getRecorderSettings();
        // Recorder audio input comes from AudioMixer, which is fixed 48kHz stereo.
        // Force recorder settings to match mixer output to avoid silent/invalid audio tracks.
        settings.audioSampleRate = Core::AudioMixer::kOutputRate;
        settings.audioChannels = Core::AudioMixer::kOutputChannels;
        QSize out = m_previewCompositor->outputSize();
        if (out.isEmpty() || out.width() <= 0 || out.height() <= 0) {
            out = QSize(1920, 1080);
        }
        if (settings.width <= 0 || settings.height <= 0) {
            settings.width = out.width();
            settings.height = out.height();
        }
        // Don't upscale: cap recording resolution to compositor output (upscaling degrades quality)
        if (settings.width > out.width() || settings.height > out.height()) {
            settings.width = out.width();
            settings.height = out.height();
        }
        // Generate output filename if not set
        if (settings.outputPath.isEmpty()) {
            QString videosPath = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
            QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss");
            bool useMov = (settings.codec == Core::Recorder::Codec::PRORES_422);
            settings.outputPath = QString("%1/recording_%2.%3").arg(videosPath, timestamp, useMov ? "mov" : "mp4");
        }
        
        // Start mic first to get actual device rate (may differ from settings, e.g. 44100)
        QString micId = settings.audioInputDeviceId.isEmpty() ? QStringLiteral("default") : settings.audioInputDeviceId;
        QMetaObject::invokeMethod(m_micCapture.get(), "stop", Qt::BlockingQueuedConnection);
        bool started = false;
        QMetaObject::invokeMethod(m_micCapture.get(), "start", Qt::BlockingQueuedConnection,
            Q_RETURN_ARG(bool, started),
            Q_ARG(QString, micId), Q_ARG(int, settings.audioSampleRate), Q_ARG(int, settings.audioChannels));
        if (!started) {
            m_recordButton->setChecked(false);
            m_statusLabel->setText("Failed to start microphone (check Settings → Audio)");
            return;
        }
        settings.actualAudioInputRate = m_micCapture->sampleRate();
        if (m_audioMixer && !m_audioMixer->isRunning()) m_audioMixer->start();

        int targetFps = settings.fps;
        if (m_isStreaming) {
            auto streamSettings = m_settingsDialog->getStreamerSettings();
            targetFps = qMax(targetFps, streamSettings.fps);
        }
        if (m_frameTiming) {
            m_frameTiming->setTargetFps(targetFps);
            m_frameTiming->reset();
        }
        m_isRecording = true;
        m_lastRecordingPath = settings.outputPath;
        m_recordButton->setText("Stop Recording");
        m_recordButton->setChecked(true);
        m_statusLabel->setText("Starting recording...");
        m_recorder->startAsync(settings);
    } else {
        m_recorder->stop();
        m_isRecording = false;
        if (m_audioMixer && !m_isStreaming) m_audioMixer->stop();
        m_recordButton->setText("Start Recording");
        m_recordButton->setChecked(false);
        m_statusLabel->setText("Recording stopped");
        m_durationLabel->setText("00:00:00");
    }
}

void MainWindow::onStartStopStreaming() {
    if (!m_isStreaming) {
        auto settings = m_settingsDialog->getStreamerSettings();
        if (settings.streamUrl.isEmpty() || !settings.streamUrl.startsWith("rtmp://")) {
            m_streamButton->setChecked(false);
            m_statusLabel->setText("Enter stream key (or custom URL) in Settings → Streaming");
            m_settingsDialog->showStreamingTab();
            m_settingsDialog->show();
            return;
        }
        if (m_streamer->start(settings)) {
            if (m_audioMixer && !m_audioMixer->isRunning()) m_audioMixer->start();  // Step 5: avoid reset if already recording
            int targetFps = settings.fps;
            if (m_isRecording) {
                auto recSettings = m_settingsDialog->getRecorderSettings();
                targetFps = qMax(targetFps, recSettings.fps);
            }
            if (m_frameTiming) {
                m_frameTiming->setTargetFps(targetFps);
                m_frameTiming->reset();
            }
            m_isStreaming = true;
            m_streamButton->setText("● End Stream");
            m_streamButton->setChecked(true);
            m_statusLabel->setText("LIVE ● Streaming to " + settings.streamUrl.section('/', 2, 2) + "...");
        } else {
            m_streamButton->setChecked(false);
            m_statusLabel->setText("Failed to start stream (check URL and key)");
        }
    } else {
        m_streamer->stop();
        m_isStreaming = false;
        if (m_audioMixer && !m_isRecording) m_audioMixer->stop();
        m_streamButton->setText("▶ Go Live");
        m_streamButton->setChecked(false);
        m_statusLabel->setText("Stream ended");
    }
}

void MainWindow::onSceneSelected(const QString& sceneId) {
    for (const auto& scene : m_scenes) {
        if (scene->id() == sceneId) {
            // Set to preview (not program yet - user must transition)
            m_previewScene = scene;
            m_previewCompositor->setScene(m_previewScene);
            m_studioModeWidget->setPreviewScene(m_previewScene);
            m_sourcePanel->setScene(m_previewScene);
            if (m_renderPipeline) m_renderPipeline->setPreviewScene(m_previewScene);
            m_statusLabel->setText("Preview: " + scene->name() + " (Click TRANSITION to put on program)");
            break;
        }
    }
}

void MainWindow::onSourceSelected(const QString& sourceId) {
    m_statusLabel->setText("Source selected: " + sourceId);
    if (m_sourcePanel && m_studioModeWidget) {
        m_sourcePanel->setSelectedSourceId(sourceId);
    }
}

void MainWindow::onSourcePropertiesApplied(const QString& sourceId) {
    auto scene = m_sourcePanel ? m_sourcePanel->currentScene() : nullptr;
    if (!scene) return;
    auto source = scene->getSource(sourceId);
    if (!source) return;
    if (source->type() == Core::SourceType::VideoCapture) {
        QString deviceId = source->data("deviceId").toString();
        if (deviceId.isEmpty()) return;
        QSize out = m_previewCompositor->outputSize();
        int w = source->data("width").toInt();
        if (w <= 0) w = out.width() > 0 ? out.width() : 1920;
        int h = source->data("height").toInt();
        if (h <= 0) h = out.height() > 0 ? out.height() : 1080;
        int fps = source->data("fps").toInt();
        if (fps <= 0) fps = (m_settingsDialog ? m_settingsDialog->getRecorderSettings().fps : 30);
        if (fps <= 0) fps = 30;
        QString oldId = source->data("captureId").toString();
        if (!oldId.isEmpty())
            m_captureManager->stopCapture(oldId);
        source->setData("captureId", QVariant());
        QString newId = m_captureManager->startVideoCapture(deviceId, w, h, fps);
        if (!newId.isEmpty()) {
            source->setData("captureId", newId);
            
            // Apply source-specific filters immediately
            m_captureManager->setSkinSmoothing(newId, source->data("skinSmoothing").toInt());
            m_captureManager->setColorGrading(newId, 
                source->data("brightness").toInt(),
                source->data("contrast").toInt(),
                source->data("saturation").toInt());
            m_captureManager->setLighting(newId,
                source->data("exposure").toInt(),
                source->data("gamma").toInt() == 0 ? 100 : source->data("gamma").toInt());
            m_captureManager->setQualityEnhance(newId, source->data("qualityStrength").toInt(), source->data("qualityLowLight").toInt());

            m_statusLabel->setText("Camera updated: " + source->data("deviceName").toString());
        }
    } else if (source->type() == Core::SourceType::ScreenCapture) {
        // Apply filters for screen capture too if captureId exists
        QString captureId = source->data("captureId").toString();
        if (!captureId.isEmpty()) {
            m_captureManager->setSkinSmoothing(captureId, source->data("skinSmoothing").toInt());
            m_captureManager->setColorGrading(captureId, 
                source->data("brightness").toInt(),
                source->data("contrast").toInt(),
                source->data("saturation").toInt());
            m_captureManager->setLighting(captureId,
                source->data("exposure").toInt(),
                source->data("gamma").toInt() == 0 ? 100 : source->data("gamma").toInt());
            m_captureManager->setQualityEnhance(captureId, source->data("qualityStrength").toInt(), source->data("qualityLowLight").toInt());
        }
    } else if (source->type() == Core::SourceType::Media) {
        QString mediaPath = source->data("mediaPath").toString();
        bool loop = source->data("loop").toBool();
        if (mediaPath.isEmpty()) return;
        QString oldId = source->data("captureId").toString();
        if (!oldId.isEmpty())
            m_captureManager->stopCapture(oldId);
        source->setData("captureId", QVariant());
        QString newId = m_captureManager->startMediaPlayback(mediaPath, loop);
        if (!newId.isEmpty()) {
            source->setData("captureId", newId);
            m_statusLabel->setText("Media updated: " + QFileInfo(mediaPath).fileName());
        }
    }
}

void MainWindow::onShowSettings() {
    if (m_settingsDialog->exec() == QDialog::Accepted) {
        applyOutputSizeFromSettings();
        m_studioModeWidget->setShowFPS(m_settingsDialog->getShowFPS());
        QSize out = m_previewCompositor->outputSize();
        int w = out.width(), h = out.height();
        int fps = m_settingsDialog->getRecorderSettings().fps;
        if (fps <= 0) fps = 30;
        for (const auto& scene : m_scenes) {
            scene->setCanvasSize(out);
            for (const auto& source : scene->sources()) {
                QRect b = source->bounds();
                if (b == QRect(0, 0, 1920, 1080) || (b.width() >= 1900 && b.height() >= 1060)) {
                    source->setBounds(QRect(0, 0, w, h));
                } else if (b.x() + b.width() > 1500 && b.y() + b.height() > 700) {
                    int pipW = w * 20 / 100;
                    int pipH = pipW * 9 / 16;
                    if (pipH > h * 30 / 100) { pipH = h * 30 / 100; pipW = pipH * 16 / 9; }
                    source->setBounds(QRect(w - pipW - 24, h - pipH - 24, pipW, pipH));
                }
                // Restart video/screen captures at new resolution
                if (source->type() == Core::SourceType::VideoCapture) {
                    QString oldId = source->data("captureId").toString();
                    QString deviceId = source->data("deviceId").toString();
                    if (!oldId.isEmpty() && !deviceId.isEmpty()) {
                        m_captureManager->stopCapture(oldId);
                        source->setData("captureId", QVariant());
                        int sfps = source->data("fps").toInt();
                        if (sfps <= 0) sfps = fps;
                        QString newId = m_captureManager->startVideoCapture(deviceId, w, h, sfps);
                        if (!newId.isEmpty()) {
                            source->setData("captureId", newId);
                            source->setData("deviceName", source->data("deviceName"));
                        }
                    }
                } else if (source->type() == Core::SourceType::ScreenCapture) {
                    QString oldId = source->data("captureId").toString();
                    int displayId = source->data("displayId").toInt();
                    if (!oldId.isEmpty()) {
                        m_captureManager->stopCapture(oldId);
                        source->setData("captureId", QVariant());
                        QRect region = source->data("geometry").toRect();
                        auto src = source;
                        m_captureManager->startScreenCaptureAsync(displayId, region, fps, [src](const QString& newId) {
                            if (!newId.isEmpty()) src->setData("captureId", newId);
                        });
                    }
                }
            }
        }
        m_statusLabel->setText("Settings updated");
    }
}

void MainWindow::onRecorderError(const QString& message) {
    if (m_isRecording) {
        m_recorder->stop();
        m_isRecording = false;
        m_recordButton->setText("Start Recording");
        m_recordButton->setChecked(false);
        m_durationLabel->setText("00:00:00");
    }
    m_statusLabel->setText("Recording error");
    QMessageBox::warning(this, "Recording Error", message);
}

void MainWindow::onStreamerError(const QString& message) {
    m_isStreaming = false;
    if (m_streamButton) {
        m_streamButton->setText("▶ Go Live");
        m_streamButton->setChecked(false);
    }
    m_statusLabel->setText("Stream error");
    QMessageBox::warning(this, "Stream Error", message);
}

void MainWindow::onAutoSwitcherToggled(bool enabled) {
    m_autoSwitcher->setEnabled(enabled);
    if (enabled) {
        m_autoSwitcher->setCycleEnabled(m_settingsDialog->isAutoCycleEnabled());
    }
    m_autoSwitchButton->setText(enabled ? "Auto-Switch: ON" : "Auto-Switch: OFF");
    m_statusLabel->setText(enabled ? "Auto-switching enabled" : "Auto-switching disabled");
}

void MainWindow::onTransitionRequested() {
    if (!m_previewScene) {
        m_statusLabel->setText("No preview scene to transition");
        return;
    }
    if (m_previewScene == m_programScene) {
        m_statusLabel->setText("Preview is already live");
        return;
    }

    TransitionStyle style = m_studioModeWidget->transitionStyle();
    if (style == TransitionStyle::Cut) {
        // Instant cut
        m_programScene = m_previewScene;
        m_programCompositor->setScene(m_programScene);
        m_studioModeWidget->setProgramScene(m_programScene);
        m_scenePanel->setActiveScene(m_programScene->id());
        m_autoSwitcher->setCurrentScene(m_programScene->id());
        if (m_renderPipeline) m_renderPipeline->setProgramScene(m_programScene);
        m_statusLabel->setText(QString("⚡ TRANSITIONED to: %1").arg(m_programScene->name()));
    } else {
        // Start animated transition (driven by RenderPipeline)
        m_transitionInProgress = true;
        m_transitionStartTime = QDateTime::currentMSecsSinceEpoch();
        if (m_renderPipeline) {
            m_renderPipeline->setTransitionInProgress(true);
            m_renderPipeline->setTransitionStartTime(m_transitionStartTime);
        }
    }

    m_statusLabel->setStyleSheet("QLabel { color: #00ff00; font-weight: bold; }");
    QTimer::singleShot(2000, this, [this]() { m_statusLabel->setStyleSheet(""); });
}

QImage MainWindow::blendTransitionFrame(const QImage& fromFrame, const QImage& toFrame, float progress, int transitionStyle) const {
    if (fromFrame.isNull() || toFrame.isNull()) return fromFrame.isNull() ? toFrame : fromFrame;
    QSize size = fromFrame.size();
    if (size.isEmpty()) return fromFrame;
    QImage to = toFrame;
    if (to.size() != size) to = to.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

    QImage result(size, QImage::Format_ARGB32);
    QPainter p(&result);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    int w = size.width();
    int h = size.height();

    TransitionStyle style = static_cast<TransitionStyle>(transitionStyle);
    switch (style) {
    case TransitionStyle::Cut:
        p.drawImage(0, 0, progress >= 0.5f ? to : fromFrame);
        break;
    case TransitionStyle::Fade: {
        p.drawImage(0, 0, fromFrame);
        p.setOpacity(progress);
        p.drawImage(0, 0, to);
        break;
    }
    case TransitionStyle::WipeLeft: {
        p.drawImage(0, 0, fromFrame);
        int revealW = static_cast<int>(progress * w);
        if (revealW > 0) {
            p.setClipRect(0, 0, revealW, h);
            p.drawImage(0, 0, to);
        }
        break;
    }
    case TransitionStyle::WipeRight: {
        p.drawImage(0, 0, fromFrame);
        int revealW = static_cast<int>(progress * w);
        if (revealW > 0) {
            p.setClipRect(w - revealW, 0, revealW, h);
            p.drawImage(0, 0, to);
        }
        break;
    }
    case TransitionStyle::SlideLeft: {
        // To scene slides in from the right
        p.drawImage(0, 0, fromFrame);
        int slideW = static_cast<int>(progress * w);
        if (slideW > 0) {
            p.setClipRect(0, 0, slideW, h);
            p.drawImage(slideW - w, 0, to);
        }
        break;
    }
    case TransitionStyle::SlideRight: {
        // To scene slides in from the left
        p.drawImage(0, 0, fromFrame);
        int slideW = static_cast<int>(progress * w);
        if (slideW > 0) {
            int tw = to.width();
            p.drawImage(QRect(w - slideW, 0, slideW, h), to, QRect(tw - slideW, 0, slideW, to.height()));
        }
        break;
    }
    }
    p.end();
    return result;
}

void MainWindow::updateRecordingStatus() {
    // Update recording status
}

void MainWindow::updateDuration(qint64 durationMs) {
    QString s = formatDuration(durationMs);
    if (m_isRecording && m_recorder) {
        qint64 bytes = m_recorder->fileSize();
        if (bytes > 0) {
            double mb = bytes / (1024.0 * 1024.0);
            s += QString(" | %1 MB").arg(mb, 0, 'f', 1);
        }
    }
    m_durationLabel->setText(s);
}

void MainWindow::updatePreviews() {
    // Compositing runs on dedicated render thread (RenderPipeline).
    // This slot is kept for lower-third stateChanged; pipeline emits at ~30 FPS.
}

QString MainWindow::formatDuration(qint64 ms) const {
    int seconds = ms / 1000;
    int hours = seconds / 3600;
    int minutes = (seconds % 3600) / 60;
    int secs = seconds % 60;
    return QString("%1:%2:%3")
        .arg(hours, 2, 10, QChar('0'))
        .arg(minutes, 2, 10, QChar('0'))
        .arg(secs, 2, 10, QChar('0'));
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (m_isRecording || m_isStreaming) {
        QString msg = m_isRecording && m_isStreaming
            ? "Recording and streaming are in progress. Stop and exit?"
            : m_isStreaming
                ? "A live stream is in progress. End stream and exit?"
                : "A recording is in progress. Stop recording and exit?";
        QMessageBox::StandardButton reply = QMessageBox::question(
            this,
            m_isStreaming ? "Stream in Progress" : "Recording in Progress",
            msg,
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
        );
        if (reply == QMessageBox::Yes) {
            if (m_isRecording) {
                QMetaObject::invokeMethod(m_micCapture.get(), "stop", Qt::BlockingQueuedConnection);
                m_recorder->stop();
                m_isRecording = false;
            }
            if (m_isStreaming) {
                m_streamer->stop();
                m_isStreaming = false;
            }
            event->accept();
        } else {
            event->ignore();
        }
    } else {
        event->accept();
    }
    if (event->isAccepted()) {
        QSettings winSettings;
        winSettings.setValue("mainWindow/geometry", saveGeometry());
        winSettings.setValue("mainWindow/state", saveState());
        saveScenesToSettings();
    }
}

} // namespace UI
