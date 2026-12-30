#include "app/MainWindow.hpp"
#include "app/SeekSlider.hpp"

#include "media/MediaProbe.hpp"
#include "media/YoutubeResolver.hpp"
#include "playback/VlcEngine.hpp"
#include "playlist/PlaylistModel.hpp"
#include "util/TimeFormat.hpp"

#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QModelIndex>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSlider>
#include <QStatusBar>
#include <QTableView>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QPushButton>
#include <QSet>
#include <QVariantList>
#include <QtConcurrent/QtConcurrent>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

QString elapsedTime(qint64 milliseconds)
{
    return milliseconds <= 0 ? QStringLiteral("00:00")
                             : TimeFormat::toString(milliseconds);
}

QString durationTime(qint64 milliseconds)
{
    return TimeFormat::toString(milliseconds);
}

QString frequencyText(double frequency)
{
    if (frequency >= 1000.0) {
        return QStringLiteral("%1k").arg(frequency / 1000.0, 0, 'g', 3);
    }
    return QString::number(static_cast<int>(frequency));
}

bool isYouTubeHost(const QString &host)
{
    return host == QStringLiteral("youtube.com")
           || host.endsWith(QStringLiteral(".youtube.com"))
           || host == QStringLiteral("youtu.be");
}

constexpr qsizetype MaxUrlHistory = 20;

} // namespace

class MainWindow::Impl
{
public:
    explicit Impl(MainWindow *mainWindow)
        : window(mainWindow)
        , engine(std::make_unique<VlcEngine>())
        , model(std::make_unique<PlaylistModel>())
    {
        hostDirectory = QString::fromLocal8Bit(qgetenv("WINAMPSHARP_HOST_DIRECTORY"));
        hostWritable = qgetenv("WINAMPSHARP_ALLOW_HOST_WRITE") == "1";
        if (!hostDirectory.isEmpty() && !QDir(hostDirectory).exists()) {
            hostDirectory.clear();
        }

        youtubeCookieFile = QString::fromLocal8Bit(qgetenv("WINAMPSHARP_YOUTUBE_COOKIES"));
        if (youtubeCookieFile.isEmpty()) {
            const QStringList candidates = {QStringLiteral("/src/build/youtube-cookies.txt"),
                                            QStringLiteral("/src/youtube-cookies.txt")};
            for (const QString &candidate : candidates) {
                if (QFileInfo::exists(candidate)) {
                    youtubeCookieFile = candidate;
                    break;
                }
            }
        }
        youtubeBinary = QString::fromLocal8Bit(qgetenv("WINAMPSHARP_YTDLP_BINARY"));
        if (youtubeBinary.isEmpty()) {
            youtubeBinary = QStringLiteral("yt-dlp");
        }

        buildUi();
        connectSignals();
        restoreSettings();
        updateNowPlaying();
        updateState(engine->state());
        pollPosition();
    }

    void shutdown()
    {
        if (shuttingDown) {
            return;
        }
        shuttingDown = true;
        positionTimer.stop();
        saveSettings();

        for (QFutureWatcher<MediaInfo> *watcher : std::as_const(probeWatchers)) {
            QObject::disconnect(watcher, nullptr, window, nullptr);
            delete watcher;
        }
        probeWatchers.clear();

        for (QFutureWatcher<YoutubeResolveResult> *watcher : std::as_const(youtubeWatchers)) {
            QObject::disconnect(watcher, nullptr, window, nullptr);
            delete watcher;
        }
        youtubeWatchers.clear();
        pendingYoutubeSource.clear();

        for (QNetworkReply *reply : std::as_const(metadataReplies)) {
            QObject::disconnect(reply, nullptr, window, nullptr);
            reply->abort();
            delete reply;
        }
        metadataReplies.clear();
        engine->stop();
    }

    MainWindow *window;
    std::unique_ptr<VlcEngine> engine;
    std::unique_ptr<PlaylistModel> model;
    QSettings settings;
    QNetworkAccessManager networkManager;
    QSet<QNetworkReply *> metadataReplies;

    QTableView *playlistView = nullptr;
    QLabel *trackTitleLabel = nullptr;
    QLabel *trackDetailsLabel = nullptr;
    QLabel *trackUrlLabel = nullptr;
    QLabel *timeLabel = nullptr;
    QLabel *volumeValueLabel = nullptr;
    QLabel *preampValueLabel = nullptr;
    QLabel *engineLabel = nullptr;
    SeekSlider *seekSlider = nullptr;
    QSlider *volumeSlider = nullptr;
    QSlider *preampSlider = nullptr;
    QPushButton *previousButton = nullptr;
    QPushButton *playButton = nullptr;
    QPushButton *stopButton = nullptr;
    QPushButton *nextButton = nullptr;
    QPushButton *removeButton = nullptr;
    QCheckBox *equalizerCheckBox = nullptr;
    QComboBox *presetComboBox = nullptr;
    QVector<QSlider *> bandSliders;
    QVector<QLabel *> bandValueLabels;
    QSet<QFutureWatcher<MediaInfo> *> probeWatchers;
    QSet<QFutureWatcher<YoutubeResolveResult> *> youtubeWatchers;
    QUrl pendingYoutubeSource;
    QString youtubeCookieFile;
    QString youtubeBinary;
    QTimer positionTimer;
    QElapsedTimer seekElapsed;
    qint64 pendingSeekMs = -1;
    int pendingSeekValue = -1;
    QString lastDirectory;
    QStringList urlHistory;
    QString hostDirectory;
    bool hostWritable = false;
    int currentRow = -1;
    bool shuttingDown = false;

    void buildUi();
    void connectSignals();
    void restoreSettings();
    void saveSettings();
    QString dialogDirectory(bool forSave) const;
    void openFiles();
    void openStream();
    void rememberUrl(const QString &url);
    void loadPlaylist();
    void savePlaylist() const;
    void addFiles(const QStringList &files);
    int addSource(const QUrl &source, const QString &location,
                  const QString &fallbackTitle, bool probeLocalFile);
    void startProbe(const QUrl &source, const QString &filePath);
    void fetchRemoteTitle(const QUrl &source);
    int findRow(const QUrl &source) const;
    void removeSelected();
    void playRow(int row);
    void startYoutubeResolve(const QUrl &source);
    void playResolvedSource(int row, const QUrl &playbackSource);
    void togglePlayback();
    void playNext();
    void playPrevious();
    void updateNowPlaying();
    void updateState(VlcEngine::State state);
    void pollPosition();
    void seekToSlider(int value);
    void applyEqualizer();
    void applyPreset(int index);
    void markCustomPreset();
};

void MainWindow::Impl::buildUi()
{
    window->setWindowTitle(QStringLiteral("WinAmp# %1 — MVP audio")
                               .arg(QApplication::applicationVersion()));
    window->setMinimumSize(940, 640);
    window->resize(1120, 760);

    auto *central = new QWidget(window);
    auto *outerLayout = new QVBoxLayout(central);
    outerLayout->setContentsMargins(14, 12, 14, 12);
    outerLayout->setSpacing(12);

    auto *brandLayout = new QHBoxLayout;
    auto *brandLabel = new QLabel(QStringLiteral("WINAMP#"), central);
    brandLabel->setObjectName(QStringLiteral("brandLabel"));
    auto *subtitleLabel = new QLabel(QStringLiteral("LECTEUR AUDIO  •  MVP"), central);
    subtitleLabel->setStyleSheet(QStringLiteral("color: #9fb0bc; letter-spacing: 1px;"));
    brandLayout->addWidget(brandLabel);
    brandLayout->addWidget(subtitleLabel);
    brandLayout->addStretch();
    auto *technologyLabel = new QLabel(QStringLiteral("Qt 6  •  libVLC  •  FFmpeg"), central);
    technologyLabel->setStyleSheet(QStringLiteral("color: #65727c;"));
    brandLayout->addWidget(technologyLabel);
    outerLayout->addLayout(brandLayout);

    auto *playerGroup = new QGroupBox(QStringLiteral("Lecture en cours"), central);
    auto *playerLayout = new QVBoxLayout(playerGroup);
    trackTitleLabel = new QLabel(QStringLiteral("Aucun titre sélectionné"), playerGroup);
    trackTitleLabel->setObjectName(QStringLiteral("trackTitleLabel"));
    trackDetailsLabel = new QLabel(QStringLiteral("Ajoutez des fichiers audio pour commencer."), playerGroup);
    trackDetailsLabel->setStyleSheet(QStringLiteral("color: #9fb0bc;"));
    trackUrlLabel = new QLabel(playerGroup);
    trackUrlLabel->setObjectName(QStringLiteral("trackUrlLabel"));
    trackUrlLabel->setWordWrap(true);
    trackUrlLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    trackUrlLabel->setStyleSheet(QStringLiteral("color: #9fb0bc; font-size: 12px;"));
    timeLabel = new QLabel(QStringLiteral("00:00 / --:--"), playerGroup);
    timeLabel->setObjectName(QStringLiteral("timeLabel"));
    timeLabel->setAlignment(Qt::AlignCenter);

    seekSlider = new SeekSlider(Qt::Horizontal, playerGroup);
    seekSlider->setObjectName(QStringLiteral("seekSlider"));
    seekSlider->setRange(0, 1000);
    seekSlider->setToolTip(QStringLiteral("Position dans le titre"));

    playerLayout->addWidget(trackTitleLabel);
    playerLayout->addWidget(trackDetailsLabel);
    playerLayout->addWidget(trackUrlLabel);
    playerLayout->addWidget(timeLabel);
    playerLayout->addWidget(seekSlider);

    auto *transportLayout = new QHBoxLayout;
    previousButton = new QPushButton(QStringLiteral("<<"), playerGroup);
    previousButton->setObjectName(QStringLiteral("previousButton"));
    playButton = new QPushButton(QStringLiteral("Play"), playerGroup);
    playButton->setObjectName(QStringLiteral("playButton"));
    playButton->setToolTip(QStringLiteral("Play / Pause (Espace)"));

    auto *playPauseShortcut = new QShortcut(QKeySequence(QStringLiteral("Space")), window);
    playPauseShortcut->setAutoRepeat(false);
    QObject::connect(playPauseShortcut, &QShortcut::activated, window,
                     [this]() { togglePlayback(); });

    stopButton = new QPushButton(QStringLiteral("Stop"), playerGroup);
    stopButton->setObjectName(QStringLiteral("stopButton"));
    nextButton = new QPushButton(QStringLiteral(">>"), playerGroup);
    nextButton->setObjectName(QStringLiteral("nextButton"));
    transportLayout->addWidget(previousButton);
    transportLayout->addWidget(playButton);
    transportLayout->addWidget(stopButton);
    transportLayout->addWidget(nextButton);
    transportLayout->addStretch();
    transportLayout->addWidget(new QLabel(QStringLiteral("Volume"), playerGroup));
    volumeSlider = new QSlider(Qt::Horizontal, playerGroup);
    volumeSlider->setRange(0, 100);
    volumeSlider->setValue(80);
    volumeSlider->setMaximumWidth(170);
    volumeSlider->setToolTip(QStringLiteral("Volume de sortie"));
    volumeValueLabel = new QLabel(QStringLiteral("80 %"), playerGroup);
    volumeValueLabel->setMinimumWidth(46);
    volumeValueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    transportLayout->addWidget(volumeSlider);
    transportLayout->addWidget(volumeValueLabel);
    playerLayout->addLayout(transportLayout);
    outerLayout->addWidget(playerGroup);

    auto *contentLayout = new QHBoxLayout;
    auto *playlistGroup = new QGroupBox(QStringLiteral("Playlist"), central);
    auto *playlistLayout = new QVBoxLayout(playlistGroup);
    playlistView = new QTableView(playlistGroup);
    playlistView->setModel(model.get());
    playlistView->setSelectionBehavior(QAbstractItemView::SelectRows);
    playlistView->setSelectionMode(QAbstractItemView::SingleSelection);
    playlistView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    playlistView->setAlternatingRowColors(true);
    playlistView->verticalHeader()->setVisible(false);
    playlistView->horizontalHeader()->setSectionResizeMode(PlaylistModel::TitleColumn,
                                                            QHeaderView::Stretch);
    playlistView->horizontalHeader()->setSectionResizeMode(PlaylistModel::ArtistColumn,
                                                            QHeaderView::ResizeToContents);
    playlistView->horizontalHeader()->setSectionResizeMode(PlaylistModel::DurationColumn,
                                                            QHeaderView::ResizeToContents);
    playlistView->setMinimumSize(430, 260);
    playlistLayout->addWidget(playlistView);

    auto *playlistButtonsLayout = new QHBoxLayout;
    auto *addButton = new QPushButton(QStringLiteral("Ajouter"), playlistGroup);
    removeButton = new QPushButton(QStringLiteral("Supprimer"), playlistGroup);
    auto *urlButton = new QPushButton(QStringLiteral("URL"), playlistGroup);
    urlButton->setObjectName(QStringLiteral("urlButton"));
    urlButton->setToolTip(QStringLiteral("Ajouter une piste audio par URL"));
    auto *loadButton = new QPushButton(QStringLiteral("Ouvrir M3U"), playlistGroup);
    auto *saveButton = new QPushButton(QStringLiteral("Enregistrer M3U"), playlistGroup);
    playlistButtonsLayout->addWidget(addButton);
    playlistButtonsLayout->addWidget(removeButton);
    playlistButtonsLayout->addWidget(urlButton);
    playlistButtonsLayout->addStretch();
    playlistButtonsLayout->addWidget(loadButton);
    playlistButtonsLayout->addWidget(saveButton);
    playlistLayout->addLayout(playlistButtonsLayout);
    contentLayout->addWidget(playlistGroup, 1);

    auto *equalizerGroup = new QGroupBox(QStringLiteral("Égaliseur"), central);
    equalizerGroup->setMinimumWidth(420);
    equalizerGroup->setMaximumWidth(470);
    auto *equalizerLayout = new QVBoxLayout(equalizerGroup);
    auto *equalizerOptionsLayout = new QHBoxLayout;
    equalizerCheckBox = new QCheckBox(QStringLiteral("Actif"), equalizerGroup);
    equalizerCheckBox->setChecked(true);
    presetComboBox = new QComboBox(equalizerGroup);
    presetComboBox->addItems({QStringLiteral("Personnalisé"), QStringLiteral("Plat"),
                              QStringLiteral("Rock"), QStringLiteral("Pop"),
                              QStringLiteral("Jazz"), QStringLiteral("Classique"),
                              QStringLiteral("Voix"), QStringLiteral("Headphones"),
                              QStringLiteral("Hall"), QStringLiteral("Live"),
                              QStringLiteral("Techno")});
    equalizerOptionsLayout->addWidget(equalizerCheckBox);
    equalizerOptionsLayout->addStretch();
    equalizerOptionsLayout->addWidget(new QLabel(QStringLiteral("Preset"), equalizerGroup));
    equalizerOptionsLayout->addWidget(presetComboBox);
    equalizerLayout->addLayout(equalizerOptionsLayout);

    auto *bandsLayout = new QHBoxLayout;
    bandsLayout->setSpacing(5);
    auto *preampLayout = new QVBoxLayout;
    auto *preampTitleLabel = new QLabel(QStringLiteral("Pré"), equalizerGroup);
    preampTitleLabel->setAlignment(Qt::AlignCenter);
    preampValueLabel = new QLabel(QStringLiteral("0"), equalizerGroup);
    preampValueLabel->setAlignment(Qt::AlignCenter);
    preampSlider = new QSlider(Qt::Vertical, equalizerGroup);
    preampSlider->setRange(-20, 20);
    preampSlider->setValue(0);
    preampSlider->setToolTip(QStringLiteral("Préamplification en dB"));
    auto *preampUnitLabel = new QLabel(QStringLiteral("dB"), equalizerGroup);
    preampUnitLabel->setAlignment(Qt::AlignCenter);
    preampLayout->addWidget(preampTitleLabel);
    preampLayout->addWidget(preampValueLabel);
    preampLayout->addWidget(preampSlider, 1, Qt::AlignHCenter);
    preampLayout->addWidget(preampUnitLabel);
    bandsLayout->addLayout(preampLayout);

    for (int index = 0; index < VlcEngine::bandCount(); ++index) {
        auto *bandLayout = new QVBoxLayout;
        auto *valueLabel = new QLabel(QStringLiteral("0"), equalizerGroup);
        valueLabel->setAlignment(Qt::AlignCenter);
        auto *slider = new QSlider(Qt::Vertical, equalizerGroup);
        slider->setRange(-20, 20);
        slider->setValue(0);
        slider->setFixedWidth(30);
        slider->setToolTip(QStringLiteral("%1 Hz").arg(VlcEngine::bandFrequency(index)));
        auto *frequencyLabel = new QLabel(frequencyText(VlcEngine::bandFrequency(index)),
                                          equalizerGroup);
        frequencyLabel->setAlignment(Qt::AlignCenter);
        frequencyLabel->setStyleSheet(QStringLiteral("color: #9fb0bc; font-size: 11px;"));
        bandLayout->addWidget(valueLabel);
        bandLayout->addWidget(slider, 1, Qt::AlignHCenter);
        bandLayout->addWidget(frequencyLabel);
        bandsLayout->addLayout(bandLayout);
        bandSliders.append(slider);
        bandValueLabels.append(valueLabel);
    }
    equalizerLayout->addLayout(bandsLayout, 1);
    auto *equalizerHint = new QLabel(QStringLiteral("Gains en dB • −20 à +20"), equalizerGroup);
    equalizerHint->setAlignment(Qt::AlignCenter);
    equalizerHint->setStyleSheet(QStringLiteral("color: #65727c; font-size: 11px;"));
    equalizerLayout->addWidget(equalizerHint);
    contentLayout->addWidget(equalizerGroup);
    outerLayout->addLayout(contentLayout, 1);

    window->setCentralWidget(central);
    engineLabel = new QLabel(window);
    engineLabel->setText(engine->isValid() ? QStringLiteral("libVLC prêt")
                                           : QStringLiteral("libVLC indisponible"));
    window->statusBar()->addPermanentWidget(engineLabel);
    window->statusBar()->showMessage(engine->isValid()
                                         ? QStringLiteral("Prêt")
                                         : engine->initializationError(), 10000);

    QMenu *fileMenu = window->menuBar()->addMenu(QStringLiteral("Fichier"));
    QAction *openAction = fileMenu->addAction(QStringLiteral("Ajouter des fichiers…"));
    openAction->setShortcut(QKeySequence::Open);
    QAction *streamAction = fileMenu->addAction(QStringLiteral("Ajouter un flux…"));
    fileMenu->addSeparator();
    QAction *loadAction = fileMenu->addAction(QStringLiteral("Ouvrir une playlist M3U…"));
    loadAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+O")));
    QAction *saveAction = fileMenu->addAction(QStringLiteral("Enregistrer la playlist M3U…"));
    saveAction->setShortcut(QKeySequence::Save);
    fileMenu->addSeparator();
    QAction *removeAction = fileMenu->addAction(QStringLiteral("Supprimer la sélection"));
    removeAction->setShortcut(QKeySequence(QStringLiteral("Del")));
    QAction *quitAction = fileMenu->addAction(QStringLiteral("Quitter"));
    quitAction->setShortcut(QKeySequence::Quit);

    QMenu *helpMenu = window->menuBar()->addMenu(QStringLiteral("Aide"));
    QAction *aboutAction = helpMenu->addAction(QStringLiteral("À propos de WinAmp#"));

    QObject::connect(openAction, &QAction::triggered, window, [this]() { openFiles(); });
    QObject::connect(streamAction, &QAction::triggered, window, [this]() { openStream(); });
    QObject::connect(loadAction, &QAction::triggered, window, [this]() { loadPlaylist(); });
    QObject::connect(saveAction, &QAction::triggered, window, [this]() { savePlaylist(); });
    QObject::connect(removeAction, &QAction::triggered, window, [this]() { removeSelected(); });
    QObject::connect(quitAction, &QAction::triggered, window, &QWidget::close);
    QObject::connect(aboutAction, &QAction::triggered, window, [this]() {
        QMessageBox::about(window, QStringLiteral("À propos de WinAmp#"),
                           QStringLiteral("WinAmp# %1\n\nMVP audio multiplateforme basé sur Qt 6, "
                                           "libVLC et FFmpeg.\n\nInterface originale inspirée des "
                                           "lecteurs compacts ; projet non affilié à WinAmp.")
                               .arg(QApplication::applicationVersion()));
    });
    QObject::connect(addButton, &QPushButton::clicked, window, [this]() { openFiles(); });
    QObject::connect(removeButton, &QPushButton::clicked, window, [this]() { removeSelected(); });
    QObject::connect(urlButton, &QPushButton::clicked, window, [this]() { openStream(); });
    QObject::connect(loadButton, &QPushButton::clicked, window, [this]() { loadPlaylist(); });
    QObject::connect(saveButton, &QPushButton::clicked, window, [this]() { savePlaylist(); });
}

void MainWindow::Impl::connectSignals()
{
    qRegisterMetaType<VlcEngine::State>("VlcEngine::State");
    qRegisterMetaType<YoutubeResolveResult>("YoutubeResolveResult");

    QObject::connect(playButton, &QPushButton::clicked, window,
                     [this]() { togglePlayback(); });
    QObject::connect(stopButton, &QPushButton::clicked, window, [this]() {
        pendingSeekMs = -1;
        pendingSeekValue = -1;
        engine->stop();
        pollPosition();
    });
    QObject::connect(previousButton, &QPushButton::clicked, window, [this]() { playPrevious(); });
    QObject::connect(nextButton, &QPushButton::clicked, window, [this]() { playNext(); });
    QObject::connect(playlistView, &QTableView::doubleClicked, window,
                     [this](const QModelIndex &index) {
                         if (index.isValid()) {
                             playRow(index.row());
                         }
                     });
    QObject::connect(seekSlider, &QSlider::sliderMoved, window,
                     [this](int value) { seekToSlider(value); });
    QObject::connect(volumeSlider, &QSlider::valueChanged, window, [this](int value) {
        engine->setVolume(value);
        volumeValueLabel->setText(QStringLiteral("%1 %").arg(value));
    });
    QObject::connect(equalizerCheckBox, &QCheckBox::toggled, window, [this](bool enabled) {
        engine->setEqualizerEnabled(enabled);
    });
    QObject::connect(presetComboBox, &QComboBox::currentIndexChanged, window,
                     [this](int index) { applyPreset(index); });
    QObject::connect(preampSlider, &QSlider::valueChanged, window, [this](int value) {
        preampValueLabel->setText(QString::number(value));
        engine->setPreamp(value);
        markCustomPreset();
    });
    for (int index = 0; index < bandSliders.size(); ++index) {
        QObject::connect(bandSliders[index], &QSlider::valueChanged, window,
                         [this, index](int value) {
                             bandValueLabels[index]->setText(QString::number(value));
                             engine->setBandGain(index, value);
                             markCustomPreset();
                         });
    }

    QObject::connect(engine.get(), &VlcEngine::stateChanged, window,
                     [this](VlcEngine::State state) { updateState(state); });
    QObject::connect(engine.get(), &VlcEngine::errorOccurred, window,
                     [this](const QString &message) {
                         window->statusBar()->showMessage(message, 10000);
                     });
    QObject::connect(engine.get(), &VlcEngine::mediaEnded, window, [this]() {
        if (currentRow + 1 < model->count()) {
            playRow(currentRow + 1);
        } else {
            pollPosition();
        }
    });
    QObject::connect(model.get(), &QAbstractItemModel::rowsRemoved, window,
                     [this](const QModelIndex &, int first, int last) {
                         if (currentRow >= first && currentRow <= last) {
                             pendingSeekMs = -1;
                             pendingSeekValue = -1;
                             engine->clearMedia();
                             currentRow = -1;
                             updateNowPlaying();
                             pollPosition();
                         } else if (currentRow > last) {
                             currentRow -= last - first + 1;
                         }
                         updateState(engine->state());
                     });
    QObject::connect(model.get(), &QAbstractItemModel::rowsInserted, window,
                     [this](const QModelIndex &, int, int) { updateState(engine->state()); });
    QObject::connect(&positionTimer, &QTimer::timeout, window, [this]() { pollPosition(); });
    positionTimer.start(250);
}

void MainWindow::Impl::restoreSettings()
{
    volumeSlider->setValue(settings.value(QStringLiteral("audio/volume"), 80).toInt());
    engine->setVolume(volumeSlider->value());
    volumeValueLabel->setText(QStringLiteral("%1 %").arg(volumeSlider->value()));

    preampSlider->setValue(settings.value(QStringLiteral("audio/preamp"), 0).toInt());
    const QVariantList bands = settings.value(QStringLiteral("audio/bands")).toList();
    for (int index = 0; index < bandSliders.size() && index < bands.size(); ++index) {
        bandSliders[index]->setValue(bands[index].toInt());
        bandValueLabels[index]->setText(QString::number(bandSliders[index]->value()));
    }
    presetComboBox->setCurrentIndex(settings.value(QStringLiteral("audio/preset"), 0).toInt());
    equalizerCheckBox->setChecked(settings.value(QStringLiteral("audio/equalizerEnabled"), true).toBool());
    applyEqualizer();

    lastDirectory = settings.value(QStringLiteral("ui/lastDirectory")).toString();
    urlHistory = settings.value(QStringLiteral("history/urls")).toStringList();
    while (urlHistory.size() > MaxUrlHistory) {
        urlHistory.removeLast();
    }
    const QByteArray geometry = settings.value(QStringLiteral("ui/geometry")).toByteArray();
    if (!geometry.isEmpty()) {
        window->restoreGeometry(geometry);
    }
}

void MainWindow::Impl::saveSettings()
{
    settings.setValue(QStringLiteral("audio/volume"), volumeSlider->value());
    settings.setValue(QStringLiteral("audio/preamp"), preampSlider->value());
    settings.setValue(QStringLiteral("audio/equalizerEnabled"), equalizerCheckBox->isChecked());
    settings.setValue(QStringLiteral("audio/preset"), presetComboBox->currentIndex());
    QVariantList bands;
    for (const QSlider *slider : bandSliders) {
        bands.append(slider->value());
    }
    settings.setValue(QStringLiteral("audio/bands"), bands);
    settings.setValue(QStringLiteral("ui/lastDirectory"), lastDirectory);
    settings.setValue(QStringLiteral("history/urls"), urlHistory);
    settings.setValue(QStringLiteral("ui/geometry"), window->saveGeometry());
    settings.sync();
}

QString MainWindow::Impl::dialogDirectory(bool forSave) const
{
    if (forSave && !hostDirectory.isEmpty() && !hostWritable) {
        const QString cleanDirectory = QDir::cleanPath(lastDirectory);
        if (cleanDirectory == QStringLiteral("/src")
            || cleanDirectory.startsWith(QStringLiteral("/src/"))) {
            return cleanDirectory;
        }
        return QStringLiteral("/src");
    }

    if (!lastDirectory.isEmpty() && QDir(lastDirectory).exists()) {
        return lastDirectory;
    }
    if (!hostDirectory.isEmpty()) {
        return hostDirectory;
    }
    return QDir::homePath();
}

void MainWindow::Impl::openFiles()
{
    const QStringList files = QFileDialog::getOpenFileNames(
        window, QStringLiteral("Ajouter des fichiers audio"), dialogDirectory(false),
        QStringLiteral("Fichiers audio (*.mp3 *.flac *.ogg *.opus *.wav *.m4a *.aac *.wma);;"
                       "Tous les fichiers (*)"),
        nullptr, QFileDialog::DontUseNativeDialog);
    if (!files.isEmpty()) {
        lastDirectory = QFileInfo(files.first()).absolutePath();
        addFiles(files);
    }
}

void MainWindow::Impl::addFiles(const QStringList &files)
{
    int added = 0;
    for (const QString &file : files) {
        const QFileInfo info(file);
        if (!info.isFile()) {
            window->statusBar()->showMessage(QStringLiteral("Fichier ignoré : %1").arg(file), 5000);
            continue;
        }
        const QString path = info.absoluteFilePath();
        addSource(QUrl::fromLocalFile(path), path, info.completeBaseName(), true);
        ++added;
    }
    if (added > 0) {
        window->statusBar()->showMessage(QStringLiteral("%1 fichier(s) ajouté(s). "
                                                        "Double-cliquez pour écouter.").arg(added), 5000);
    }
}

int MainWindow::Impl::addSource(const QUrl &source, const QString &location,
                                const QString &fallbackTitle, bool probeLocalFile)
{
    const int existingRow = findRow(source);
    if (existingRow >= 0) {
        return existingRow;
    }

    PlaylistTrack track;
    track.source = source;
    track.filePath = location;
    track.title = fallbackTitle;
    const int row = model->addTrack(track);
    if (probeLocalFile) {
        startProbe(source, location);
    } else {
        fetchRemoteTitle(source);
    }
    return row;
}

void MainWindow::Impl::startProbe(const QUrl &source, const QString &filePath)
{
    auto *watcher = new QFutureWatcher<MediaInfo>(window);
    probeWatchers.insert(watcher);
    QObject::connect(watcher, &QFutureWatcher<MediaInfo>::finished, window,
                     [this, watcher, source]() {
                         probeWatchers.remove(watcher);
                         if (shuttingDown) {
                             watcher->deleteLater();
                             return;
                         }

                         const MediaInfo info = watcher->result();
                         const int row = findRow(source);
                         if (row >= 0 && info.valid) {
                             auto track = model->trackAt(row);
                             if (track) {
                                 if (!info.title.isEmpty()) {
                                     track->title = info.title;
                                 }
                                 track->artist = info.artist;
                                 track->album = info.album;
                                 track->durationMs = info.durationMs;
                                 track->sampleRate = info.sampleRate;
                                 track->channels = info.channels;
                                 model->updateTrack(row, *track);
                                 if (row == currentRow) {
                                     updateNowPlaying();
                                     pollPosition();
                                 }
                             }
                         } else if (row >= 0 && !info.error.isEmpty()) {
                             window->statusBar()->showMessage(
                                 QStringLiteral("Métadonnées indisponibles : %1").arg(info.error), 7000);
                         }
                         watcher->deleteLater();
                     });
    watcher->setFuture(QtConcurrent::run([filePath]() { return MediaProbe::probe(filePath); }));
}

void MainWindow::Impl::fetchRemoteTitle(const QUrl &source)
{
    if (!isYouTubeHost(source.host().toLower())) {
        return;
    }

    QUrl endpoint(QStringLiteral("https://www.youtube.com/oembed"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("url"), source.toString());
    query.addQueryItem(QStringLiteral("format"), QStringLiteral("json"));
    endpoint.setQuery(query);

    QNetworkRequest request(endpoint);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("WinAmpSharp/0.1"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = networkManager.get(request);
    metadataReplies.insert(reply);
    QTimer::singleShot(15000, reply, [reply]() {
        if (reply->isRunning()) {
            reply->abort();
        }
    });

    QObject::connect(reply, &QNetworkReply::finished, window,
                     [this, reply, source]() {
                         metadataReplies.remove(reply);
                         const QNetworkReply::NetworkError error = reply->error();
                         const QString errorMessage = reply->errorString();
                         const QByteArray payload = reply->readAll();
                         reply->deleteLater();
                         if (shuttingDown) {
                             return;
                         }
                         if (error != QNetworkReply::NoError) {
                             window->statusBar()->showMessage(
                                 QStringLiteral("Titre distant indisponible : %1").arg(errorMessage), 7000);
                             return;
                         }

                         QJsonParseError parseError;
                         const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
                         if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
                             window->statusBar()->showMessage(
                                 QStringLiteral("Réponse de métadonnées YouTube invalide."), 7000);
                             return;
                         }

                         const QJsonObject object = document.object();
                         const QString title = object.value(QStringLiteral("title")).toString().trimmed();
                         const QString author = object.value(QStringLiteral("author_name")).toString().trimmed();
                         const int row = findRow(source);
                         if (title.isEmpty() || row < 0) {
                             return;
                         }
                         auto track = model->trackAt(row);
                         if (!track) {
                             return;
                         }

                         track->title = title;
                         if (!author.isEmpty()) {
                             track->artist = author;
                         }
                         model->updateTrack(row, *track);
                         if (row == currentRow) {
                             updateNowPlaying();
                         }
                         window->statusBar()->showMessage(
                             QStringLiteral("Titre YouTube mis à jour : %1").arg(title), 5000);
                     });
}

int MainWindow::Impl::findRow(const QUrl &source) const
{
    for (int row = 0; row < model->count(); ++row) {
        const auto track = model->trackAt(row);
        if (track && track->source == source) {
            return row;
        }
    }
    return -1;
}

void MainWindow::Impl::openStream()
{
    QInputDialog dialog(window);
    dialog.setWindowTitle(QStringLiteral("Ajouter une piste par URL"));
    dialog.setLabelText(QStringLiteral("URL de la piste audio (HTTP, HTTPS, RTSP ou RTMP) :"));
    QStringList items = urlHistory;
    if (items.isEmpty()) {
        items.append(QStringLiteral("https://"));
    }
    dialog.setInputMode(QInputDialog::TextInput);
    dialog.setComboBoxItems(items);
    dialog.setComboBoxEditable(true);
    dialog.setTextValue(items.first());
    dialog.setOkButtonText(QStringLiteral("Ajouter"));
    dialog.setCancelButtonText(QStringLiteral("Annuler"));
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const QString text = dialog.textValue().trimmed();
    if (text.isEmpty()) {
        return;
    }

    const QUrl url(text);
    const QStringList allowedSchemes = {QStringLiteral("http"), QStringLiteral("https"),
                                        QStringLiteral("rtsp"), QStringLiteral("rtmp")};
    if (!url.isValid() || !allowedSchemes.contains(url.scheme().toLower()) || url.host().isEmpty()) {
        QMessageBox::warning(window, QStringLiteral("Flux invalide"),
                             QStringLiteral("L'URL doit utiliser HTTP, HTTPS, RTSP ou RTMP."));
        return;
    }

    const QString normalizedUrl = url.toString();
    rememberUrl(normalizedUrl);

    const QString host = url.host().toLower();
    const QUrlQuery query(url);
    QString title;
    if ((host == QStringLiteral("youtube.com") || host.endsWith(QStringLiteral(".youtube.com")))
        && query.hasQueryItem(QStringLiteral("v"))) {
        title = QStringLiteral("YouTube — %1").arg(query.queryItemValue(QStringLiteral("v")));
    } else if (host == QStringLiteral("youtu.be")) {
        title = QStringLiteral("YouTube — %1").arg(url.path().mid(1));
    } else {
        title = url.fileName();
    }
    if (title.isEmpty() || title == QStringLiteral("watch") || title == QStringLiteral("YouTube — ")) {
        title = host.isEmpty() ? url.toString() : host;
    }
    addSource(url, normalizedUrl, title, false);
}

void MainWindow::Impl::rememberUrl(const QString &url)
{
    const QString normalized = url.trimmed();
    if (normalized.isEmpty()) {
        return;
    }

    urlHistory.removeAll(normalized);
    urlHistory.prepend(normalized);
    while (urlHistory.size() > MaxUrlHistory) {
        urlHistory.removeLast();
    }
    settings.setValue(QStringLiteral("history/urls"), urlHistory);
    settings.sync();
}

void MainWindow::Impl::loadPlaylist()
{
    const QString fileName = QFileDialog::getOpenFileName(
        window, QStringLiteral("Ouvrir une playlist"), dialogDirectory(false),
        QStringLiteral("Playlists M3U (*.m3u *.m3u8);;Tous les fichiers (*)"),
        nullptr, QFileDialog::DontUseNativeDialog);
    if (fileName.isEmpty()) {
        return;
    }

    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(window, QStringLiteral("Playlist illisible"), file.errorString());
        return;
    }

    const QDir directory = QFileInfo(fileName).absoluteDir();
    QTextStream stream(&file);
    int added = 0;
    while (!stream.atEnd()) {
        const QString line = stream.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }

        const QFileInfo localInfo(line);
        const QUrl url(line);
        if (localInfo.isAbsolute() || url.scheme().isEmpty()) {
            const QString path = directory.absoluteFilePath(line);
            const QFileInfo pathInfo(path);
            if (pathInfo.isFile()) {
                addSource(QUrl::fromLocalFile(pathInfo.absoluteFilePath()),
                          pathInfo.absoluteFilePath(), pathInfo.completeBaseName(), true);
                ++added;
            }
        } else {
            addSource(url, url.toString(), url.fileName().isEmpty() ? url.host() : url.fileName(), false);
            ++added;
        }
    }
    lastDirectory = QFileInfo(fileName).absolutePath();
    window->statusBar()->showMessage(QStringLiteral("%1 entrée(s) importée(s).").arg(added), 5000);
}

void MainWindow::Impl::savePlaylist() const
{
    if (model->count() == 0) {
        window->statusBar()->showMessage(QStringLiteral("La playlist est vide."), 5000);
        return;
    }

    const QString fileName = QFileDialog::getSaveFileName(
        window, QStringLiteral("Enregistrer la playlist"), dialogDirectory(true),
        QStringLiteral("Playlist M3U (*.m3u);;Playlist M3U UTF-8 (*.m3u8)"),
        nullptr, QFileDialog::DontUseNativeDialog);
    if (fileName.isEmpty()) {
        return;
    }

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        QMessageBox::warning(window, QStringLiteral("Enregistrement impossible"), file.errorString());
        return;
    }

    QTextStream stream(&file);
    stream << "#EXTM3U\n";
    for (int row = 0; row < model->count(); ++row) {
        const auto track = model->trackAt(row);
        if (!track) {
            continue;
        }
        const qint64 seconds = track->durationMs > 0 ? track->durationMs / 1000 : -1;
        const QString title = track->artist.isEmpty()
                                  ? track->title
                                  : QStringLiteral("%1 - %2").arg(track->artist, track->title);
        stream << "#EXTINF:" << seconds << ',' << title << '\n';
        if (track->source.isLocalFile()) {
            stream << QFileInfo(track->source.toLocalFile()).absoluteFilePath() << '\n';
        } else {
            stream << track->source.toString(QUrl::FullyEncoded) << '\n';
        }
    }
    window->statusBar()->showMessage(QStringLiteral("Playlist enregistrée : %1").arg(fileName), 5000);
}

void MainWindow::Impl::removeSelected()
{
    QModelIndexList rows = playlistView->selectionModel()->selectedRows();
    std::sort(rows.begin(), rows.end(), [](const QModelIndex &left, const QModelIndex &right) {
        return left.row() > right.row();
    });
    for (const QModelIndex &index : std::as_const(rows)) {
        model->removeRow(index.row());
    }
}

void MainWindow::Impl::playRow(int row)
{
    const auto track = model->trackAt(row);
    if (!track || !engine->isValid()) {
        return;
    }

    if (YoutubeResolver::isYouTubeUrl(track->source)) {
        if (pendingYoutubeSource == track->source) {
            return;
        }
        pendingYoutubeSource = track->source;
        startYoutubeResolve(track->source);
        return;
    }

    pendingYoutubeSource.clear();
    playResolvedSource(row, track->source);
}

void MainWindow::Impl::startYoutubeResolve(const QUrl &source)
{
    if (youtubeCookieFile.isEmpty()) {
        pendingYoutubeSource.clear();
        window->statusBar()->showMessage(
            QStringLiteral("Configurez WINAMPSHARP_YOUTUBE_COOKIES pour lire YouTube."), 10000);
        return;
    }

    window->statusBar()->showMessage(QStringLiteral("Résolution de la piste YouTube…"));
    auto *watcher = new QFutureWatcher<YoutubeResolveResult>(window);
    youtubeWatchers.insert(watcher);
    QObject::connect(watcher, &QFutureWatcher<YoutubeResolveResult>::finished, window,
                     [this, watcher, source]() {
                         youtubeWatchers.remove(watcher);
                         const YoutubeResolveResult result = watcher->result();
                         watcher->deleteLater();
                         if (shuttingDown) {
                             return;
                         }

                         const int row = findRow(source);
                         if (result.success && row >= 0) {
                             auto track = model->trackAt(row);
                             if (track) {
                                 if (!result.title.isEmpty()) {
                                     track->title = result.title;
                                 }
                                 if (!result.artist.isEmpty()) {
                                     track->artist = result.artist;
                                 }
                                 if (result.durationMs > 0) {
                                     track->durationMs = result.durationMs;
                                 }
                                 model->updateTrack(row, *track);
                                 if (row == currentRow) {
                                     updateNowPlaying();
                                 }
                             }
                         }

                         if (pendingYoutubeSource != source) {
                             return;
                         }
                         pendingYoutubeSource.clear();
                         if (!result.success) {
                             window->statusBar()->showMessage(result.error, 10000);
                             return;
                         }
                         if (row >= 0) {
                             playResolvedSource(row, result.streamUrl);
                         }
                     });

    const QString cookieFile = youtubeCookieFile;
    const QString binaryFile = youtubeBinary;
    watcher->setFuture(QtConcurrent::run([source, cookieFile, binaryFile]() {
        return YoutubeResolver::resolve(source, cookieFile, binaryFile);
    }));
}

void MainWindow::Impl::playResolvedSource(int row, const QUrl &playbackSource)
{
    const auto track = model->trackAt(row);
    if (!track || !engine->isValid()) {
        return;
    }

    pendingSeekMs = -1;
    pendingSeekValue = -1;
    if (!engine->setMedia(playbackSource)) {
        window->statusBar()->showMessage(QStringLiteral("Impossible d'ouvrir : %1")
                                             .arg(track->filePath), 7000);
        return;
    }
    currentRow = row;
    playlistView->selectRow(row);
    updateNowPlaying();
    applyEqualizer();
    engine->play();
    window->statusBar()->showMessage(QStringLiteral("Ouverture de %1…").arg(track->title), 5000);
    updateState(engine->state());
}

void MainWindow::Impl::togglePlayback()
{
    if (!engine->isValid()) {
        return;
    }

    switch (engine->state()) {
    case VlcEngine::State::Playing:
    case VlcEngine::State::Opening:
        // Bascule Play/Pause sans recharger le média : la position est conservée.
        engine->setPaused(true);
        break;
    case VlcEngine::State::Paused:
        engine->setPaused(false);
        break;
    case VlcEngine::State::Ended:
        if (currentRow >= 0) {
            playRow(currentRow);
        } else if (model->count() > 0) {
            playRow(0);
        }
        break;
    default:
        if (engine->hasMedia()) {
            engine->play();
        } else if (model->count() > 0) {
            playRow(0);
        }
        break;
    }
}

void MainWindow::Impl::playNext()
{
    if (currentRow + 1 < model->count()) {
        playRow(currentRow + 1);
    } else {
        window->statusBar()->showMessage(QStringLiteral("Fin de la playlist."), 4000);
    }
}

void MainWindow::Impl::playPrevious()
{
    if (engine->timeMs() > 3000) {
        engine->setPosition(0.0);
        return;
    }
    if (currentRow > 0) {
        playRow(currentRow - 1);
    } else if (currentRow == 0) {
        engine->setPosition(0.0);
    }
}

void MainWindow::Impl::updateNowPlaying()
{
    const auto track = model->trackAt(currentRow);
    if (!track) {
        trackTitleLabel->setText(QStringLiteral("Aucun titre sélectionné"));
        trackDetailsLabel->setText(model->count() == 0
                                       ? QStringLiteral("Ajoutez des fichiers audio pour commencer.")
                                       : QStringLiteral("Double-cliquez sur un titre pour écouter."));
        trackUrlLabel->clear();
        trackUrlLabel->setToolTip(QString());
        window->setWindowTitle(QStringLiteral("WinAmp# %1 — MVP audio")
                                   .arg(QApplication::applicationVersion()));
        return;
    }

    trackTitleLabel->setText(track->title);
    QStringList details;
    if (!track->artist.isEmpty()) {
        details << track->artist;
    }
    if (!track->album.isEmpty()) {
        details << track->album;
    }
    if (track->sampleRate > 0) {
        details << QStringLiteral("%1 Hz").arg(track->sampleRate);
    }
    if (track->channels == 1) {
        details << QStringLiteral("Mono");
    } else if (track->channels == 2) {
        details << QStringLiteral("Stéréo");
    } else if (track->channels > 2) {
        details << QStringLiteral("%1 canaux").arg(track->channels);
    }
    trackDetailsLabel->setText(details.join(QStringLiteral("  •  ")));
    trackUrlLabel->setText(track->filePath);
    trackUrlLabel->setToolTip(track->filePath);
    window->setWindowTitle(QStringLiteral("%1 — WinAmp#").arg(track->title));
}

void MainWindow::Impl::updateState(VlcEngine::State state)
{
    const bool hasTracks = model->count() > 0;
    const bool hasMedia = engine->hasMedia();
    const bool pauseActive = state == VlcEngine::State::Playing
                             || state == VlcEngine::State::Opening;

    previousButton->setEnabled(engine->isValid() && currentRow > 0);
    nextButton->setEnabled(engine->isValid() && currentRow + 1 < model->count());
    stopButton->setEnabled(engine->isValid() && hasMedia);
    playButton->setEnabled(engine->isValid() && (hasMedia || hasTracks));
    playButton->setText(pauseActive ? QStringLiteral("Pause") : QStringLiteral("Play"));
    removeButton->setEnabled(hasTracks);

    switch (state) {
    case VlcEngine::State::Playing:
        window->statusBar()->showMessage(QStringLiteral("Lecture en cours"));
        break;
    case VlcEngine::State::Paused:
        window->statusBar()->showMessage(QStringLiteral("Pause"));
        break;
    case VlcEngine::State::Opening:
        window->statusBar()->showMessage(QStringLiteral("Ouverture du média…"));
        break;
    case VlcEngine::State::Stopped:
        window->statusBar()->showMessage(QStringLiteral("Arrêté"));
        break;
    case VlcEngine::State::Ended:
        window->statusBar()->showMessage(QStringLiteral("Fin du titre"));
        break;
    case VlcEngine::State::Error:
        window->statusBar()->showMessage(QStringLiteral("Erreur de lecture"), 10000);
        break;
    case VlcEngine::State::Idle:
        break;
    }
}

void MainWindow::Impl::pollPosition()
{
    if (!engine->hasMedia()) {
        pendingSeekMs = -1;
        pendingSeekValue = -1;
        timeLabel->setText(QStringLiteral("00:00 / --:--"));
        QSignalBlocker blocker(seekSlider);
        seekSlider->setValue(0);
        return;
    }

    if (pendingSeekMs >= 0) {
        const qint64 currentTime = engine->timeMs();
        if (qAbs(currentTime - pendingSeekMs) <= 750 || seekElapsed.elapsed() >= 2000) {
            pendingSeekMs = -1;
        } else {
            // Le seek est asynchrone : ne pas réafficher l'ancienne position
            // avant que libVLC ait atteint la position demandée.
            return;
        }
    }

    qint64 duration = engine->durationMs();
    if (duration <= 0) {
        const auto track = model->trackAt(currentRow);
        if (track) {
            duration = track->durationMs;
        }
    }
    if (pendingSeekValue >= 0) {
        if (duration > 0) {
            const int value = pendingSeekValue;
            pendingSeekValue = -1;
            seekToSlider(value);
            return;
        }
        if (seekElapsed.elapsed() >= 2000) {
            pendingSeekValue = -1;
        } else {
            // La durée n'est pas encore connue : conserver le clic en attente.
            return;
        }
    }

    const qint64 time = std::max<qint64>(0, engine->timeMs());
    timeLabel->setText(QStringLiteral("%1 / %2").arg(elapsedTime(time), durationTime(duration)));

    if (duration > 0 && !seekSlider->isSliderDown()) {
        const int sliderValue = static_cast<int>(std::clamp<double>(
            static_cast<double>(time) * 1000.0 / static_cast<double>(duration), 0.0, 1000.0));
        QSignalBlocker blocker(seekSlider);
        seekSlider->setValue(sliderValue);
    }
}

void MainWindow::Impl::seekToSlider(int value)
{
    qint64 duration = engine->durationMs();
    if (duration <= 0) {
        const auto track = model->trackAt(currentRow);
        if (track) {
            duration = track->durationMs;
        }
    }
    if (!engine->hasMedia()) {
        return;
    }
    if (duration <= 0) {
        pendingSeekMs = -1;
        pendingSeekValue = value;
        seekElapsed.start();
        return;
    }
    pendingSeekValue = -1;

    const double position = std::clamp(value / 1000.0, 0.0, 1.0);
    const qint64 time = static_cast<qint64>(position * static_cast<double>(duration));
    pendingSeekMs = time;
    seekElapsed.start();
    engine->setPosition(position);
    timeLabel->setText(QStringLiteral("%1 / %2").arg(elapsedTime(time), durationTime(duration)));
}

void MainWindow::Impl::applyEqualizer()
{
    engine->setPreamp(preampSlider->value());
    for (int index = 0; index < bandSliders.size(); ++index) {
        engine->setBandGain(index, bandSliders[index]->value());
    }
    engine->setEqualizerEnabled(equalizerCheckBox->isChecked());
}

void MainWindow::Impl::applyPreset(int index)
{
    static const QVector<QVector<int>> presets = {
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {5, 4, 3, 1, -1, -1, 1, 3, 4, 4},
        {-1, -1, 0, 2, 4, 4, 2, 0, -1, -1},
        {4, 3, 2, 1, -1, -1, 0, 1, 2, 3},
        {4, 3, 2, 1, -1, -1, 0, 2, 3, 4},
        {-2, -1, 0, 2, 4, 4, 3, 1, 0, -1},
        {2, 1, 0, 1, 2, 1, 0, -1, -1, -2},   // Headphones
        {3, 2, 1, 0, -2, -2, 0, 2, 3, 3},    // Hall
        {1, 0, -1, 0, 2, 3, 4, 4, 3, 2},     // Live
        {6, 5, 3, 0, -2, -1, 1, 3, 5, 6},    // Techno
    };
    if (index <= 0 || index > presets.size()) {
        return;
    }

    const QVector<int> &values = presets[index - 1];
    for (int band = 0; band < bandSliders.size() && band < values.size(); ++band) {
        QSignalBlocker blocker(bandSliders[band]);
        bandSliders[band]->setValue(values[band]);
        bandValueLabels[band]->setText(QString::number(values[band]));
    }
    applyEqualizer();
}

void MainWindow::Impl::markCustomPreset()
{
    if (presetComboBox->currentIndex() != 0) {
        QSignalBlocker blocker(presetComboBox);
        presetComboBox->setCurrentIndex(0);
    }
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , impl(std::make_unique<Impl>(this))
{
}

MainWindow::~MainWindow()
{
    impl->shutdown();
}
