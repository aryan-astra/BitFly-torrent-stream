#include "ReleaseHistory.h"
#include "ThumbnailArt.h"
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontInfo>
#include <QGuiApplication>
#include <QImage>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariantMap>
#include <QWheelEvent>
#include <algorithm>
#include <cstdio>
#include <functional>

class MockApp final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList sessions MEMBER m_sessions NOTIFY changed)
    Q_PROPERTY(QVariantList savedStreams MEMBER m_savedStreams NOTIFY savedStreamsChanged)
    Q_PROPERTY(QVariantList queue MEMBER m_queue NOTIFY changed)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
    Q_PROPERTY(QString notice MEMBER m_notice NOTIFY changed)
    Q_PROPERTY(QString vlcPath MEMBER m_vlcPath NOTIFY changed)
    Q_PROPERTY(QString playerPath MEMBER m_vlcPath NOTIFY changed)
    Q_PROPERTY(QString playerName READ playerName NOTIFY changed)
    Q_PROPERTY(bool reducedMotion MEMBER m_reducedMotion NOTIFY changed)
    Q_PROPERTY(bool generatePreviews MEMBER m_generatePreviews NOTIFY changed)
    Q_PROPERTY(bool storageSaver MEMBER storageSaver NOTIFY changed)
    Q_PROPERTY(bool autoSubtitles MEMBER autoSubtitles NOTIFY subtitlesChanged)
    Q_PROPERTY(QString subtitleLanguage MEMBER subtitleLanguage NOTIFY subtitlesChanged)
    Q_PROPERTY(bool subtitleBusy MEMBER subtitleBusy NOTIFY subtitlesChanged)
    Q_PROPERTY(QString subtitleMessage MEMBER subtitleMessage NOTIFY subtitlesChanged)
    Q_PROPERTY(QVariantList subtitleResults MEMBER subtitleResults NOTIFY subtitlesChanged)
    Q_PROPERTY(int downloadLimitKiB MEMBER m_downloadLimitKiB NOTIFY changed)
    Q_PROPERTY(bool dhtEnabled MEMBER m_dhtEnabled NOTIFY changed)
    Q_PROPERTY(bool localDiscoveryEnabled MEMBER m_localDiscoveryEnabled NOTIFY changed)
    Q_PROPERTY(bool portMappingEnabled MEMBER m_portMappingEnabled NOTIFY changed)
    Q_PROPERTY(QString searchFeed MEMBER m_searchFeed NOTIFY changed)
    Q_PROPERTY(bool searchKeySaved MEMBER m_searchKeySaved NOTIFY changed)
    Q_PROPERTY(QVariantList searchResults MEMBER m_searchResults NOTIFY changed)
    Q_PROPERTY(bool searchBusy MEMBER m_searchBusy NOTIFY changed)
    Q_PROPERTY(QString searchMessage MEMBER m_searchMessage NOTIFY changed)
    Q_PROPERTY(QString updateMode MEMBER m_updateMode NOTIFY changed)
    Q_PROPERTY(bool updateBusy MEMBER m_updateBusy NOTIFY changed)
    Q_PROPERTY(double updateProgress MEMBER m_updateProgress NOTIFY changed)
    Q_PROPERTY(bool updateReady MEMBER m_updateReady NOTIFY changed)
    Q_PROPERTY(QString availableVersion MEMBER m_availableVersion NOTIFY changed)
    Q_PROPERTY(bool cloudflareEnabled MEMBER m_cloudflareEnabled NOTIFY changed)
    Q_PROPERTY(bool cloudflareInstalled MEMBER m_cloudflareInstalled NOTIFY changed)
    Q_PROPERTY(bool cloudflareBusy MEMBER m_cloudflareBusy NOTIFY changed)
    Q_PROPERTY(QString cloudflareStatus MEMBER m_cloudflareStatus NOTIFY changed)
    Q_PROPERTY(QString cachePath MEMBER m_cachePath NOTIFY changed)
    Q_PROPERTY(qint64 cacheBytes MEMBER m_cacheBytes NOTIFY changed)
    Q_PROPERTY(int seedMinutes MEMBER m_seedMinutes WRITE setSeedMinutes NOTIFY changed)
    Q_PROPERTY(int connectionLimit MEMBER m_connectionLimit WRITE setConnectionLimit NOTIFY changed)
    Q_PROPERTY(int uploadLimitKiB MEMBER m_uploadLimitKiB WRITE setUploadLimitKiB NOTIFY changed)
    Q_PROPERTY(int streamAheadMiB MEMBER m_streamAheadMiB WRITE setStreamAheadMiB NOTIFY changed)
    Q_PROPERTY(bool advanced MEMBER m_advanced WRITE setAdvanced NOTIFY changed)
    Q_PROPERTY(QString updateMessage MEMBER m_updateMessage NOTIFY changed)
    Q_PROPERTY(QUrl releaseUrl MEMBER m_releaseUrl NOTIFY changed)
  public:
    explicit MockApp(QString scenario) {
        m_error.clear();
        m_cacheBytes = 6LL * 1024 * 1024 * 1024;
        m_vlcPath = "C:/Program Files/VideoLAN/VLC/vlc.exe";
        m_cachePath = "C:/Users/Tester/AppData/Local/BitFly/cache";
        m_updateMessage = "You're up to date.";
        m_releaseUrl = QUrl("https://github.com/aryan-astra/BitFly-torrent-stream/releases");
        m_advanced = true;
        if (scenario == "search") {
            m_searchFeed = "http://127.0.0.1:9117/api/v2.0/indexers/all/results/torznab";
            m_searchKeySaved = true;
            m_searchMessage = "2 results from your configured indexers.";
            m_searchResults = {QVariantMap{{"title", "Big Buck Bunny — Blender Open Movie"},
                                           {"size", 734003200LL},
                                           {"seeders", 42},
                                           {"provider", "Local test indexer"}},
                               QVariantMap{{"title", "Sintel — Blender Open Movie"},
                                           {"size", 1073741824LL},
                                           {"seeders", 17},
                                           {"provider", "Local test indexer"}}};
            return;
        }
        if (scenario == "empty" || scenario == "files")
            return;
        if (scenario == "shelf" || scenario == "large-library" || scenario == "cover-shapes") {
            const QString titles[] = {"The Quiet Orbit", "Deep Field",          "Aperture",
                                      "Night Signals",   "Long Way Around",     "Paper Planets",
                                      "Static Bloom",    "The Last Projection", "Meridian",
                                      "Slow Light",      "Field Notes",         "After the Rain"};
            const QString dir = QDir(QDir::tempPath()).filePath("bitfly-qml-smoke-covers");
            const int count = scenario == "large-library" ? 1000 : 12;
            for (int i = 0; i < count; ++i) {
                const QString title = titles[i % 12];
                const QString id = QString("shelf-%1").arg(i + 1);
                const QString path = QDir(dir).filePath(QString("shelf-art-%1.png").arg(i % 12));
                if (i < 12) {
                    QImage poster(256, 384, QImage::Format_RGB32);
                    poster.fill(QColor::fromHsl((i * 47 + 200) % 360, 90, 84));
                    QDir().mkpath(dir);
                    bitfly::writeArtworkImage(path, poster);
                    if (scenario == "cover-shapes" && i % 3 == 0)
                        QImage(path).scaled(384, 216, Qt::IgnoreAspectRatio).save(path);
                }
                m_savedStreams.append(
                    QVariantMap{{"id", id},
                                {"name", title},
                                {"fileName", i % 2 ? "Episode 01.mkv" : "Feature.mp4"},
                                {"total", qint64(420 + i * 137) * 1024 * 1024},
                                {"available", i % 2 == 0},
                                {"hasFrame", i % 3 == 0},
                                {"thumbnailKind", i % 3 == 0 ? "frame" : "poster"},
                                {"artworkMode", i % 3 == 0 ? "frame" : "cover"},
                                {"thumbnail", QUrl::fromLocalFile(path).toString()}});
            }
            return;
        }

        m_error = "Tracker connection timed out. BitFly will keep trying.";
        const QVariantList media = {
            QVariantMap{{"index", 0},
                        {"name", "Episode 04 - A Long Documentary Title (1080p WEB-DL).mkv"},
                        {"size", 2LL * 1024 * 1024 * 1024},
                        {"playable", true}},
            QVariantMap{{"index", 1},
                        {"name", "Episode 04.en.srt"},
                        {"size", 82LL * 1024},
                        {"playable", false}},
            QVariantMap{{"index", 2},
                        {"name", "Bonus Feature.mp4"},
                        {"size", 640LL * 1024 * 1024},
                        {"playable", true}}};
        m_sessions = {QVariantMap{{"id", "session-1"},
                                  {"previewStatus", "Generating video preview…"},
                                  {"name", "A Very Long Torrent Release Name That Should Be "
                                           "Ellipsized Without Pushing Controls.mkv"},
                                  {"state", "Downloading"},
                                  {"progress", 0.47},
                                  {"rate", 7.8 * 1024 * 1024},
                                  {"peers", 31},
                                  {"downloaded", 1006632960LL},
                                  {"total", 2147483648LL},
                                  {"buffer", 0.32},
                                  {"error", ""},
                                  {"files", media},
                                  {"selected", 0},
                                  {"thumbnail", ""}},
                      QVariantMap{{"id", "session-2"},
                                  {"name", "Another sample torrent"},
                                  {"state", "Paused"},
                                  {"progress", 0.82},
                                  {"rate", 0.0},
                                  {"peers", 14},
                                  {"downloaded", 1761607680LL},
                                  {"total", 2147483648LL},
                                  {"buffer", 0.71},
                                  {"error", ""},
                                  {"files", media},
                                  {"selected", 2},
                                  {"thumbnail", ""}}};
        for (int i = 0; i < 12; ++i) {
            m_queue.append(QVariantMap{
                {"id", "session-1"},
                {"fileIndex", i % 2 ? 2 : 0},
                {"name", QString("Queued title %1 with a long descriptive name").arg(i + 1)},
                {"fileName", i % 2 ? "Bonus Feature.mp4" : "Episode 04.mkv"}});
        }
        m_savedStreams = {QVariantMap{{"id", "library-1"},
                                      {"name", "Saved science documentary"},
                                      {"fileName", "Documentary.mkv"},
                                      {"total", 3221225472LL},
                                      {"thumbnail", ""}},
                          QVariantMap{{"id", "library-2"},
                                      {"name", "Saved animation collection"},
                                      {"fileName", "Animation.mp4"},
                                      {"total", 734003200LL},
                                      {"thumbnail", ""}}};
    }

    QStringList opened;
    bool storageSaver = false, autoSubtitles = false, subtitleBusy = false;
    QString subtitleLanguage = "en", subtitleMessage, chosenSubtitle, lastCue;
    QVariantList subtitleResults;
    Q_INVOKABLE void play(const QString& cue) {
        lastCue = cue;
    }
    Q_INVOKABLE QString subtitleName(const QString&, int) const {
        return chosenSubtitle;
    }
    Q_INVOKABLE void cancelSubtitleSearch() {
        subtitleResults.clear();
        emit subtitlesChanged();
    }
    QList<bool> gallerySteps;
    int waveMs = 0, reveals = 0;
    bool toDark = false;
    Q_INVOKABLE void step(bool forward) {
        gallerySteps.append(forward);
    }
    Q_INVOKABLE void stop() {}
    Q_INVOKABLE void playReveal(bool dark, int duration) {
        ++reveals;
        toDark = dark;
        waveMs = duration;
    }
    Q_INVOKABLE void openInput(const QString& value) {
        opened.append(value);
    }
    Q_INVOKABLE void openTorrent(const QUrl&) {}
    QString playedId;
    int playedFile = -1;
    int playedQueueIndex = -1;
    bool rejectSelection = false, playSelection = false;
    QVariantList chosenFiles;
    Q_INVOKABLE bool submitFiles(const QString& id, const QVariantList& indices, bool playNow) {
        if (rejectSelection) {
            m_error = "This file is already queued.";
            emit changed();
            return false;
        }
        playedId = id;
        chosenFiles = indices;
        playSelection = playNow;
        return true;
    }
    Q_INVOKABLE void play(const QString& id, int index) {
        playedId = id;
        playedFile = index;
    }
    Q_INVOKABLE void playQueued(int index) {
        playedQueueIndex = index;
    }
    Q_INVOKABLE void enqueue(const QString&, int) {}
    Q_INVOKABLE void moveQueue(int, int) {}
    Q_INVOKABLE void removeQueue(int) {}
    Q_INVOKABLE void pause(const QString&, bool) {}
    QString removedSession, removedEntry, artworkId, artworkMode;
    bool deletedData = false, checkedCloudflare = false;
    Q_INVOKABLE void remove(const QString& id, bool deleteData) {
        removedSession = id;
        deletedData = deleteData;
    }
    QStringList finishedActions;
    Q_INVOKABLE void finishSession(const QString& id, const QString& action) {
        finishedActions.append(id + ":" + action);
    }
    Q_INVOKABLE void refreshSessions() {
        if (!m_sessions.isEmpty()) {
            QVariantMap first = m_sessions.first().toMap();
            first.insert("progress", 0.56);
            m_sessions[0] = first;
            emit changed();
        }
    }
    QString playerName() const {
        return "VLC";
    }
    QString lastSearch;
    Q_INVOKABLE QVariantList installedPlayers() const {
        return {QVariantMap{{"name", "VLC"},
                            {"path", m_vlcPath},
                            {"url", QUrl::fromLocalFile(m_vlcPath)},
                            {"current", true}}};
    }
    Q_INVOKABLE void setPlayerPath(const QUrl& file) {
        selectedPlayer = file;
    }
    QUrl selectedPlayer;
    Q_INVOKABLE void refreshPreview(const QString&) {}
    Q_INVOKABLE void setArtworkMode(const QString& id, const QString& mode) {
        artworkId = id;
        artworkMode = mode;
    }
    Q_INVOKABLE void resetLibraryArtwork(const QString&) {}
    Q_INVOKABLE bool setLibraryArtwork(const QString&, const QUrl&) {
        return true;
    }
    Q_INVOKABLE bool configureSearch(const QString& feed, const QString& key) {
        m_searchFeed = feed;
        if (!key.isEmpty())
            m_searchKeySaved = true;
        emit changed();
        return true;
    }
    Q_INVOKABLE void forgetSearch() {
        m_searchFeed.clear();
        m_searchKeySaved = false;
        m_searchResults.clear();
        emit changed();
    }
    Q_INVOKABLE void search(const QString& query) {
        lastSearch = query;
    }
    Q_INVOKABLE void cancelSearch() {}
    Q_INVOKABLE void openSearchResult(int index) {
        if (index == 1) {
            emit searchResultReady(); // A direct magnet resolves during the click.
        } else if (index == 0) {
            m_searchBusy = true;
            m_searchMessage = "Fetching torrent metadata…";
            emit changed();
        }
    }
    void finishMetadata(const QString& error = {}) {
        m_searchBusy = false;
        m_searchMessage = error.isEmpty() ? QStringLiteral("Torrent ready.") : error;
        if (error.isEmpty())
            emit searchResultReady();
        emit changed();
    }
    Q_INVOKABLE void downloadUpdate() {}
    Q_INVOKABLE void installUpdate() {}
    Q_INVOKABLE void refreshCloudflare() {
        checkedCloudflare = true;
    }
    Q_INVOKABLE void connectCloudflare() {}
    Q_INVOKABLE void disconnectCloudflare() {}
    Q_INVOKABLE void setCloudflareMode(const QString&) {}
    Q_INVOKABLE void openCloudflareDownload() {}
    Q_INVOKABLE void openCloudflareClient() {}
    Q_INVOKABLE void loadFirstThumbnail(bool landscape = false) {
        if (m_sessions.isEmpty())
            return;
        const QString path = QDir(QDir::tempPath())
                                 .filePath(landscape ? "bitfly-qml-smoke-covers/landscape.png"
                                                     : "bitfly-qml-smoke-covers/morph.png");
        QImage cover(384, 384, QImage::Format_RGB32);
        cover.fill(QColor("#294966"));
        QDir().mkpath(QFileInfo(path).absolutePath());
        bitfly::writeArtworkImage(path, cover);
        if (landscape)
            QImage(path).scaled(384, 216, Qt::IgnoreAspectRatio).save(path);
        auto first = m_sessions.first().toMap();
        auto url = QUrl::fromLocalFile(path);
        url.setQuery("v=123");
        first.insert("thumbnail", url.toString());
        first.insert("thumbnailKind", landscape ? "frame" : "poster");
        first.insert("artworkMode", landscape ? "frame" : "cover");
        first.insert("hasFrame", landscape);
        first.insert("previewStatus", "");
        m_sessions[0] = first;
        emit changed();
    }
    Q_INVOKABLE void setVlcPath(const QUrl&) {}
    Q_INVOKABLE void setCachePath(const QUrl&) {}
    Q_INVOKABLE void checkUpdates() {}
    Q_INVOKABLE void clearError() {
        m_error.clear();
        emit changed();
    }
    Q_INVOKABLE void clearNotice() {
        m_notice.clear();
        emit changed();
    }
    Q_INVOKABLE void relaunch(const QString& id) {
        playedId = id;
    }
    QString clearedDownload;
    Q_INVOKABLE void clearDownload(const QString& id) {
        clearedDownload = id;
    }
    Q_INVOKABLE void removeLibraryEntry(const QString& id) {
        removedEntry = id;
    }
    Q_INVOKABLE void openStorageFolder() {}
    Q_INVOKABLE void revealSession(const QString&) {}
    void setSeedMinutes(int value) {
        m_seedMinutes = value;
        emit changed();
    }
    void setConnectionLimit(int value) {
        m_connectionLimit = value;
        emit changed();
    }
    void setUploadLimitKiB(int value) {
        m_uploadLimitKiB = value;
        emit changed();
    }
    void setStreamAheadMiB(int value) {
        m_streamAheadMiB = value;
        emit changed();
    }
    void setAdvanced(bool value) {
        m_advanced = value;
        emit changed();
    }
  signals:
    void subtitlesChanged();
    void changed();
    void savedStreamsChanged();
    void searchResultReady();
    void playbackEnded(const QString& id);
    void fileSelectionRequested(const QString& id);

  private:
    QVariantList m_sessions, m_savedStreams, m_queue, m_searchResults;
    QString m_searchFeed, m_searchMessage, m_availableVersion;
    bool m_cloudflareEnabled = false;
    QString m_cloudflareStatus = "Cloudflare One Client is not installed.";
    bool m_reducedMotion = false, m_generatePreviews = true, m_dhtEnabled = true,
         m_localDiscoveryEnabled = true, m_portMappingEnabled = false;
    QString m_updateMode = "portable";
    bool m_searchKeySaved = false, m_searchBusy = false, m_updateBusy = false,
         m_updateReady = false, m_cloudflareInstalled = false, m_cloudflareBusy = false;
    int m_downloadLimitKiB = 0;
    double m_updateProgress = 0;
    QString m_error = "Tracker connection timed out. BitFly will keep trying.";
    QString m_notice;
    QString m_vlcPath, m_cachePath, m_updateMessage;
    qint64 m_cacheBytes = 0;
    int m_seedMinutes = 0;
    int m_connectionLimit = 200, m_uploadLimitKiB = 64, m_streamAheadMiB = 64;
    bool m_advanced = false;
    QUrl m_releaseUrl;
};

int main(int argc, char** argv) {
    QString scale = "1";
    QString scenario = "dense";
    QString page;
    QString output;
    bool dark = false;
    int width = 900;
    int height = 600;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg.startsWith("--scale="))
            scale = arg.mid(8);
        else if (arg.startsWith("--scenario="))
            scenario = arg.mid(11);
        else if (arg.startsWith("--page="))
            page = arg.mid(7);
        else if (arg == "--dark")
            dark = true;
        else if (arg.startsWith("--output="))
            output = arg.mid(9);
        else if (arg.startsWith("--width="))
            width = arg.mid(8).toInt();
        else if (arg.startsWith("--height="))
            height = arg.mid(9).toInt();
    }
    if (page.isEmpty())
        page = scenario == "empty" ? "Home" : "Library";
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_SCALE_FACTOR", scale.toLocal8Bit());
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    qputenv("QT_QUICK_BACKEND", "software");
    if (QFileInfo::exists("C:/Windows/Fonts/segoeui.ttf"))
        qputenv("QT_QPA_FONTDIR", "C:/Windows/Fonts");
    const auto phase = [](const char* step) {
        // Preserve the last completed step in CTest even on a native crash.
        std::fprintf(stderr, "qml_smoke: %s\n", step);
        std::fflush(stderr);
    };
    phase("initialize");
    QGuiApplication app(argc, argv);
    app.setApplicationVersion(QStringLiteral(BITFLY_VERSION));
    qInfo() << "Segoe UI available:" << QFontDatabase::families().contains("Segoe UI")
            << "default font:" << QFontInfo(app.font()).family();
    QTemporaryDir preferences;
    if (!preferences.isValid())
        return 50;
    MockApp controller(scenario);
    QStringList qmlWarnings;
    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::warnings, &engine,
                     [&qmlWarnings](const QList<QQmlError>& warnings) {
                         for (const auto& warning : warnings)
                             qmlWarnings.append(warning.toString());
                     });
    engine.rootContext()->setContextProperty("app", &controller);
    const auto history = bitfly::releaseHistory();
    if (history.size() < 3 ||
        std::none_of(history.cbegin(), history.cend(), [](const QVariant& entry) {
            return entry.toMap().value("version").toString() ==
                   QCoreApplication::applicationVersion();
        }))
        return 79;
    engine.rootContext()->setContextProperty("releaseHistory", history);
    engine.rootContext()->setContextProperty("themeChime", &controller);
    engine.rootContext()->setContextProperty("preferencesLocation",
                                             QUrl::fromLocalFile(preferences.filePath("ui.ini")));
    const auto mainUrl = QUrl::fromLocalFile(QStringLiteral(BITFLY_QML_MAIN));
    engine.load(mainUrl);
    if (engine.rootObjects().isEmpty()) {
        for (const auto& warning : qmlWarnings)
            std::fprintf(stderr, "QML warning: %s\n", qPrintable(warning));
        QQmlComponent diagnostic(&engine, mainUrl);
        for (const auto& error : diagnostic.errors())
            std::fprintf(stderr, "QML error: %s\n", qPrintable(error.toString()));
        std::fprintf(stderr, "No root objects after load; component status=%d\n",
                     int(diagnostic.status()));
        return 2;
    }
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (!window)
        return 3;
    if (window->color() != QColor("#fafafa"))
        return 78;
    if (scenario == "dense" || scenario == "large-library")
        window->setProperty("fanView", false);
    window->setWidth(width);
    window->setHeight(height);
    if (window->property("page").toString() != "Home")
        return 64;
    // The dense scenario tests the Library's live cover animation before
    // navigating to the requested capture page.
    window->setProperty("page", scenario == "empty"   ? "Home"
                                : scenario == "dense" ? "Library"
                                                      : page);
    window->show();
    QTest::qWait(350);
    const auto click = [](QObject* button) {
        return button && QMetaObject::invokeMethod(button, "click");
    };
    if (scenario == "empty") {
        auto* dock = window->findChild<QObject*>("magnetDock");
        auto* input = window->findChild<QQuickItem*>("magnetInput");
        auto paste = [&](const QString& value) {
            if (!input || !input->setProperty("text", value) ||
                !QMetaObject::invokeMethod(input, "textEdited"))
                return false;
            return QTest::qWaitFor(
                [&] {
                    return input->property("text").toString().isEmpty() ||
                           !dock->property("error").toString().isEmpty();
                },
                1500);
        };
        const QString hash(40, 'a');
        if (!dock || dock->property("expanded").toBool())
            return 72;
        QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier);
        if (!QTest::qWaitFor([&] { return dock->property("expanded").toBool(); }, 800) ||
            !paste("magnet:?xt=urn:btih:abc") || !controller.opened.isEmpty() ||
            dock->property("error").toString().isEmpty())
            return 51;
        const QString link = "magnet:?xt=urn:btih:" + hash + "&dn=something";
        if (!paste(link) || controller.opened != QStringList{link} ||
            dock->property("expanded").toBool())
            return 52;
        QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier);
        if (!QTest::qWaitFor([&] { return input->hasActiveFocus(); }, 800) || !paste(hash) ||
            controller.opened.size() != 2 ||
            controller.opened.last() != "magnet:?xt=urn:btih:" + hash)
            return 53;
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        auto* query = window->findChild<QQuickItem*>("libraryQuery");
        if (!query || !query->hasActiveFocus() || !query->setProperty("text", hash) ||
            !QMetaObject::invokeMethod(query, "textEdited"))
            return 65;
        if (!QTest::qWaitFor([&] { return dock->property("fraction").toReal() == 1; }, 1200) ||
            !click(window->findChild<QObject*>("navHome")))
            return 54;
        if (!QTest::qWaitFor(
                [&] {
                    const auto progress = dock->property("fraction").toReal();
                    return progress > 0 && progress < 1;
                },
                700))
            return 67;
        if (!QTest::qWaitFor([&] { return dock->property("fraction").toReal() == 0; }, 1300))
            return 68;
        if (controller.opened.size() != 2 || query->property("text").toString() != hash ||
            !input->property("text").toString().isEmpty())
            return 66;
        query->setProperty("text", "");
    }
    if (dark) {
        auto* reveal = window->findChild<QObject*>("themeReveal");
        auto* toggle = window->findChild<QObject*>("themeButton");
        if (!reveal || !click(toggle) ||
            !QTest::qWaitFor(
                [&] {
                    return !reveal->property("busy").toBool() &&
                           toggle->property("iconName").toString() == "sun";
                },
                4000))
            return 55;
        if (window->color() != QColor("#101010"))
            return 75;
        if (controller.reveals != 1 || !controller.toDark ||
            controller.waveMs != reveal->property("durationMs").toInt() || controller.waveMs <= 0 ||
            controller.waveMs > 2000)
            return 73;
        if (scenario == "empty") {
            if (!click(toggle) ||
                !QTest::qWaitFor(
                    [&] {
                        return !reveal->property("busy").toBool() &&
                               window->color() == QColor("#fafafa");
                    },
                    3500) ||
                controller.toDark || controller.reveals != 2)
                return 95;
            controller.setProperty("reducedMotion", true);
            controller.lastCue.clear();
            if (!click(toggle) || reveal->property("busy").toBool() || controller.reveals != 2 ||
                controller.lastCue != "dark" || window->color() != QColor("#101010"))
                return 96;
            controller.setProperty("reducedMotion", false);
            if (!click(toggle) ||
                !QTest::qWaitFor([&] { return reveal->property("progress").toReal() > 0.15; },
                                 1000) ||
                !click(toggle) || controller.reveals != 4 || !controller.toDark ||
                controller.waveMs <= 0 ||
                controller.waveMs >= reveal->property("durationMs").toInt() ||
                !QTest::qWaitFor([&] { return !reveal->property("busy").toBool(); }, 1500) ||
                window->color() != QColor("#101010"))
                return 125;
        }
    }
    if (scenario == "dense") {
        phase("library and subtitles");
        window->setProperty("page", "Library");
        QTest::qWait(75);
        QObject* repeater = window->findChild<QObject*>("sessionRepeater");
        const auto firstCard = [repeater]() -> QQuickItem* {
            QQuickItem* item = nullptr;
            if (repeater)
                QMetaObject::invokeMethod(repeater, "itemAt", Qt::DirectConnection,
                                          Q_RETURN_ARG(QQuickItem*, item), Q_ARG(int, 0));
            return item;
        };
        QPointer<QQuickItem> card = firstCard();
        QObject* choose = card ? card->findChild<QObject*>("changeFiles_session-1") : nullptr;
        if (!card || !choose) {
            QObject* model = window->findChild<QObject*>("activeSessions");
            QObject* shelf = window->findChild<QObject*>("libraryRepeater");
            std::fprintf(stderr,
                         "Regression fixture: app.sessions=%d model.count=%d repeater.count=%d "
                         "library.count=%d card=%p choose=%p\n",
                         controller.property("sessions").toList().size(),
                         model ? model->property("count").toInt() : -1,
                         repeater ? repeater->property("count").toInt() : -1,
                         shelf ? shelf->property("count").toInt() : -1,
                         static_cast<void*>(card.data()), static_cast<void*>(choose));
            for (const auto& warning : qmlWarnings)
                std::fprintf(stderr, "QML warning: %s\n", qPrintable(warning));
            return 9;
        }
        auto* viewport = window->findChild<QQuickItem*>("libraryRepeater");
        if (!viewport ||
            firstCard()->mapToScene(QPointF()).y() < viewport->mapToScene(QPointF()).y())
            return 26;
        QPointer<QObject> selected = card->findChild<QObject*>("selectedFile_session-1");
        if (!selected || !selected->property("text").toString().startsWith("Episode 04"))
            return 11;
        controller.refreshSessions();
        QCoreApplication::processEvents();
        if (!card || !selected || firstCard() != card.data())
            return 12;
        if (!selected->property("text").toString().startsWith("Episode 04"))
            return 13;
        if (!click(card->findChild<QObject*>("subtitles_session-1")))
            return 122;
        QPointer<QObject> subtitles = window->findChild<QObject*>("subtitlePicker");
        if (!subtitles ||
            !QTest::qWaitFor([&] { return subtitles->property("opened").toBool(); }, 1500) ||
            subtitles->property("fileIndex").toInt() != 0)
            return 123;
        // A progress tick may leave the picker open. A new episode must dismiss it.
        controller.refreshSessions();
        QCoreApplication::processEvents();
        if (!subtitles->property("opened").toBool())
            return 124;
        const auto saved = controller.property("sessions").toList();
        auto switched = saved;
        auto row = switched.first().toMap();
        row["selected"] = 2;
        switched.first() = row;
        controller.setProperty("sessions", switched);
        if (!QTest::qWaitFor([&] { return subtitles.isNull(); }, 1500))
            return 125;
        controller.setProperty("sessions", saved);
        QCoreApplication::processEvents();
        phase("cover changes");
        if (!card)
            return 12;
        QPointer<QObject> cover = card->findChild<QObject*>("cover_session-1");
        if (!cover || cover->property("ready").toBool() ||
            cover->property("currentCoverWidth").toDouble() > 73)
            return 15;
        controller.loadFirstThumbnail();
        if (!QTest::qWaitFor([cover] { return cover && cover->property("ready").toBool(); }, 3000))
            return 16;
        if (!QTest::qWaitFor(
                [cover] {
                    if (!cover)
                        return false;
                    const auto width = cover->property("currentCoverWidth").toDouble();
                    return width > 73 && width < cover->property("width").toDouble() - 1;
                },
                300))
            return 30;
        if (!QTest::qWaitFor(
                [&] {
                    return cover && qAbs(cover->property("currentCoverWidth").toDouble() -
                                         cover->property("width").toDouble()) <= 1;
                },
                1500))
            return 27;
        if (cover->property("currentCornerRadius").toDouble() > 13 ||
            cover->property("currentCoverWidth").toDouble() <= 73)
            return 17;
        controller.setProperty("reducedMotion", true);
        controller.loadFirstThumbnail(true);
        if (!QTest::qWaitFor(
                [cover] { return cover && cover->property("imageRatio").toDouble() > 1.7; }, 3000))
            return 28;
        QTest::qWait(30);
        if (!cover || !card ||
            qAbs(cover->property("currentCoverWidth").toDouble() -
                 cover->property("width").toDouble()) > 1 ||
            qAbs(cover->property("height").toDouble() -
                 cover->property("width").toDouble() / (384.0 / 216)) > 1)
            return 29;
        controller.setProperty("reducedMotion", false);
        QObject* shelf = window->findChild<QObject*>("libraryRepeater");
        if (!shelf || shelf->property("count").toInt() != 2) {
            std::fprintf(stderr, "Library shelf expected 2 dimmed posters, got %d\n",
                         shelf ? shelf->property("count").toInt() : -1);
            return 14;
        }
        auto* chooseCover = card->findChild<QObject*>("useCover_session-1");
        if (!chooseCover || !QMetaObject::invokeMethod(chooseCover, "trigger") ||
            controller.artworkId != "session-1" || controller.artworkMode != "cover")
            return 31;
        phase("removal prompts");
        auto* removal = window->findChild<QObject*>("removalDialog");
        const auto closed = [removal] { return removal && !removal->property("visible").toBool(); };
        const auto clickOnCard = [&](const QString& name) {
            auto* current = firstCard();
            return current && click(current->findChild<QObject*>(name));
        };
        auto* cancel = window->findChild<QObject*>("cancelRemoval");
        auto* confirm = window->findChild<QObject*>("confirmRemoval");
        auto* erase = window->findChild<QObject*>("deleteData");
        if (!clickOnCard("removeSession_session-1") || !click(erase) ||
            !erase->property("checked").toBool() || controller.lastCue != "select" ||
            !click(cancel) || !controller.removedSession.isEmpty() ||
            !QTest::qWaitFor(closed, 1500))
            return 32;
        if (!clickOnCard("removeSession_session-1") || erase->property("checked").toBool() ||
            !click(confirm) || controller.removedSession != "session-1" || controller.deletedData ||
            !QTest::qWaitFor(closed, 1500))
            return 33;

        // A player exit waits behind file selection. The next exit must not
        // retarget the first prompt's destructive action.
        phase("playback prompts");
        auto* ended = window->findChild<QObject*>("playbackEndedDialog");
        auto* title = window->findChild<QQuickItem*>("finishedTorrent");
        if (!ended || !title || saved.size() < 2 || !clickOnCard("changeFiles_session-1") ||
            !QTest::qWaitFor([&] { return window->property("choosingFiles").toBool(); }, 1500))
            return 128;
        QPointer<QObject> picker = window->findChild<QObject*>("filePicker");
        if (!QTest::qWaitFor([&] { return picker && picker->property("opened").toBool(); }, 1500))
            return 128;
        emit controller.playbackEnded("session-1");
        if (ended->property("visible").toBool())
            return 129;
        const auto showing = [&](int index) {
            return ended->property("opened").toBool() && title->isVisible() &&
                   title->property("text") == saved.at(index).toMap().value("name");
        };
        if (!QMetaObject::invokeMethod(picker.data(), "close") ||
            !QTest::qWaitFor([&] { return picker.isNull() && showing(0); }, 1500))
            return 130;
        auto* seed = window->findChild<QQuickItem*>("seedFinished");
        if (!seed || seed->isVisible())
            return 140;
        controller.setSeedMinutes(15);
        if (!seed->isVisible() || !seed->isEnabled())
            return 141;
        controller.setSeedMinutes(0);
        if (seed->isVisible())
            return 140;
        emit controller.playbackEnded("removed-session");
        emit controller.playbackEnded("session-2");
        controller.refreshSessions();
        if (!showing(0) || !click(window->findChild<QObject*>("deleteFinished")) ||
            controller.finishedActions != QStringList{"session-1:delete"} ||
            !QTest::qWaitFor([&] { return showing(1); }, 1500))
            return 131;
        if (!click(window->findChild<QObject*>("keepFinished")) ||
            controller.finishedActions != QStringList{"session-1:delete", "session-2:keep"} ||
            !QTest::qWaitFor([&] { return !ended->property("visible").toBool(); }, 1500))
            return 132;
    }
    phase("navigation and preferences");
    for (const auto& [name, target] :
         {qMakePair("navHome", "Home"), qMakePair("navLibrary", "Library"),
          qMakePair("navQueue", "Queue"), qMakePair("navSearch", "Search"),
          qMakePair("navSettings", "Settings")}) {
        QObject* button = window->findChild<QObject*>(QString::fromLatin1(name));
        if (!button || !QMetaObject::invokeMethod(button, "click"))
            return 6;
        QCoreApplication::processEvents();
        if (window->property("page").toString() != QLatin1String(target))
            return 7;
    }
    auto* queueNavigation = window->findChild<QQuickItem*>("navQueue");
    if (!queueNavigation)
        return 21;
    queueNavigation->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Space);
    QCoreApplication::processEvents();
    if (window->property("page").toString() != "Queue")
        return 22;
    window->setProperty("page", "Settings");
    auto* help = window->findChild<QQuickItem*>("help_Download folder");
    auto* tooltip = help ? help->findChild<QObject*>("helpTooltip") : nullptr;
    if (!help || !tooltip)
        return 23;
    help->forceActiveFocus(Qt::TabFocusReason);
    if (!QTest::qWaitFor([tooltip] { return tooltip->property("visible").toBool(); }, 1500))
        return 24;
    queueNavigation->forceActiveFocus(Qt::TabFocusReason);
    auto* choices = window->findChild<QObject*>("playerChooser");
    if (!choices || !click(window->findChild<QObject*>("choosePlayerButton")) ||
        !QTest::qWaitFor([&] { return choices->property("opened").toBool(); }, 1000))
        return 69;
    QTest::keyClick(window, Qt::Key_Return);
    if (controller.selectedPlayer !=
        QUrl::fromLocalFile(controller.property("playerPath").toString()))
        return 70;
    auto* tabs = window->findChild<QObject*>("settingsTabs");
    controller.lastCue.clear();
    if (!window->findChild<QObject*>("donateButton") ||
        !click(window->findChild<QObject*>("storageSaverToggle")) || !controller.storageSaver ||
        controller.lastCue != "select")
        return 121;
    controller.lastCue.clear();
    if (!click(window->findChild<QObject*>("autoSubtitlesToggle")) || !controller.autoSubtitles ||
        !window->findChild<QObject*>("subtitleLanguage") || controller.lastCue != "select")
        return 121;
    auto* refresh = window->findChild<QQuickItem*>("refreshCloudflare");
    if (!tabs || !refresh || !tabs->setProperty("currentIndex", 1) || refresh->isVisible() ||
        !click(window->findChild<QObject*>("cloudflareToggle")) ||
        !QTest::qWaitFor([&] { return refresh->isVisible(); }, 800) || !click(refresh) ||
        !controller.checkedCloudflare)
        return 34;
    auto* version = window->findChild<QQuickItem*>("installedVersion");
    auto* status = window->findChild<QQuickItem*>("updateStatus");
    auto* progress = window->findChild<QQuickItem*>("updateProgress");
    if (!version || !status || !progress || !tabs->setProperty("currentIndex", 3) ||
        !QTest::qWaitFor([&] { return status->isVisible() && version->isVisible(); }, 1000) ||
        version->property("text").toString() != "Version " + app.applicationVersion() ||
        status->property("text").toString() != "Update manually" || progress->isVisible())
        return 71;
    controller.setProperty("updateMode", "store");
    if (status->property("text").toString() != "Microsoft Store manages updates." ||
        progress->isVisible())
        return 76;
    controller.setProperty("updateMode", "velopack");
    controller.setProperty("updateBusy", true);
    controller.setProperty("availableVersion", "2.0.0");
    controller.setProperty("updateProgress", 0.5);
    if (!progress->isVisible() || progress->property("indeterminate").toBool() ||
        progress->property("value").toDouble() != 0.5)
        return 77;
    controller.setProperty("updateBusy", false);
    controller.setProperty("availableVersion", "");
    controller.setProperty("updateMode", "portable");
    if (scenario == "empty" || page == "Changelog") {
        auto* toggle = window->findChild<QQuickItem*>("changelogToggle");
        auto* body = window->findChild<QQuickItem*>("changelogBody");
        auto* section = window->findChild<QQuickItem*>("updateSection");
        auto* view = section ? section->property("contentItem").value<QQuickItem*>() : nullptr;
        if (!toggle || !toggle->isVisible() || !body || body->isVisible() || !view)
            return 80;
        toggle->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Space);
        if (!QTest::qWaitFor(
                [&] {
                    return body->isVisible() && body->height() > 0 &&
                           view->property("contentHeight").toReal() > view->height();
                },
                1500))
            return 81;
        QTest::keyClick(window, Qt::Key_End);
        if (!QTest::qWaitFor([&] { return view->property("atYEnd").toBool(); }, 1500))
            return 82;
        const auto end = view->property("contentY").toReal();
        const auto point = view->mapToScene(QPointF(view->width() / 2, view->height() / 2));
        QWheelEvent wheel(point, window->mapToGlobal(point.toPoint()), {}, QPoint(0, 120),
                          Qt::NoButton, Qt::NoModifier, Qt::ScrollUpdate, false);
        QCoreApplication::sendEvent(window, &wheel);
        if (!QTest::qWaitFor([&] { return view->property("contentY").toReal() < end; }, 1200))
            return 83;
        if (!click(toggle) ||
            !QTest::qWaitFor(
                [&] { return !body->isVisible() && view->property("atYBeginning").toBool(); },
                1500))
            return 84;
        if (page == "Changelog") {
            if (!click(toggle))
                return 85;
            page = "Updates";
        }
    }
    const bool installerCapture = page == "InstallerUpdates";
    if (installerCapture)
        page = "Updates";
    tabs->setProperty("currentIndex", page == "Updates" ? 3 : 0);
    if (page == "Updates")
        page = "Settings";
    if (scenario == "large-library") {
        window->setProperty("page", "Library");
        QTest::qWait(100);
        auto* shelf = window->findChild<QObject*>("libraryRepeater");
        const std::function<int(QQuickItem*)> countCards = [&countCards](QQuickItem* item) {
            int count = item->objectName().startsWith("libraryCard_") ? 1 : 0;
            for (auto* child : item->childItems())
                count += countCards(child);
            return count;
        };
        const int instantiated = countCards(window->contentItem());
        if (!shelf || shelf->property("count").toInt() != 1000 || instantiated == 0 ||
            instantiated > 50) {
            std::fprintf(
                stderr,
                "Library virtualization: expected1000 rows and1..50 instances, got%d instances\n",
                instantiated);
            return 20;
        }
        auto* grid = qobject_cast<QQuickItem*>(shelf);
        if (!grid)
            return 56;
        auto scroll = [&](int delta) {
            const QPointF point = grid->mapToScene(QPointF(45, 140));
            QWheelEvent wheel(point, window->mapToGlobal(point.toPoint()), {}, QPoint(0, delta),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &wheel);
        };
        const auto position = [shelf] { return shelf->property("contentY").toReal(); };
        const auto start = position();
        controller.gallerySteps.clear();
        scroll(-120);
        // The tick must already be requested before the 175 ms glide runs.
        if (controller.gallerySteps != QList<bool>{true})
            return 126;
        QTest::qWait(260);
        if (qAbs(position() - start - 96) > 1) {
            qWarning() << "unexpected down step" << start << position();
            return 57;
        }
        scroll(120);
        if (controller.gallerySteps != QList<bool>{true, false})
            return 127;
        QTest::qWait(260);
        scroll(120); // Already at the top.
        QTest::qWait(260);
        if (qAbs(position() - start) > 1 || controller.gallerySteps != QList<bool>{true, false})
            return 58;
        auto* query = window->findChild<QObject*>("libraryQuery");
        auto* filter = window->findChild<QObject*>("libraryFilter");
        auto* sort = window->findChild<QObject*>("librarySort");
        if (!query || !filter || !sort)
            return 35;
        const auto matches = [shelf](int count) {
            return QTest::qWaitFor([=] { return shelf->property("count").toInt() == count; }, 1000);
        };
        controller.gallerySteps.clear();
        query->setProperty("text", "  QUiet Orbit  ");
        if (!matches(84))
            return 36;
        filter->setProperty("currentIndex", 2);
        if (!matches(0) || !click(window->findChild<QObject*>("clearLibraryFilters")) ||
            !matches(1000) || !controller.gallerySteps.isEmpty())
            return 37;
        query->setProperty("text", "Episode 01.mkv");
        if (!matches(500))
            return 38;
        query->setProperty("text", "");
        sort->setProperty("currentIndex", 2);
        const auto firstHasCard = [shelf](const QString& id) {
            auto* first = shelf->property("currentItem").value<QQuickItem*>();
            return first && first->findChild<QQuickItem*>("libraryCard_" + id);
        };
        if (!matches(1000) || !QTest::qWaitFor([&] { return firstHasCard("shelf-1000"); }, 1000))
            return 39;
        sort->setProperty("currentIndex", 0);
        if (!QTest::qWaitFor([&] { return firstHasCard("shelf-1"); }, 1000))
            return 40;
        auto* first = shelf->property("currentItem").value<QQuickItem*>();
        auto* removeSaved = first->findChild<QObject*>("removeSaved_shelf-1");
        if (!click(removeSaved) || !click(window->findChild<QObject*>("clearDownload")) ||
            controller.clearedDownload != "shelf-1" || !controller.removedEntry.isEmpty())
            return 42;
        QCoreApplication::processEvents();
        if (!click(removeSaved) ||
            window->property("pendingRemovalName").toString() != "The Quiet Orbit" ||
            !window->property("pendingRemovalIsLibrary").toBool() ||
            !click(window->findChild<QObject*>("confirmRemoval")) ||
            controller.removedEntry != "shelf-1")
            return 41;
    }
    if (scenario == "shelf") {
        window->setProperty("page", "Library");
        for (const auto& mode : {"title", "frame", "poster"}) {
            const auto button = QStringLiteral("artworkView_") + QLatin1String(mode);
            if (!click(window->findChild<QObject*>(button)) ||
                window->property("artworkView").toString() != QLatin1String(mode))
                return 63;
        }
        QTest::qWait(350);
        auto* fan = window->findChild<QQuickItem*>("driftShelf");
        auto* change = window->findChild<QObject*>("switchShelf");
        if (!fan || !change || fan->property("count").toInt() != 12)
            return 59;
        const auto pos = fan->mapToScene(QPointF(fan->width() / 2, fan->height() / 3));
        controller.gallerySteps.clear();
        const auto scroll = [&](int angle, int pixels = 0) {
            QWheelEvent wheel(pos, window->mapToGlobal(pos.toPoint()), QPoint(0, pixels),
                              QPoint(0, angle), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase,
                              false);
            QCoreApplication::sendEvent(window, &wheel);
            return fan->property("currentIndex").toInt();
        };
        if (scroll(-120) != 1 || scroll(-240) != 3 || scroll(60) != 3 || scroll(60) != 2 ||
            scroll(0, -65) != 3 || scroll(0, 65) != 2 ||
            controller.gallerySteps != QList<bool>{true, true, false, true, false})
            return 60;
        controller.gallerySteps.clear();
        controller.lastCue.clear();
        QTest::keyClick(window, Qt::Key_Right);
        if (!click(window->findChild<QObject*>("driftPrevious")) ||
            !click(window->findChild<QObject*>("driftNext")) ||
            !fan->setProperty("currentIndex", 0) ||
            controller.gallerySteps != QList<bool>{true, false, true} ||
            !controller.lastCue.isEmpty())
            return 74;
        if (!click(change) || window->property("fanView").toBool())
            return 61;
        QTest::qWait(100);
        if (!click(change) || !window->property("fanView").toBool())
            return 62;
    }
    if (scenario == "dense") {
        phase("search and queue");
        window->setProperty("page", "Search");
        auto* query = window->findChild<QQuickItem*>("torrentSearchInput");
        auto* results = window->findChild<QQuickItem*>("torrentSearchResults");
        auto* browser = window->findChild<QQuickItem*>("extSearchButton");
        if (!query || !results || !browser)
            return 86;
        const auto findLocal = [&](const QString& text, int count) {
            window->setProperty("page", "Search");
            query->setProperty("text", text);
            return QTest::qWaitFor(
                [&] {
                    return results->property("localCount").toInt() == count &&
                           results->property("count").toInt() == count;
                },
                1200);
        };
        const auto firstAction = [&] {
            auto* item = results->property("currentItem").value<QQuickItem*>();
            return item ? item->findChild<QQuickItem*>("localSearchPlay_0") : nullptr;
        };
        const auto actionReady = [&] {
            auto* action = firstAction();
            return action && action->isVisible() && !action->boundingRect().isEmpty();
        };
        const auto playFirst = [&] {
            return QTest::qWaitFor(actionReady, 1200) && click(firstAction()) &&
                   window->property("page").toString() == "Library";
        };
        if (!findLocal("   SAVED science  ", 1) || !playFirst() ||
            controller.playedId != "library-1")
            return 87;
        if (!findLocal("Another sample", 2) || !playFirst() || controller.playedId != "session-2" ||
            controller.playedFile != 0)
            return 88;
        // Moving the queue between press and release must never start the replacement file.
        if (!findLocal("Queued title", 2))
            return 92;
        for (bool useMouse : {false, true}) {
            if (!QTest::qWaitFor(actionReady, 1200))
                return 92;
            QPointer<QQuickItem> action = firstAction();
            auto queue = controller.property("queue").toList();
            if (!action || queue.size() < 2)
                return 92;
            const auto point = action->mapToScene(action->boundingRect().center()).toPoint();
            if (useMouse) {
                QTest::mouseMove(window, point);
                QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, point);
            } else {
                action->forceActiveFocus(Qt::TabFocusReason);
                QTest::keyPress(window, Qt::Key_Space);
            }
            // Input simulation can dispatch events that replace the list delegate.
            if (!action || action.data() != firstAction())
                return 93;
            if (!action->property("pressed").toBool()) {
                qWarning() << "Search button missed" << point << action->boundingRect() << useMouse;
                return 93;
            }
            queue.swapItemsAt(0, 1);
            controller.setProperty("queue", queue);
            if (useMouse)
                QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, point);
            else
                QTest::keyRelease(window, Qt::Key_Space);
            if (controller.playedQueueIndex != -1 ||
                window->property("page").toString() != "Search")
                return 94;
            queue.swapItemsAt(0, 1);
            controller.setProperty("queue", queue);
        }
        if (!findLocal("Queued title 2 with", 1) || !playFirst() ||
            controller.playedQueueIndex != 1)
            return 89;
        controller.setProperty("updateMode", "store");
        if (!findLocal("Episode 04.en.srt", 0) || !findLocal("Animation.mp4", 1) ||
            !query->isVisible() || browser->isVisible() || !controller.lastSearch.isEmpty())
            return 90;
        controller.setProperty("updateMode", "portable");
        query->setProperty("text", page == "Search" ? "Bonus Feature" : "");
    }
    if (scenario == "search") {
        window->setProperty("page", "Search");
        QTest::qWait(30);
        auto* query = window->findChild<QObject*>("torrentSearchInput");
        auto* button = window->findChild<QObject*>("torrentSearchButton");
        auto* secret = window->findChild<QObject*>("searchKeyInput");
        if (!query || !button || !secret || !secret->property("text").toString().isEmpty())
            return 18;
        query->setProperty("text", "  Blender  ");
        auto* results = window->findChild<QQuickItem*>("torrentSearchResults");
        if (!results || results->property("count").toInt() != 0 ||
            !controller.lastSearch.isEmpty() || !click(button) ||
            controller.lastSearch != "Blender" || results->property("count").toInt() != 2)
            return 19;
        query->setProperty("text", "another term");
        if (results->property("count").toInt() != 0 || controller.lastSearch != "Blender")
            return 91;
        query->setProperty("text", "Blender");
        auto* status = window->findChild<QQuickItem*>("torrentSearchStatus");
        const auto originalMessage = controller.property("searchMessage");
        const auto addResult = [&](int index) {
            results->setProperty("currentIndex", index);
            const auto name = QStringLiteral("indexerAdd_%1").arg(index);
            QQuickItem* add = nullptr;
            const auto ready = [&] {
                auto* item = results->property("currentItem").value<QQuickItem*>();
                add = item ? item->findChild<QQuickItem*>(name) : nullptr;
                return add && add->isVisible() && add->isEnabled();
            };
            return QTest::qWaitFor(ready, 1200) && click(add);
        };
        const auto fetching = [&] {
            return addResult(0) && controller.property("searchBusy").toBool() &&
                   window->property("page").toString() == "Search";
        };
        if (!status || !fetching())
            return 133;
        const QString failed = "The provider did not return torrent metadata.";
        controller.finishMetadata(failed);
        if (!status->isVisible() || !status->property("text").toString().contains(failed) ||
            window->property("page").toString() != "Search")
            return 134;
        if (!fetching())
            return 135;
        window->setProperty("page", "Queue");
        controller.finishMetadata();
        if (window->property("page").toString() != "Queue")
            return 136;
        window->setProperty("page", "Search");
        if (!fetching())
            return 137;
        controller.finishMetadata();
        if (window->property("page").toString() != "Library")
            return 138;
        window->setProperty("page", "Search");
        if (!addResult(1) || window->property("page").toString() != "Library")
            return 139;
        results->setProperty("currentIndex", 0);
        controller.setProperty("searchMessage", originalMessage);
    }
    if (scenario == "files") {
        window->setProperty("page", "Library");
        const auto media = [](int index, const QString& path, bool playable = true) {
            return QVariantMap{{"index", index},
                               {"name", path},
                               {"playable", playable},
                               {"size", (650LL + 7 * index) * 1024 * 1024}};
        };
        const QVariantList files = {media(4, "Orbit/Season 1/S01E10 - New Light.mkv"),
                                    media(8, "Orbit/Season 1/S01E02 - Meridian.mkv"),
                                    media(2, "Orbit/Extras/Trailer.mp4"),
                                    media(1, "Orbit/Season 1/S01E02.en.srt", false),
                                    media(3, "Orbit/Season 1/S01E01 - Departure.mkv")};
        QVariantMap row{{"id", "orbit"},
                        {"name", "Orbit · Season 1"},
                        {"state", "Choose a file"},
                        {"files", files},
                        {"selected", -1},
                        {"needsSelection", true}};
        controller.setProperty("sessions", QVariantList{row});
        emit controller.fileSelectionRequested("orbit");
        QPointer<QObject> picker;
        const auto opened = [&] {
            picker = window->findChild<QObject*>("filePicker");
            return picker && picker->property("opened").toBool();
        };
        const auto closed = [&] { return picker.isNull(); };
        if (!QTest::qWaitFor(opened, 1800))
            return 97;
        auto* list = picker->findChild<QQuickItem*>("fileList");
        auto* order = picker->findChild<QQuickItem*>("fileOrder");
        auto* add = picker->findChild<QObject*>("fileSelectAll");
        auto* submit = picker->findChild<QObject*>("filePlayNow");
        auto* queue = picker->findChild<QObject*>("fileQueue");
        auto* search = picker->findChild<QQuickItem*>("fileSearch");
        if (!list || !order || !search || !submit || !queue ||
            list->property("count").toInt() != 4 || submit->property("enabled").toBool() ||
            queue->property("enabled").toBool() || !click(add))
            return 98;
        // Select all skips the trailer, ignores the subtitle and sorts 2 before 10.
        if (!QTest::qWaitFor(
                [&] {
                    return order->property("count").toInt() == 3 &&
                           order->property("currentItem").value<QQuickItem*>();
                },
                1000))
            return 99;
        order->setProperty("currentIndex", 0);
        auto* first = order->property("currentItem").value<QQuickItem*>();
        if (!first || !click(first->findChild<QObject*>("fileDown_0")))
            return 100;
        // Search and a live update must not lose or reset the explicit order.
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        if (!QTest::qWaitFor([&] { return search->hasActiveFocus(); }, 700))
            return 101;
        search->setProperty("text", "new light");
        row["rate"] = 700;
        controller.setProperty("sessions", QVariantList{row});
        if (list->property("count").toInt() != 1 || order->property("count").toInt() != 3)
            return 102;
        controller.rejectSelection = true;
        if (!click(queue) || !opened() || picker->property("errorMessage").toString().isEmpty())
            return 103;
        controller.rejectSelection = false;
        if (!click(queue) || controller.chosenFiles != QVariantList{8, 3, 4} ||
            controller.playSelection || controller.playedId != "orbit" ||
            !QTest::qWaitFor(closed, 1300) || window->property("page").toString() != "Queue")
            return 104;
        controller.clearError();
        window->setProperty("page", "Library");
        auto* repeater = window->findChild<QObject*>("sessionRepeater");
        QQuickItem* card = nullptr;
        if (!repeater ||
            !QMetaObject::invokeMethod(repeater, "itemAt", Qt::DirectConnection,
                                       Q_RETURN_ARG(QQuickItem*, card), Q_ARG(int, 0)) ||
            !card || !click(card->findChild<QObject*>("chooseFiles_orbit")) ||
            !QTest::qWaitFor(opened, 1400))
            return 105;
        list = picker->findChild<QQuickItem*>("fileList");
        search = picker->findChild<QQuickItem*>("fileSearch");
        if (!list || !search)
            return 105;
        search->setProperty("text", "meridian");
        list->setProperty("currentIndex", 0);
        if (!QTest::qWaitFor(
                [&] {
                    auto* item = list->property("currentItem").value<QQuickItem*>();
                    return item && item->objectName() == "filePick_8";
                },
                1000))
            return 106;
        auto* match = list->property("currentItem").value<QQuickItem*>();
        if (!click(match->findChild<QObject*>("filePlay_8")) || !controller.playSelection ||
            controller.chosenFiles != QVariantList{8} || !QTest::qWaitFor(closed, 1300))
            return 107;
        emit controller.fileSelectionRequested("orbit");
        if (!QTest::qWaitFor(opened, 1400) || !click(picker->findChild<QObject*>("fileSelectAll")))
            return 108;
        if (page != "Files") {
            if (!click(picker->findChild<QObject*>("filePlayNow")) ||
                controller.chosenFiles != QVariantList{3, 8, 4} || !controller.playSelection ||
                !QTest::qWaitFor(closed, 1300))
                return 109;
            emit controller.changed();
            if (!closed())
                return 110;
        }
        page = "Library";
    }
    phase("render and grab");
    if (installerCapture)
        controller.setProperty("updateMode", "velopack");
    window->setProperty("page", page);
    QTest::qWait(500);
    if (!qmlWarnings.isEmpty()) {
        for (const auto& warning : qmlWarnings)
            qWarning().noquote() << warning;
        return 8;
    }
    const QImage image = window->grabWindow();
    if (image.isNull() || image.width() < width || image.height() < height)
        return 4;
    if (!output.isEmpty()) {
        QFileInfo info(output);
        QDir().mkpath(info.absolutePath());
        if (!image.save(output))
            return 5;
    }
    phase("teardown");
    return 0;
}

#include "qml_smoke.moc"
