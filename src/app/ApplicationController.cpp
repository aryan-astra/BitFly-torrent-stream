#include "ApplicationController.h"
#include "NetworkAssistant.h"
#include "Platform.h"
#include "PosterService.h"
#include "PreviewCapture.h"
#include "SearchService.h"
#include "SubtitleService.h"
#include "SubtitleTracks.h"
#include "ThumbnailArt.h"
#include "UpdateService.h"
#include "stream/HttpServer.h"
#include "torrent/TorrentEngine.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QProcessEnvironment>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTemporaryFile>
#include <QTimer>
#include <QUrlQuery>
#include <QUuid>
#include <algorithm>
#include <limits>
#include <utility>

namespace bitfly {
static QString dataRoot() {
    auto root = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(root);
    return root;
}

static QString magnetKey(QString input) {
    input = input.trimmed();
    if (!input.startsWith("magnet:", Qt::CaseInsensitive))
        return input;
    for (const auto& field : QUrlQuery(QUrl(input)).queryItems(QUrl::FullyDecoded))
        if (field.first.compare("xt", Qt::CaseInsensitive) == 0)
            return "xt=" + field.second.toLower();
    return input.toLower();
}

static QString displayTitle(const QVariantMap& row) {
    const QString title = row.value("name").toString().trimmed();
    return title.isEmpty() ? QStringLiteral("Fetching metadata…") : title;
}

static bool videoFile(const QString& name) {
    static const QStringList extensions = {"mp4", "mkv",  "avi", "webm", "mov", "m4v",
                                           "ts",  "m2ts", "wmv", "mpg",  "mpeg"};
    return extensions.contains(QFileInfo(name).suffix().toLower());
}

static constexpr int MaxQueueSize = 200;

// QML provides JavaScript numbers. Reject strings, booleans, overflows and fractions.
static int fileIndex(const QVariant& value) {
    return QJsonValue::fromVariant(value).toInt(-1);
}

static bool needsFrame(const QVariantMap& entry) {
    // Poster completion must not race an automatic frame capture. Keep both
    // available to the gallery without changing explicit artwork choices.
    return !entry.value("hasFrame").toBool() &&
           (entry.value("artworkMode") == "frame" ||
            (entry.value("artworkChoice") == "auto" && entry.value("hasVideo", true).toBool()));
}

static QString artworkUrl(const QString& path) {
    auto url = QUrl::fromLocalFile(path);
    url.setQuery("v=" + QString::number(QFileInfo(path).lastModified().toMSecsSinceEpoch()));
    return url.toString();
}

static void copyArtwork(QVariantMap& row, const QVariantMap& entry) {
    for (const auto* key : {"thumbnail", "thumbnailRatio", "thumbnailKind", "artworkMode",
                            "hasFrame", "hasCustomCover", "hasPoster", "coverUrl", "frameUrl"})
        row[key] = entry.value(key);
}

static QString cachedVideoPath(const QString& root, const QString& relative) {
    if (root.isEmpty() || relative.isEmpty() || QDir::isAbsolutePath(relative))
        return {};
    const QString clean = QDir::cleanPath(relative);
    if (clean == ".." || clean.startsWith("../"))
        return {};
    const QFileInfo file(QDir(root).filePath(clean));
    const QString canonicalRoot = QFileInfo(root).canonicalFilePath();
    if (canonicalRoot.isEmpty() || !file.isFile() || file.size() <= 0 ||
        !file.canonicalFilePath().startsWith(canonicalRoot + '/', Qt::CaseInsensitive))
        return {};
    return file.canonicalFilePath();
}

static bool hasCachedMedia(const QVariantMap& row) {
    const QString relative = row.value("fileName", row.value("selectedName")).toString();
    return !cachedVideoPath(row.value("savePath").toString(), relative).isEmpty();
}

static bool validLanguage(const QString& language) {
    static const QRegularExpression pattern("^[a-z]{2}$");
    return language.size() == 2 && pattern.match(language).hasMatch();
}

ApplicationController::ApplicationController(QObject* parent, QString directory,
                                             QNetworkAccessManager* posterNetwork,
                                             QNetworkAccessManager* subtitleNetwork)
    : QObject(parent),
      m_dataRoot(directory.isEmpty() ? dataRoot() : QDir(directory).absolutePath()),
      m_store(m_dataRoot + "/sessions.sqlite") {
    m_cachePath = m_store.get("cachePath", m_dataRoot + "/cache").toString();
    m_vlcPath = findVlc(m_store.get("vlcPath").toString());
    m_cloudflareEnabled = m_store.get("cloudflareEnabled", false).toBool();
    m_seedMinutes = qBound(0, m_store.get("seedMinutes", 0).toInt(), 1440);
    const int peerBudget = qBound(100, QThread::idealThreadCount() * 32, 400);
    m_connectionLimit = qBound(20, m_store.get("connectionLimit", peerBudget).toInt(), 1000);
    m_uploadLimitKiB = qBound(0, m_store.get("uploadLimitKiB", m_uploadLimitKiB).toInt(), 102400);
    m_streamAheadMiB = qBound(8, m_store.get("streamAheadMiB", m_streamAheadMiB).toInt(), 8192);
    m_storageSaver = m_store.get("storageSaver", false).toBool();
    m_advanced = m_store.get("advanced", false).toBool();
    m_playerPath = m_store.get("playerPath", m_vlcPath).toString();
    if (!validPlayer(m_playerPath))
        m_playerPath = m_vlcPath;
    m_reducedMotion = m_store.get("reducedMotion", prefersReducedMotion()).toBool();
    m_generatePreviews = m_store.get("generatePreviews", true).toBool();
    m_autoSubtitles = m_store.get("autoSubtitles", false).toBool();
    m_subtitleLanguage = m_store.get("subtitleLanguage", "en").toString();
    if (!validLanguage(m_subtitleLanguage))
        m_subtitleLanguage = "en";
    // A normal launch always fills in missing artwork. Isolated diagnostics
    // stay offline unless they explicitly supply a fixture or poster transport.
    m_onlinePosters =
        directory.isEmpty() || posterNetwork || m_store.get("onlinePosters", false).toBool();
    m_downloadLimitKiB = qBound(0, m_store.get("downloadLimitKiB", 0).toInt(), 102400);
    m_dhtEnabled = m_store.get("dhtEnabled", true).toBool();
    m_localDiscoveryEnabled = m_store.get("localDiscoveryEnabled", true).toBool();
    m_portMappingEnabled = m_store.get("portMappingEnabled", false).toBool();
    m_searchFeed = m_store.get("searchFeed").toString();
    m_protectedSearchKey = m_store.get("searchKeyProtected").toString();
    m_searchKey = unprotectSecret(QByteArray::fromBase64(m_protectedSearchKey.toLatin1()));
    m_searchUseEnvironment = m_store.get("searchUseEnvironment", true).toBool();
    if (m_searchUseEnvironment && m_searchKey.isEmpty() && !m_searchFeed.isEmpty())
        m_searchKey = qEnvironmentVariable("BITFLY_SEARCH_API_KEY");
    m_search = new SearchService(this);
    if (!m_searchFeed.isEmpty())
        m_search->configure(QUrl(m_searchFeed), m_searchKey);
    connect(m_search, &SearchService::changed, this, &ApplicationController::changed);
    connect(m_search, &SearchService::inputReady, this, &ApplicationController::openInput);
    connect(m_search, &SearchService::torrentReady, this, &ApplicationController::openTorrent);
    connect(m_search, &SearchService::inputReady, this, &ApplicationController::searchResultReady);
    connect(m_search, &SearchService::torrentReady, this,
            &ApplicationController::searchResultReady);
    m_subtitleNetwork = subtitleNetwork ? subtitleNetwork : &m_network;
    m_subtitles = new SubtitleService(*m_subtitleNetwork, m_dataRoot + "/subtitles", this);
    connect(m_subtitles, &SubtitleService::changed, this, &ApplicationController::subtitlesChanged);
    connect(m_subtitles, &SubtitleService::ready, this, [this](const QString& path) {
        if (!m_stopping && !m_subtitleId.isEmpty())
            attachSubtitle(m_subtitleId, m_subtitleIndex, path, m_subtitleRelease);
    });
    m_updates = new UpdateService(BITFLY_VERSION, this, !directory.isEmpty());
    connect(m_updates, &UpdateService::changed, this, &ApplicationController::changed);
    if (updateMode() != "store")
        m_releaseUrl = QUrl("https://github.com/aryan-astra/BitFly-torrent-stream/releases/latest");
    m_networkAssistant = new NetworkAssistant(this);
    connect(m_networkAssistant, &NetworkAssistant::changed, this, &ApplicationController::changed);
    m_posters = new PosterService(posterNetwork ? *posterNetwork : m_network, this);
    connect(m_posters, &PosterService::statusChanged, this,
            &ApplicationController::posterStatusChanged);
    connect(m_posters, &PosterService::ready, this,
            [this](const QString& id, const QByteArray& jpeg) {
                const auto entry = historyEntry(id);
                if (!m_onlinePosters || m_stopping || m_removals.value(id) == Removal::Forget ||
                    entry.isEmpty() || entry.value("hasCustomCover").toBool())
                    return;
                if (writePoster(ownedPosterPath(m_dataRoot, id), jpeg))
                    artworkReady(id, "poster");
                else
                    m_posterSaveFailed = true;
            });
    m_previews = new PreviewCapture(this);
    connect(m_previews, &PreviewCapture::ready, this,
            [this](QString id) { artworkReady(id, "captured"); });
    connect(m_previews, &PreviewCapture::started, this, [this](QString id) {
        m_previewStatus[id] = "Generating video preview…";
        emit changed();
    });
    connect(m_previews, &PreviewCapture::failed, this, [this](QString id) {
        if (m_stopping || !needsFrame(historyEntry(id))) {
            if (!m_stopping && historyEntry(id).value("artworkMode") == "frame") {
                m_previewStatus[id] = "Preview unavailable · previous frame kept";
                emit changed();
            }
            return;
        }
        const auto row = session(id);
        m_previewFailedBytes[id] = row.value("downloaded").toLongLong();
        const int count = ++m_previewFailures[id];
        m_previewRetryAfter[id] =
            QDateTime::currentMSecsSinceEpoch() + qMin(300000, 5000 * (1 << qMin(count - 1, 6)));
        m_previewStatus[id] = row.value("progress").toDouble() >= 1.0
                                  ? "Preview unavailable · use the artwork menu to retry"
                                  : "Waiting for video data · preview will retry automatically";
        emit changed();
    });

    m_storageRoots = m_store.get("storageRoots", QStringList{m_cachePath}).toStringList();
    if (!m_storageRoots.contains(m_cachePath))
        m_storageRoots.prepend(m_cachePath);
    m_history = m_store.get("history", QVariantList{}).toList();
    for (auto& value : m_history) {
        auto entry = value.toMap();
        entry["fileIndex"] = fileIndex(entry.value("fileIndex", entry.value("selected")));
        entry.remove("selected");
        ensureThumbnail(entry);
        value = entry;
    }
    connect(this, &ApplicationController::changed, this,
            &ApplicationController::refreshSavedStreams);
    m_queue = m_store.get("queue", QVariantList{}).toList();
    m_context = new QObject;
    m_context->moveToThread(&m_worker);
    connect(&m_worker, &QThread::finished, m_context, &QObject::deleteLater);
    const auto root = m_cachePath;
    const auto roots = m_storageRoots;
    const int connections = m_connectionLimit;
    const int uploadKiB = m_uploadLimitKiB;
    const int downloadKiB = m_downloadLimitKiB;
    const bool dht = m_dhtEnabled, lsd = m_localDiscoveryEnabled, mapping = m_portMappingEnabled;
    const qint64 streamAhead = qint64(m_streamAheadMiB) * 1024 * 1024;
    const bool storageSaver = m_storageSaver;
    connect(
        &m_worker, &QThread::started, m_context,
        [this, root, roots, connections, uploadKiB, downloadKiB, dht, lsd, mapping, streamAhead,
         storageSaver] {
            m_engine = new TorrentEngine(root, m_context);
            m_engine->adoptStorageRoots(roots);
            // Capacity follows the selected drive. TorrentEngine still accounts for
            // active downloads, reserves 1 GiB of free disk, and bounds RAM separately.
            m_engine->setCacheLimitBytes(std::numeric_limits<qint64>::max());
            m_engine->setNetworkLimits(connections, uploadKiB, downloadKiB);
            m_engine->setDiscovery(dht, lsd, mapping);
            m_engine->setStreamAheadBytes(streamAhead);
            m_engine->setStorageSaver(storageSaver);
            m_http = new HttpServer(m_engine, m_context);
            connect(m_engine, &TorrentEngine::verifiedDataAvailable, m_http,
                    &HttpServer::notifyDataAvailable, Qt::QueuedConnection);
            connect(m_engine, &TorrentEngine::sessionsChanged, this, [this](QVariantList value) {
                m_sessions = std::move(value);
                syncHistoryWithSessions();
                QStringList chooseFiles;
                for (auto& item : m_sessions) {
                    auto row = item.toMap();
                    const auto id = row.value("id").toString();
                    const auto saved = historyEntry(id);
                    updateRelaunch(id, row);
                    // Only new opens and explicit reopens should interrupt the user. Restored
                    // sessions remain available on their cards, including queue-only entries.
                    if (!row.value("files").toList().isEmpty() && m_awaitingMetadata.remove(id)) {
                        if (m_requested.contains(id) && m_requested.value(id) < 0) {
                            // A saved link can predate any file choice. Only the engine's
                            // single playable file can be used without an explicit index.
                            const int index = row.value("selected", -1).toInt();
                            if (index >= 0 && validPlayer(m_playerPath))
                                m_requested[id] = index;
                            else {
                                m_requested.remove(id);
                                m_notice.clear();
                                if (index >= 0)
                                    m_error = "Choose an installed media player in Settings before "
                                              "streaming.";
                                else if (!row.value("needsSelection").toBool())
                                    m_error = "This saved torrent has no playable files.";
                            }
                        }
                        if (row.value("needsSelection").toBool() && !m_requested.contains(id))
                            chooseFiles.append(id);
                    }
                    if (m_requested.value(id, -1) >= 0)
                        row["needsSelection"] = false;
                    if (m_generatePreviews && m_previewFailedBytes.contains(id) &&
                        QDateTime::currentMSecsSinceEpoch() >= m_previewRetryAfter.value(id) &&
                        row.value("downloaded").toLongLong() > m_previewFailedBytes.value(id) &&
                        !row.value("state").toString().contains("pause", Qt::CaseInsensitive) &&
                        needsFrame(saved)) {
                        m_previewFailedBytes.remove(id);
                        QTimer::singleShot(0, this, [this, id] {
                            if (m_generatePreviews && !m_stopping && !session(id).isEmpty() &&
                                needsFrame(historyEntry(id)))
                                requestPreview(id);
                        });
                    }
                    updateSessionArtwork(row, saved);
                    row["vlcRunning"] = m_players.contains(id);
                    row["torrentState"] = row.value("state");
                    if (m_players.contains(id))
                        row["state"] = "Playing";
                    else if (m_requested.contains(id) && row.value("error").toString().isEmpty())
                        row["state"] = "preparing";
                    item = row;
                }
                emit changed();
                for (const auto& id : chooseFiles)
                    if (!m_stopping && !m_removals.contains(id) && !m_requested.contains(id))
                        emit fileSelectionRequested(id);
            });
            connect(m_engine, &TorrentEngine::cacheBytesChanged, this, [this](qint64 value) {
                m_cacheBytes = value;
                emit changed();
            });
            connect(m_engine, &TorrentEngine::error, this,
                    [this](QString message) { fail(message); });
            connect(m_engine, &TorrentEngine::selectionRejected, this,
                    [this](QString id, int index) {
                        if (m_requested.value(id, -1) != index)
                            return;
                        m_pendingRelaunch.remove(id);
                        m_requested.remove(id);
                        m_notice.clear();
                        // The next engine snapshot can offer a new choice after a stale saved
                        // index.
                        m_awaitingMetadata.insert(id);
                        emit changed();
                    });
            connect(
                m_engine, &TorrentEngine::removalFinished, this,
                [this](QString id, bool, bool success) {
                    if (!m_removals.contains(id))
                        return;
                    const auto action = m_removals.take(id);
                    m_savedRefreshAt = 0;
                    if (!success) {
                        m_notice.clear();
                        fail("Could not complete removal. Your saved stream and queue were kept.");
                        return;
                    }
                    if (action == Removal::FilesOnly) {
                        setNotice("Downloaded files deleted. The saved link and artwork are still "
                                  "in your library.");
                        emit changed();
                        return;
                    }
                    for (qsizetype i = m_queue.size(); i-- > 0;)
                        if (m_queue[i].toMap().value("id").toString() == id)
                            m_queue.removeAt(i);
                    if (action == Removal::Stop) {
                        persist();
                        emit changed();
                        return;
                    }
                    m_forgotten.insert(id);
                    for (qsizetype i = m_history.size(); i-- > 0;)
                        if (m_history[i].toMap().value("id").toString() == id)
                            m_history.removeAt(i);
                    cancelPreview(id);
                    m_posters->cancel(id);
                    QFile::remove(ownedThumbnailPath(m_dataRoot, id));
                    QFile::remove(ownedFramePath(m_dataRoot, id));
                    QFile::remove(ownedPosterPath(m_dataRoot, id));
                    persist();
                    setNotice("Removed the entry, its artwork, and retained cached files.");
                    emit changed();
                });
            connect(m_engine, &TorrentEngine::sessionAdded, this,
                    [this](QString id, QString input) {
                        m_awaitingMetadata.insert(id);
                        const auto pending = m_pendingRelaunch.constFind(id);
                        if (pending == m_pendingRelaunch.cend() || pending->key != magnetKey(input))
                            return;
                        const int index = pending->fileIndex;
                        m_requested.insert(id, index);
                        if (index >= 0)
                            QMetaObject::invokeMethod(
                                m_context, [this, id, index] { m_engine->select(id, index); });
                        setNotice(index >= 0 ? "Reconnected. Buffering the selected file…"
                                             : "Reconnected. Finding a playable file…");
                        emit changed();
                    });
            connect(m_engine, &TorrentEngine::streamReady, m_context,
                    [this](QString id, QString streamId) {
                        const auto url = m_http->url(streamId);
                        const auto previewUrl = m_http->previewUrl(streamId);
                        QMetaObject::invokeMethod(this, [this, id, url, previewUrl, streamId] {
                            if (m_requested.contains(id) &&
                                streamId != id + "/" + QString::number(m_requested.value(id)))
                                return;
                            capturePreview(id, previewUrl);
                            preparePlayback(id, url);
                        });
                    });
            if (!m_http->start())
                QMetaObject::invokeMethod(
                    this, [this] { fail("Cannot open the local streaming server."); });
            m_engine->restore();
            QMetaObject::invokeMethod(this, [this] { emit workerReady(); });
        });
    m_worker.setObjectName("BitFly engine and HTTP");
    m_worker.start();
    if (directory.isEmpty()) {
        if (updateMode() == "velopack")
            QTimer::singleShot(0, this, &ApplicationController::checkUpdates);
        if (m_cloudflareEnabled)
            QTimer::singleShot(0, this, &ApplicationController::refreshCloudflare);
    }
    if (!m_store.error().isEmpty())
        fail("Cannot open session database: " + m_store.error());
    else
        persist();
    refreshSavedStreams();
}
ApplicationController::~ApplicationController() {
    m_stopping = true;
    disconnect(m_updates, nullptr, this, nullptr);
    m_search->cancel();
    m_subtitles->cancel();
    cancelAutomaticSubtitles();
    m_posters->clear();
    delete m_previews;
    m_previews = nullptr;
    persist();
    for (auto* player : m_players) {
        disconnect(player, nullptr, this, nullptr);
        player->terminate();
        if (!player->waitForFinished(1500)) {
            player->kill();
            player->waitForFinished(500);
        }
    }
    QEventLoop shutdown;
    QMetaObject::invokeMethod(m_context, [this, &shutdown, timed = m_timedSeeds.keys()] {
        connect(m_engine, &TorrentEngine::stopped, &shutdown, &QEventLoop::quit,
                Qt::QueuedConnection);
        m_http->stop();
        // Timers live on the UI thread and cannot enforce a limit after restart.
        for (const auto& id : timed)
            m_engine->pause(id, true);
        m_engine->stop();
    });
    QTimer::singleShot(4000, &shutdown, &QEventLoop::quit);
    shutdown.exec();
    m_worker.quit();
    m_worker.wait();
}
void ApplicationController::fail(QString message) {
    m_error = std::move(message);
    emit changed();
}
void ApplicationController::setNotice(QString message) {
    m_notice = std::move(message);
}
void ApplicationController::clearError() {
    m_error.clear();
    emit changed();
}
void ApplicationController::clearNotice() {
    m_notice.clear();
    emit changed();
}
void ApplicationController::persist() {
    m_savedRefreshAt = 0;
    const QList<QPair<QString, QVariant>> values = {
        {"cachePath", m_cachePath},
        {"storageRoots", m_storageRoots},
        {"vlcPath", m_vlcPath},
        {"playerPath", m_playerPath},
        {"reducedMotion", m_reducedMotion},
        {"generatePreviews", m_generatePreviews},
        {"onlinePosters", m_onlinePosters},
        {"autoSubtitles", m_autoSubtitles},
        {"subtitleLanguage", m_subtitleLanguage},
        {"downloadLimitKiB", m_downloadLimitKiB},
        {"dhtEnabled", m_dhtEnabled},
        {"localDiscoveryEnabled", m_localDiscoveryEnabled},
        {"portMappingEnabled", m_portMappingEnabled},
        {"cloudflareEnabled", m_cloudflareEnabled},
        {"seedMinutes", m_seedMinutes},
        {"connectionLimit", m_connectionLimit},
        {"uploadLimitKiB", m_uploadLimitKiB},
        {"streamAheadMiB", m_streamAheadMiB},
        {"storageSaver", m_storageSaver},
        {"advanced", m_advanced},
        {"history", m_history},
        {"queue", m_queue},
        {"searchFeed", m_searchFeed},
        {"searchUseEnvironment", m_searchUseEnvironment},
        {"searchKeyProtected", m_protectedSearchKey}};
    if (!m_store.putMany(values))
        fail("Cannot save settings: " + m_store.error());
}

void ApplicationController::refreshSavedStreams() {
    QSet<QString> active;
    for (const auto& value : m_sessions)
        active.insert(value.toMap().value("id").toString());

    // Engine progress and player status change frequently. Recheck the filesystem only
    // on library changes, active membership changes, or periodically for external deletes.
    const auto now = QDateTime::currentMSecsSinceEpoch();
    if (now < m_savedRefreshAt && m_savedActiveIds == active)
        return;
    QVariantList saved;
    for (const auto& value : m_history) {
        const auto entry = value.toMap();
        const auto id = entry.value("id").toString();
        if (id.isEmpty() || active.contains(id) || m_forgotten.contains(id))
            continue;
        QVariantMap row{{"id", id}, {"available", hasCachedMedia(entry)}, {"previewStatus", ""}};
        for (const auto* key : {"name", "fileName", "total", "opened"})
            row[key] = entry.value(key);
        copyArtwork(row, entry);
        saved.append(row);
    }
    // Preserve the history order for ties and older entries without timestamps.
    std::stable_sort(saved.begin(), saved.end(), [](const QVariant& a, const QVariant& b) {
        return a.toMap().value("opened").toString() > b.toMap().value("opened").toString();
    });
    m_savedRefreshAt = now + 10000;
    m_savedActiveIds = std::move(active);
    if (m_savedStreams != saved) {
        m_savedStreams = std::move(saved);
        emit savedStreamsChanged();
    }
}

void ApplicationController::updateSessionArtwork(QVariantMap& row, const QVariantMap& entry) const {
    copyArtwork(row, entry);
    const auto id = row.value("id").toString();
    row["previewStatus"] = m_previewStatus.value(id);
    if (m_generatePreviews && row.value("previewStatus").toString().isEmpty() &&
        needsFrame(entry) && videoFile(row.value("selectedName").toString())) {
        row["previewStatus"] =
            m_vlcPath.isEmpty() ? "Install VLC to create video previews"
            : row.value("state").toString().contains("pause", Qt::CaseInsensitive)
                ? "Preview paused"
                : "Waiting for video preview data…";
    }
}

QVariantMap ApplicationController::updatedEntry(const QVariantMap& row) {
    const auto id = row.value("id").toString();
    auto entry = historyEntry(id);
    if (entry.isEmpty()) {
        entry["id"] = id;
        entry["fileIndex"] = -1;
        // A magnet can advertise a title before we know if it contains video.
        entry["awaitingFileList"] = true;
        entry["opened"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    }
    const auto title = row.value("name").toString().trimmed().isEmpty() && entry.contains("name")
                           ? entry.value("name").toString()
                           : displayTitle(row);
    bool needsArtwork = !entry.contains("artworkMode");
    if (entry.contains("name") && entry.value("name") != title) {
        needsArtwork = true;
        m_posters->cancel(id);
        if (entry.value("hasPoster").toBool())
            QFile::remove(ownedPosterPath(m_dataRoot, id));
    }
    if (!entry.contains("hasVideo")) {
        const auto files = row.value("files").toList();
        if (!files.isEmpty()) {
            entry.remove("awaitingFileList");
            entry["hasVideo"] = std::any_of(files.cbegin(), files.cend(), [](const QVariant& file) {
                return videoFile(file.toMap().value("name").toString());
            });
            needsArtwork = true;
        }
    }
    entry["name"] = title;
    if (!row.value("magnet").toString().isEmpty())
        entry["magnet"] = row.value("magnet");
    // A restore marker or a generated magnet must not replace a user's original
    // .torrent path. It may be the only metadata source for a private swarm.
    const auto input = row.value("input").toString();
    if (input != "restore" && !input.isEmpty() &&
        (!entry.contains("input") || !input.startsWith("magnet:", Qt::CaseInsensitive)))
        entry["input"] = input;
    for (const auto* key : {"savePath", "total"})
        entry[key] = row.value(key);
    // A reconnect may publish metadata before the previous selection is restored.
    const int selected = row.value("selected", -1).toInt();
    if (selected >= 0)
        entry["fileIndex"] = selected;
    else if (row.value("needsSelection").toBool() && m_requested.value(id, -1) < 0) {
        entry["fileIndex"] = -1;
        entry.remove("fileName");
    }
    if (!row.value("selectedName").toString().isEmpty())
        entry["fileName"] = row.value("selectedName");
    if (needsArtwork)
        ensureThumbnail(entry);
    return entry;
}

void ApplicationController::syncHistoryWithSessions() {
    QVariantList merged;
    QSet<QString> seen;
    for (const auto& value : m_sessions) {
        const auto row = value.toMap();
        const auto id = row.value("id").toString();
        if (id.isEmpty() || seen.contains(id) || m_forgotten.contains(id))
            continue;
        merged.append(updatedEntry(row));
        seen.insert(id);
    }
    for (const auto& value : m_history) {
        const auto id = value.toMap().value("id").toString();
        if (id.isEmpty() || seen.contains(id) || m_forgotten.contains(id))
            continue;
        merged.append(value);
        seen.insert(id);
    }
    if (merged != m_history) {
        m_history = std::move(merged);
        persist();
    }
}

void ApplicationController::rememberPlayback(QString id) {
    if (m_forgotten.contains(id))
        return;
    auto entry = historyEntry(id);
    if (entry.isEmpty()) {
        const auto row = session(id);
        if (row.isEmpty())
            return;
        entry = updatedEntry(row);
    }
    entry["opened"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    for (int i = m_history.size() - 1; i >= 0; --i)
        if (m_history[i].toMap().value("id").toString() == id)
            m_history.removeAt(i);
    m_history.prepend(entry);
    persist();
}

void ApplicationController::ensureThumbnail(QVariantMap& entry) {
    const QString id = entry.value("id").toString();
    if (id.isEmpty())
        return;
    const QString poster = ownedPosterPath(m_dataRoot, id);
    const QString cover = ownedThumbnailPath(m_dataRoot, id);
    const QString frame = ownedFramePath(m_dataRoot, id);
    const bool legacyEntry = !entry.contains("artworkMode");
    const auto oldKind = entry.value("thumbnailKind").toString();
    if (legacyEntry && !QFileInfo::exists(cover) && !QUuid(id).isNull()) {
        const QString legacy = QDir(m_dataRoot).filePath("thumbnails/" + id + ".png");
        if (QFileInfo(legacy).isFile() && !QFileInfo(legacy).isSymLink())
            QFile::rename(legacy, cover);
    }
    // Older databases used a single file for every kind of artwork. Keep a legacy
    // frame intact until it can be moved safely into the separate frame cache.
    if (legacyEntry && oldKind == "frame" && QFileInfo::exists(cover) &&
        !QFileInfo::exists(frame) && !QFile::rename(cover, frame)) {
        entry["thumbnail"] = QUrl::fromLocalFile(cover).toString();
        return;
    }
    const bool custom =
        entry.value("hasCustomCover", oldKind == "custom").toBool() && QFileInfo(cover).isFile();
    if (!custom && (oldKind == "generated" || entry.contains("thumbTitle")))
        QFile::remove(cover);
    entry.remove("thumbTitle");
    const bool hasFrame = QFileInfo(frame).isFile();
    const bool hasPoster = QFileInfo(poster).isFile() && QImageReader(poster).size().isValid();
    // Previous versions also marked automatic VLC captures as user requests. Retain those
    // frames as fallbacks and track explicit choices separately from capture completion.
    if (!entry.contains("artworkChoice")) {
        if (entry.value("artworkMode") == "cover" && hasFrame && !hasPoster)
            entry["artworkChoice"] = "cover";
        else if (entry.value("artworkMode") == "frame" && (custom || hasPoster))
            entry["artworkChoice"] = "frame";
        else
            entry["artworkChoice"] = "auto";
    }
    entry.remove("frameRequested");
    const auto choice = entry.value("artworkChoice").toString();
    entry["artworkMode"] = choice == "auto" ? (custom || hasPoster ? "cover" : "frame") : choice;
    const bool showFrame = entry.value("artworkMode") == "frame" && hasFrame;
    entry["hasPoster"] = hasPoster;
    entry["hasCustomCover"] = custom;
    entry["hasFrame"] = hasFrame;
    entry["thumbnailKind"] = showFrame   ? "frame"
                             : custom    ? "custom"
                             : hasPoster ? "poster"
                                         : "none";
    entry["coverUrl"] = custom ? artworkUrl(cover) : hasPoster ? artworkUrl(poster) : QString{};
    entry["frameUrl"] = hasFrame ? artworkUrl(frame) : QString{};
    if (m_onlinePosters && !m_stopping && !custom && !hasPoster &&
        !entry.value("awaitingFileList").toBool() && entry.value("hasVideo", true).toBool()) {
        const auto name = entry.value("name").toString();
        const auto query = posterQuery(name);
        m_posters->enqueue(id, query);
    }
    if (!showFrame && !custom && !hasPoster) {
        entry.remove("thumbnail");
        entry.remove("thumbnailRatio");
        return;
    }
    const QFileInfo image(showFrame ? frame : custom ? cover : poster);
    entry["thumbnail"] = entry.value(showFrame ? "frameUrl" : "coverUrl");
    const auto size = QImageReader(image.filePath()).size();
    entry["thumbnailRatio"] = size.width() / double(qMax(1, size.height()));
}
QVariantMap ApplicationController::session(QString id) const {
    for (const auto& value : m_sessions)
        if (value.toMap().value("id").toString() == id)
            return value.toMap();
    return {};
}
QVariantMap ApplicationController::historyEntry(QString id) const {
    for (const auto& value : m_history)
        if (value.toMap().value("id").toString() == id)
            return value.toMap();
    return {};
}
void ApplicationController::openInput(QString input) {
    input = input.trimmed();
    if (input.isEmpty() || input.size() > 16384) {
        fail("Enter a magnet link or select a .torrent file.");
        return;
    }
    QMetaObject::invokeMethod(m_context, [this, input] { m_engine->add(input); });
}
void ApplicationController::openTorrent(QUrl url) {
    if (!url.isLocalFile()) {
        fail("Select a local .torrent file.");
        return;
    }
    openInput(url.toLocalFile());
}
bool ApplicationController::play(QString id, int index) {
    if (index < 0 && session(id).value("needsSelection").toBool()) {
        emit fileSelectionRequested(id);
        return false;
    }
    return submitFiles(id, {index}, true);
}

bool ApplicationController::submitFiles(QString id, QVariantList indices, bool playNow) {
    const auto current = session(id);
    if (m_stopping || id.isEmpty() || current.isEmpty() || m_removals.contains(id)) {
        fail("This torrent is no longer active. Reopen it before selecting files.");
        return false;
    }
    if (indices.isEmpty() || indices.size() > MaxQueueSize + int(playNow)) {
        fail("Select at least one file and keep the queue to 200 files.");
        return false;
    }
    if (playNow && !validPlayer(m_playerPath)) {
        fail("Choose an installed media player in Settings before streaming.");
        return false;
    }
    if (playNow && (m_players.contains(id) || m_requested.contains(id))) {
        fail("This torrent is already playing or preparing. Close the player or pause it first.");
        return false;
    }

    QHash<int, QString> playable;
    for (const auto& value : current.value("files").toList()) {
        const auto file = value.toMap();
        if (file.value("playable").toBool())
            playable.insert(file.value("index", -1).toInt(), file.value("name").toString());
    }
    QSet<int> selected;
    QVariantList ordered;
    for (const auto& value : indices) {
        const int index = fileIndex(value);
        if (index < 0 || !playable.contains(index) || selected.contains(index)) {
            fail("Select each playable file only once.");
            return false;
        }
        selected.insert(index);
        ordered.append(QVariantMap{{"id", id}, {"fileIndex", index}, {"name", playable[index]}});
    }

    // Play moves any already queued choices to their new position. Queue only appends,
    // so reject a conflict instead of silently changing the user's requested order.
    QVariantList remaining;
    for (const auto& value : std::as_const(m_queue)) {
        const auto entry = value.toMap();
        if (entry.value("id") != id || !selected.contains(fileIndex(entry.value("fileIndex"))))
            remaining.append(value);
        else if (!playNow) {
            fail("A selected file is already in the queue. Deselect it or move it in Queue.");
            return false;
        }
    }
    const int first = playNow ? ordered.takeFirst().toMap().value("fileIndex").toInt() : -1;
    if (remaining.size() + ordered.size() > MaxQueueSize) {
        fail("The playback queue can hold up to 200 files. Remove files or select fewer.");
        return false;
    }
    auto queue = playNow ? ordered + remaining : remaining + ordered;
    if (queue != m_queue && !m_store.put("queue", queue)) {
        fail("Cannot save the playback queue: " + m_store.error());
        return false;
    }
    m_queue = std::move(queue);
    m_error.clear();
    if (playNow) {
        m_notice.clear();
        m_timedSeeds.remove(id);
        m_requested.insert(id, first);
        QMetaObject::invokeMethod(m_context, [this, id, first] { m_engine->select(id, first); });
    } else {
        setNotice(ordered.size() == 1
                      ? "Added 1 file to the queue."
                      : QString("Added %1 files to the queue.").arg(ordered.size()));
    }
    emit changed();
    return true;
}

void ApplicationController::setAutoSubtitles(bool enabled) {
    if (m_autoSubtitles == enabled)
        return;
    m_autoSubtitles = enabled;
    if (!enabled)
        cancelAutomaticSubtitles();
    persist();
    emit subtitlesChanged();
}

void ApplicationController::setSubtitleLanguage(QString language) {
    language = language.trimmed().toLower();
    if (!validLanguage(language) || m_subtitleLanguage == language)
        return;
    m_subtitleLanguage = language;
    cancelAutomaticSubtitles();
    persist();
    emit subtitlesChanged();
}

QString ApplicationController::videoName(const QString& id, int index) const {
    if (index < 0 || m_stopping || m_removals.contains(id))
        return {};
    for (const auto& value : session(id).value("files").toList()) {
        const auto file = value.toMap();
        if (file.value("index", -1).toInt() == index && file.value("playable").toBool()) {
            const auto name = file.value("name").toString();
            return videoFile(name) ? name : QString{};
        }
    }
    return {};
}

QVariantMap ApplicationController::subtitleChoice(const QString& id, int index) const {
    const auto choices = historyEntry(id).value("subtitles").toMap();
    const auto choice = choices.value(QString::number(index)).toMap();
    // Only automatic matches are tied to a language preference. Keep explicit choices.
    return choice.value("autoLanguage", m_subtitleLanguage) == m_subtitleLanguage ? choice
                                                                                  : QVariantMap{};
}

QString ApplicationController::subtitlePath(const QString& id, int index) const {
    const auto path = subtitleChoice(id, index).value("path").toString();
    return !path.isEmpty() && validSubtitleFile(path) ? path : QString{};
}

QString ApplicationController::subtitleName(QString id, int index) const {
    if (subtitlePath(id, index).isEmpty())
        return {};
    return subtitleChoice(id, index).value("label").toString();
}

bool ApplicationController::saveSubtitleChoice(const QString& id, int index,
                                               const QVariantMap& choice) {
    if (videoName(id, index).isEmpty())
        return false;
    for (auto& item : m_history) {
        auto entry = item.toMap();
        if (entry.value("id") != id)
            continue;
        auto choices = entry.value("subtitles").toMap();
        choices[QString::number(index)] = choice;
        entry["subtitles"] = choices;
        item = entry;
        persist();
        if (!m_store.error().isEmpty())
            return false;
        if (auto* player = m_players.value(id);
            player && player->property("fileIndex").toInt() == index &&
            (choice.contains("path") || choice.contains("cleared"))) {
            // Dispatch on the next live VLC poll, even if the decoder is still opening.
            player->setProperty("subtitleCommand", choice.value("path", ""));
            player->setProperty("subtitlesChecked", true);
        }
        emit subtitlesChanged();
        return true;
    }
    return false;
}

bool ApplicationController::setSubtitle(QString id, int index, QUrl file) {
    if (m_subtitleId == id && m_subtitleIndex == index)
        cancelSubtitleSearch();
    const auto path = file.toLocalFile();
    return attachSubtitle(id, index, path, QFileInfo(path).fileName());
}

bool ApplicationController::attachSubtitle(const QString& id, int index, const QString& path,
                                           const QString& label) {
    if (!validSubtitleFile(path)) {
        m_subtitleFeedback = "Choose a readable SRT, VTT, ASS or SSA subtitle file.";
    } else if (!saveSubtitleChoice(id, index, {{"path", path}, {"label", label}})) {
        m_subtitleFeedback = "Could not save subtitles for this video.";
    } else {
        if (auto* lookup = m_autoLookups.value(id);
            lookup && lookup->property("fileIndex").toInt() == index)
            lookup->cancel();
        auto* player = m_players.value(id);
        m_subtitleFeedback = player && player->property("vlcControl").toBool() &&
                                     player->property("fileIndex").toInt() == index
                                 ? "Subtitle saved and queued for VLC."
                                 : "Subtitle saved for the next playback.";
        emit subtitlesChanged();
        return true;
    }
    emit subtitlesChanged();
    return false;
}

void ApplicationController::clearSubtitle(QString id, int index) {
    if (m_subtitleId == id && m_subtitleIndex == index)
        cancelSubtitleSearch();
    // Respect an explicit removal even if automatic fetching is enabled.
    if (saveSubtitleChoice(id, index, {{"cleared", true}}))
        m_subtitleFeedback = "Subtitle removed for this video.";
    else
        m_subtitleFeedback = "Could not remove subtitles for this video.";
    emit subtitlesChanged();
}

QVariantList ApplicationController::subtitleResults() const {
    return m_subtitleId.isEmpty() ? QVariantList{} : m_subtitles->results();
}
bool ApplicationController::subtitleBusy() const {
    return m_subtitles->busy();
}
QString ApplicationController::subtitleMessage() const {
    if (!m_subtitleFeedback.isEmpty())
        return m_subtitleFeedback;
    return m_subtitleId.isEmpty() ? QString{} : m_subtitles->message();
}

void ApplicationController::searchSubtitles(QString id, int index, QString query,
                                            QString language) {
    cancelSubtitleSearch();
    const auto name = videoName(id, index);
    language = language.isEmpty() ? m_subtitleLanguage : language.trimmed().toLower();
    if (name.isEmpty() || !validLanguage(language)) {
        m_subtitleFeedback = "Choose a video and a subtitle language.";
        emit subtitlesChanged();
        return;
    }
    m_subtitleId = id;
    m_subtitleIndex = index;
    query = query.trimmed();
    m_subtitles->search(query.isEmpty() ? QFileInfo(name).fileName() : query, language, false);
}

void ApplicationController::downloadSubtitle(QString id, int index, int resultIndex) {
    if (id != m_subtitleId || index != m_subtitleIndex || videoName(id, index).isEmpty() ||
        resultIndex < 0 || resultIndex >= subtitleResults().size() || subtitleBusy())
        return;
    m_subtitleFeedback.clear();
    const auto result = subtitleResults().at(resultIndex).toMap();
    m_subtitleRelease =
        result.value("name").toString() + " · " + result.value("language").toString().toUpper();
    m_subtitles->download(resultIndex);
}

void ApplicationController::cancelSubtitleSearch() {
    m_subtitleId.clear();
    m_subtitleIndex = -1;
    m_subtitleRelease.clear();
    m_subtitleFeedback.clear();
    m_subtitles->cancel();
    emit subtitlesChanged();
}

void ApplicationController::cancelAutomaticSubtitles() {
    for (auto* lookup : m_autoLookups.values())
        lookup->cancel();
}

bool ApplicationController::findMissingSubtitle(const QString& id, int index,
                                                const QUrl& waitingPlayer) {
    if (!m_autoSubtitles || m_autoLookups.contains(id) ||
        (m_subtitleId == id && m_subtitleIndex == index))
        return false;
    const auto name = videoName(id, index);
    const auto choice = subtitleChoice(id, index);
    const auto now = QDateTime::currentSecsSinceEpoch();
    if (name.isEmpty() || choice.value("cleared").toBool() || !subtitlePath(id, index).isEmpty() ||
        now - choice.value("checked").toLongLong() < 24 * 60 * 60)
        return false;
    // Cache misses across restarts. Explicit searches never use this cooldown.
    const auto language = m_subtitleLanguage;
    if (!saveSubtitleChoice(id, index, {{"checked", now}, {"autoLanguage", language}}))
        return false;
    auto* lookup = new SubtitleService(*m_subtitleNetwork, m_dataRoot + "/subtitles", this);
    lookup->setProperty("fileIndex", index);
    m_autoLookups.insert(id, lookup);
    connect(
        lookup, &SubtitleService::ready, this,
        [this, id, index, language, lookup](const QString& path) {
            if (m_autoSubtitles && language == m_subtitleLanguage && validSubtitleFile(path) &&
                !subtitleChoice(id, index).value("cleared").toBool() &&
                subtitlePath(id, index).isEmpty()) {
                const auto release =
                    lookup->results().value(0).toMap().value("name", "Online subtitles").toString();
                saveSubtitleChoice(id, index,
                                   {{"path", path},
                                    {"autoLanguage", language},
                                    {"label", release + " · " + language.toUpper()}});
            }
        });
    const auto resumePlayback = [this, id, index, waitingPlayer] {
        if (!waitingPlayer.isEmpty() && !m_stopping && m_requested.value(id, -1) == index) {
            m_requested.remove(id);
            launch(id, index, waitingPlayer, subtitlePath(id, index));
        }
    };
    connect(lookup, &SubtitleService::changed, this, [this, lookup, id, resumePlayback] {
        if (lookup->busy() || m_autoLookups.value(id) != lookup)
            return;
        m_autoLookups.remove(id);
        lookup->deleteLater();
        resumePlayback();
    });
    // Slow downloads may still populate the cache without holding up the player.
    if (!waitingPlayer.isEmpty())
        QTimer::singleShot(5000, lookup, resumePlayback);
    lookup->search(QFileInfo(name).fileName(), language, true);
    return true;
}

void ApplicationController::preparePlayback(QString id, QUrl url) {
    const int index = m_requested.value(id, -1);
    if (index < 0 || m_stopping || m_autoLookups.contains(id))
        return;
    QString subtitle = subtitlePath(id, index);
    const auto name = videoName(id, index);
    if (!name.isEmpty() && subtitle.isEmpty() && playerSupportsSubtitles(m_playerPath) &&
        !subtitleChoice(id, index).value("cleared").toBool()) {
        const auto video = cachedVideoPath(session(id).value("savePath").toString(), name);
        if (!video.isEmpty())
            subtitle = localSubtitlePath(video, m_subtitleLanguage);
        // VLC reports embedded tracks and accepts a new file while playing. For players
        // with launch-only subtitle support, bound the wait for an automatic match.
        if (m_autoSubtitles && subtitle.isEmpty() && !validVlc(m_playerPath) &&
            !hasEmbeddedSubtitle(video) && findMissingSubtitle(id, index, url))
            return;
    }
    m_requested.remove(id);
    launch(id, index, url, subtitle);
}

void ApplicationController::launch(QString id, int index, QUrl url, const QString& subtitle) {
    if (m_stopping || m_players.contains(id))
        return;
    if (!url.isValid() || url.scheme() != "http" || url.host() != "127.0.0.1") {
        fail("The local streaming endpoint is unavailable. Restart BitFly and try again.");
        return;
    }
    auto* process = new QProcess(this);
    m_players.insert(id, process);
    process->setProperty("fileIndex", index);
    process->setProperty("subtitlesChecked", !subtitle.isEmpty());
    // A dedicated VLC instance makes its lifetime attributable to this session.
    process->setStandardOutputFile(QProcess::nullDevice());
    process->setStandardErrorFile(QProcess::nullDevice());
    connect(process, &QProcess::errorOccurred, this,
            [this, id, process](QProcess::ProcessError value) {
                if (value == QProcess::FailedToStart) {
                    m_players.remove(id);
                    process->deleteLater();
                    fail("The media player could not start. Check its executable in Settings.");
                }
            });
    connect(
        process, &QProcess::finished, this,
        [this, id, process](int exitCode, QProcess::ExitStatus exitStatus) {
            m_players.remove(id);
            process->deleteLater();
            if (m_stopping)
                return;
            const bool failed = exitCode != 0 || exitStatus != QProcess::NormalExit;
            if (failed)
                fail("The media player stopped unexpectedly. Your cached media has been retained.");
            pause(id, true);
            // Only the last successful player exit can consume the shared queue.
            if (failed || !m_players.isEmpty() || !m_requested.isEmpty() ||
                !m_pendingRelaunch.isEmpty() || !startQueued(0))
                emit playbackEnded(id);
        });
    connect(process, &QProcess::started, this, [this, id] {
        rememberPlayback(id);
        m_notice.clear();
        emit changed();
    });
    auto environment = QProcessEnvironment::systemEnvironment();
    for (const auto& key : {"QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH", "QT_QPA_PLATFORM",
                            "QML_IMPORT_PATH", "QML2_IMPORT_PATH"})
        environment.remove(key);
    environment.insert("PATH", QFileInfo(m_playerPath).absolutePath() + ";" +
                                   qEnvironmentVariable("SystemRoot", "C:/Windows") + "/System32;" +
                                   qEnvironmentVariable("SystemRoot", "C:/Windows"));
    process->setProcessEnvironment(environment);
    const auto row = session(id);
    const QString input = row.value("magnet").toString().isEmpty() ? row.value("input").toString()
                                                                   : row.value("magnet").toString();
    const QString identity = magnetKey(input) + ":" + QString::number(index);
    const QString progressKey =
        "playback/" +
        QString::fromLatin1(
            QCryptographicHash::hash(identity.toUtf8(), QCryptographicHash::Sha256).toHex());
    const bool vlc = validVlc(m_playerPath);
    const int resume = vlc ? qBound(0, m_store.get(progressKey, 0).toInt(), 604800) : 0;
    auto arguments = playerArguments(m_playerPath, url, resume, subtitle);
    if (vlc) {
        QTcpServer reservation;
        if (reservation.listen(QHostAddress::LocalHost, 0)) {
            process->setProperty("vlcControl", true);
            const auto port = reservation.serverPort();
            const QByteArray password = QUuid::createUuid().toByteArray(QUuid::Id128);
            const auto media = arguments.takeLast();
            arguments << "--extraintf=http" << "--http-host=127.0.0.1"
                      << "--http-port=" + QString::number(port)
                      << "--http-password=" + QString::fromLatin1(password) << media;
            auto* poll = new QTimer(process);
            poll->setInterval(1000);
            connect(process, &QProcess::started, poll, qOverload<>(&QTimer::start));
            connect(process, &QProcess::finished, poll, &QTimer::stop);
            connect(
                poll, &QTimer::timeout, process,
                [this, id, index, process, poll, port, password, progressKey, resume] {
                    if (m_stopping || process->state() != QProcess::Running ||
                        poll->property("busy").toBool())
                        return;
                    poll->setProperty("busy", true);
                    QUrl endpoint("http://127.0.0.1:" + QString::number(port) +
                                  "/requests/status.json");
                    const auto command = process->property("subtitleCommand");
                    if (command.isValid() && poll->property("playing").toBool()) {
                        // VLC 3's addsubtitle expects the native path, URL-encoded once.
                        const auto path = QDir::toNativeSeparators(command.toString());
                        endpoint.setQuery(path.isEmpty() ? QString("command=subtitle_track&val=-1")
                                                         : "command=addsubtitle&val=" +
                                                               QString::fromLatin1(
                                                                   QUrl::toPercentEncoding(path)));
                        process->setProperty("subtitleCommand", {});
                    }
                    QNetworkRequest request(endpoint);
                    request.setRawHeader("Authorization", "Basic " + (":" + password).toBase64());
                    // A VLC restart or a stalled status response can leave a stale socket.
                    request.setRawHeader("Connection", "close");
                    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                                         QNetworkRequest::ManualRedirectPolicy);
                    request.setTransferTimeout(1500);
                    auto* reply = m_network.get(request);
                    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
                    connect(process, &QObject::destroyed, reply, &QNetworkReply::abort);
                    connect(reply, &QNetworkReply::finished, process,
                            [this, id, index, process, reply, poll, progressKey, resume] {
                                poll->setProperty("busy", false);
                                const bool success =
                                    reply->error() == QNetworkReply::NoError &&
                                    reply->attribute(QNetworkRequest::HttpStatusCodeAttribute)
                                            .toInt() == 200;
                                if (m_stopping || !poll->isActive())
                                    return;
                                if (!success) {
                                    poll->start(500);
                                    return;
                                }
                                const auto status =
                                    QJsonDocument::fromJson(reply->read(256 * 1024)).object();
                                const QString state = status.value("state").toString();
                                const int interval = state == "paused" ? 2000 : 1000;
                                if (poll->interval() != interval)
                                    poll->start(interval);
                                if (state != "playing" && state != "paused")
                                    return;
                                poll->setProperty("playing", true);
                                if (m_autoSubtitles &&
                                    !process->property("subtitlesChecked").toBool()) {
                                    process->setProperty("subtitlesChecked", true);
                                    if (!hasSubtitleTrack(status))
                                        findMissingSubtitle(id, index);
                                }
                                const int time = status.value("time").toInt(-1),
                                          length = status.value("length").toInt();
                                if (time < 0 || time > 604800 || (length > 0 && time > length))
                                    return;
                                // VLC briefly reports the opening position before applying
                                // --start-time. A deliberate backward seek must still stick.
                                if (!poll->property("observed").toBool() && resume > 0 &&
                                    time < qMax(1, resume - 5)) {
                                    const int samples = poll->property("earlySamples").toInt();
                                    if (samples < 2) {
                                        poll->setProperty("earlySamples", samples + 1);
                                        return;
                                    }
                                }
                                poll->setProperty("observed", true);
                                const int position =
                                    length > 0 && time >= length - qMin(15, length / 20) ? 0 : time;
                                if (poll->property("savedPosition") == position)
                                    return;
                                if (m_store.put(progressKey, position)) {
                                    poll->setProperty("savedPosition", position);
                                } else {
                                    poll->stop();
                                    fail("Could not save playback progress. Check available disk "
                                         "space.");
                                }
                            });
                });
            reservation.close();
        }
    }
    process->start(m_playerPath, arguments);
}
void ApplicationController::enqueue(QString id, int index) {
    if (!session(id).isEmpty()) {
        submitFiles(id, {index}, false);
        return;
    }
    const auto saved = historyEntry(id);
    if (saved.isEmpty() || index < 0 || m_removals.contains(id)) {
        fail("This library file is unavailable.");
        return;
    }
    if (m_queue.size() >= MaxQueueSize) {
        fail("The playback queue is full.");
        return;
    }
    const auto title = saved.value("name").toString();
    m_queue.append(QVariantMap{{"id", id}, {"fileIndex", index}, {"name", title}});
    persist();
    emit changed();
}
void ApplicationController::moveQueue(int from, int to) {
    if (from < 0 || to < 0 || from >= m_queue.size() || to >= m_queue.size())
        return;
    m_queue.move(from, to);
    persist();
    emit changed();
}
void ApplicationController::removeQueue(int index) {
    if (index < 0 || index >= m_queue.size())
        return;
    m_queue.removeAt(index);
    persist();
    emit changed();
}
void ApplicationController::playQueued(int index) {
    startQueued(index);
}
bool ApplicationController::startQueued(int index) {
    if (index < 0 || index >= m_queue.size())
        return false;
    const auto entry = m_queue[index].toMap();
    const auto id = entry.value("id").toString();
    const int file = fileIndex(entry.value("fileIndex"));
    if (file < 0) {
        fail("This queue entry has no valid file. Select a file from the torrent.");
        return false;
    }
    return requestSavedPlayback(id, file, entry);
}
void ApplicationController::pause(QString id, bool paused) {
    if (paused && m_players.contains(id)) {
        fail("Close the media player for this stream before pausing its torrent.");
        return;
    }
    m_timedSeeds.remove(id);
    if (paused) {
        m_pendingRelaunch.remove(id);
        m_requested.remove(id);
        if (auto* lookup = m_autoLookups.value(id))
            lookup->cancel();
        cancelPreview(id);
    } else if (needsFrame(historyEntry(id))) {
        m_previewFailedBytes[id] = -1;
        m_previewRetryAfter[id] = 0;
    }
    QMetaObject::invokeMethod(m_context, [this, id, paused] { m_engine->pause(id, paused); });
}
void ApplicationController::remove(QString id, bool deleteData) {
    if (m_removals.contains(id))
        return;
    if (m_players.contains(id)) {
        fail("Close the media player for this stream before removing its cached data.");
        return;
    }
    m_removals.insert(id, Removal::Stop);
    m_awaitingMetadata.remove(id);
    m_pendingRelaunch.remove(id);
    m_requested.remove(id);
    if (auto* lookup = m_autoLookups.value(id))
        lookup->cancel();
    if (m_subtitleId == id)
        cancelSubtitleSearch();
    cancelPreview(id);
    m_timedSeeds.remove(id);
    QMetaObject::invokeMethod(m_context,
                              [this, id, deleteData] { m_engine->remove(id, deleteData); });
}
void ApplicationController::finishSession(QString id, QString action) {
    if (action == "delete")
        remove(id, true);
    else if (action == "keep" || (action == "seed" && m_seedMinutes <= 0)) {
        pause(id, true);
    } else if (action == "seed") {
        pause(id, false);
        const auto generation = ++m_seedSerial;
        m_timedSeeds.insert(id, generation);
        QTimer::singleShot(m_seedMinutes * 60000, this, [this, id, generation] {
            if (m_timedSeeds.value(id) == generation && !m_players.contains(id))
                pause(id, true);
        });
    }
}
void ApplicationController::relaunch(QString id) {
    requestSavedPlayback(id, -1);
}
bool ApplicationController::requestSavedPlayback(QString id, int requestedIndex,
                                                 QVariant queuedEntry) {
    if (m_removals.contains(id)) {
        fail("Wait for removal to finish before reopening this stream.");
        return false;
    }
    const auto current = session(id);
    if (!current.isEmpty())
        return play(id,
                    requestedIndex >= 0 ? requestedIndex : current.value("selected", -1).toInt());
    const auto entry = historyEntry(id);
    if (entry.isEmpty()) {
        fail("This library entry is no longer available.");
        return false;
    }
    QString input = entry.value("magnet").toString().trimmed();
    if (input.isEmpty())
        input = entry.value("input").toString().trimmed();
    if (input.isEmpty()) {
        fail("This entry has no saved magnet link. Open the torrent again to rebuild it.");
        return false;
    }
    const int index = requestedIndex >= 0 ? requestedIndex : entry.value("fileIndex", -1).toInt();
    if (index >= 0 && !validPlayer(m_playerPath)) {
        fail("Choose an installed media player in Settings before streaming.");
        return false;
    }
    m_forgotten.remove(id);
    const QString key = magnetKey(input);
    if (m_pendingRelaunch.contains(id) ||
        std::any_of(m_pendingRelaunch.cbegin(), m_pendingRelaunch.cend(),
                    [&key](const PendingRelaunch& pending) { return pending.key == key; })) {
        setNotice("This torrent is already reconnecting…");
        emit changed();
        return false;
    }
    const QString requestToken = QUuid::createUuid().toString();
    m_pendingRelaunch.insert(id, {qMax(-1, index), key, requestToken, std::move(queuedEntry)});
    m_error.clear();
    setNotice("Reconnecting the saved stream…");
    emit changed();
    const auto original = entry.value("input").toString();
    const auto reject = [this, id, requestToken](bool timeout) {
        if (m_pendingRelaunch.value(id).token != requestToken ||
            (!timeout && m_requested.contains(id)))
            return;
        m_pendingRelaunch.remove(id);
        m_requested.remove(id);
        m_awaitingMetadata.remove(id);
        m_notice.clear();
        if (timeout || m_error.isEmpty())
            m_error =
                "BitFly could not reconnect that torrent. Check the saved magnet and try again.";
        emit changed();
    };
    QMetaObject::invokeMethod(m_context, [this, id, input, original, reject] {
        m_engine->reopen(id, input, original);
        // An accepted reopen emits sessionAdded before returning. Check on the UI
        // thread after that signal, without attributing unrelated engine errors to it.
        QMetaObject::invokeMethod(this, [reject] { reject(false); });
    });
    QTimer::singleShot(90000, this, [reject] { reject(true); });
    return true;
}

void ApplicationController::updateRelaunch(const QString& id, const QVariantMap& row) {
    auto pending = m_pendingRelaunch.find(id);
    if (m_stopping || pending == m_pendingRelaunch.end() || !m_requested.contains(id))
        return;
    const bool failed = !row.value("error").toString().isEmpty();
    // A slow magnet has a temporary warning while still fetching metadata.
    if (failed && row.value("state") != "paused")
        return;
    if (!failed &&
        (row.value("files").toList().isEmpty() ||
         (pending->fileIndex >= 0 && row.value("selected", -1).toInt() != pending->fileIndex)))
        return;
    const auto entry = pending->queuedEntry;
    m_pendingRelaunch.erase(pending);
    if (!failed) {
        // Match the original entry, since the queue can move while metadata loads.
        auto queue = m_queue;
        if (!entry.isValid() || !queue.removeOne(entry))
            return;
        if (m_store.put("queue", queue)) {
            m_queue = std::move(queue);
            return;
        }
        m_error = "Cannot save the playback queue: " + m_store.error();
    }
    m_requested.remove(id);
    m_awaitingMetadata.remove(id);
    m_notice.clear();
}

void ApplicationController::removeLibraryEntry(QString id) {
    purgeSaved(id, Removal::Forget);
}

void ApplicationController::clearDownload(QString id) {
    purgeSaved(id, Removal::FilesOnly);
}

void ApplicationController::purgeSaved(const QString& id, Removal action) {
    const auto entry = historyEntry(id);
    if (entry.isEmpty())
        return;
    if (!session(id).isEmpty()) {
        fail("Stop and remove the active session instead. Its cached files are still in use.");
        return;
    }
    if (m_players.contains(id)) {
        fail("Close the media player for this stream before deleting it from the library.");
        return;
    }
    if (m_removals.contains(id))
        return;
    m_timedSeeds.remove(id);
    m_removals.insert(id, action);
    cancelPreview(id);
    if (action == Removal::Forget)
        m_posters->cancel(id);
    QMetaObject::invokeMethod(m_context, [this, id] { m_engine->purge(id); });
    setNotice(action == Removal::FilesOnly ? "Deleting downloaded files…"
                                           : "Removing the saved entry and its retained files…");
    emit changed();
}

void ApplicationController::openStorageFolder() {
    if (!QDir().mkpath(m_cachePath)) {
        fail("Could not create the download folder.");
        return;
    }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(m_cachePath)))
        fail("Could not open the download folder.");
}

void ApplicationController::revealSession(QString id) {
    QString path;
    const auto current = session(id);
    if (!current.isEmpty())
        path = current.value("savePath").toString();
    else {
        const auto entry = historyEntry(id);
        path = entry.value("savePath").toString();
        if (path.isEmpty())
            path = entry.value("input").toString();
    }
    if (path.isEmpty())
        path = m_cachePath;
    QFileInfo info(path);
    if (!info.exists()) {
        if (!QDir().mkpath(info.isDir() || info.suffix().isEmpty() ? path : info.absolutePath())) {
            fail("Could not open the storage location for this entry.");
            return;
        }
        info = QFileInfo(path);
    }
    const QUrl folder =
        QUrl::fromLocalFile(info.isDir() ? info.absoluteFilePath() : info.absolutePath());
    if (!QDesktopServices::openUrl(folder))
        fail("Could not open this entry’s storage folder.");
}

void ApplicationController::setVlcPath(QUrl url) {
    if (!url.isLocalFile() || !validVlc(url.toLocalFile())) {
        fail("Choose the VLC installation’s vlc.exe file.");
        return;
    }
    m_vlcPath = url.toLocalFile();
    m_playerPath = m_vlcPath;
    persist();
    emit changed();
}
void ApplicationController::setCachePath(QUrl url) {
    if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isDir()) {
        fail("Choose an existing writable download folder.");
        return;
    }
    QTemporaryFile probe(QDir(url.toLocalFile()).filePath(".bitfly-write-test-XXXXXX"));
    if (!probe.open()) {
        fail("BitFly cannot write to this download folder. Choose another location.");
        return;
    }
    const QString path = QDir::cleanPath(url.toLocalFile());
    if (path == m_cachePath) {
        setNotice("New downloads already save to this folder.");
        emit changed();
        return;
    }
    QMetaObject::invokeMethod(m_context, [this, path] {
        m_engine->setStorageRoot(path);
        const QString actual = m_engine->storageRoot();
        const QString expected = QFileInfo(QDir(path).filePath("torrents")).canonicalFilePath();
        if (expected.isEmpty() || actual != expected)
            return;
        QMetaObject::invokeMethod(this, [this, actual] {
            if (m_stopping)
                return;
            m_cachePath = QFileInfo(actual).absolutePath();
            m_storageRoots.removeAll(m_cachePath);
            m_storageRoots.prepend(m_cachePath);
            persist();
            setNotice("New downloads save here. Active sessions keep their original folder. "
                      "If streaming could not initialize at startup, restart BitFly.");
            emit changed();
        });
    });
}
void ApplicationController::setSeedMinutes(int value) {
    m_seedMinutes = qBound(0, value, 1440);
    persist();
    emit changed();
}
void ApplicationController::applyNetworkSettings() {
    const int connections = m_connectionLimit, upload = m_uploadLimitKiB,
              download = m_downloadLimitKiB;
    QMetaObject::invokeMethod(m_context, [this, connections, upload, download] {
        m_engine->setNetworkLimits(connections, upload, download);
    });
    persist();
    emit changed();
}
void ApplicationController::setConnectionLimit(int value) {
    m_connectionLimit = qBound(20, value, 1000);
    applyNetworkSettings();
}
void ApplicationController::setUploadLimitKiB(int value) {
    m_uploadLimitKiB = qBound(0, value, 102400);
    applyNetworkSettings();
}
void ApplicationController::setDownloadLimitKiB(int value) {
    m_downloadLimitKiB = qBound(0, value, 102400);
    applyNetworkSettings();
}
void ApplicationController::applyDiscoverySettings() {
    const bool dht = m_dhtEnabled, lsd = m_localDiscoveryEnabled, mapping = m_portMappingEnabled;
    QMetaObject::invokeMethod(
        m_context, [this, dht, lsd, mapping] { m_engine->setDiscovery(dht, lsd, mapping); });
    persist();
    emit changed();
}
void ApplicationController::setDhtEnabled(bool value) {
    m_dhtEnabled = value;
    applyDiscoverySettings();
}
void ApplicationController::setLocalDiscoveryEnabled(bool value) {
    m_localDiscoveryEnabled = value;
    applyDiscoverySettings();
}
void ApplicationController::setPortMappingEnabled(bool value) {
    m_portMappingEnabled = value;
    applyDiscoverySettings();
}
void ApplicationController::setReducedMotion(bool value) {
    m_reducedMotion = value;
    persist();
    emit changed();
}
void ApplicationController::setGeneratePreviews(bool value) {
    m_generatePreviews = value;
    if (!value)
        for (const auto& row : m_sessions)
            cancelPreview(row.toMap().value("id").toString());
    if (value)
        for (const auto& value : m_sessions) {
            const auto row = value.toMap();
            const auto id = row.value("id").toString();
            if (row.value("selected", -1).toInt() >= 0 && needsFrame(historyEntry(id)))
                requestPreview(id);
        }
    persist();
    emit changed();
}
void ApplicationController::setOnlinePosters(bool value) {
    if (value == m_onlinePosters)
        return;
    if (value) {
        findPosters();
        return;
    }
    m_onlinePosters = false;
    m_posters->clear();
    persist();
    emit changed();
}

QString ApplicationController::posterStatus() const {
    if (!m_onlinePosters)
        return {};
    if (!posterBusy() && m_posterSaveFailed)
        return "Could not save some posters. Check available space.";
    return m_posters->status();
}

bool ApplicationController::posterBusy() const {
    return m_posters->busy();
}

void ApplicationController::findPosters() {
    if (m_stopping || posterBusy())
        return;
    m_onlinePosters = true;
    m_posterSaveFailed = false;
    m_posters->resetResults();
    for (auto& item : m_history) {
        auto entry = item.toMap();
        ensureThumbnail(entry);
        item = entry;
    }
    for (auto& item : m_sessions) {
        auto row = item.toMap();
        updateSessionArtwork(row, historyEntry(row.value("id").toString()));
        item = row;
    }
    persist();
    emit changed();
}
void ApplicationController::setStreamAheadMiB(int value) {
    m_streamAheadMiB = qBound(8, value, 8192);
    const auto bytes = qint64(m_streamAheadMiB) * 1024 * 1024;
    QMetaObject::invokeMethod(m_context, [this, bytes] { m_engine->setStreamAheadBytes(bytes); });
    persist();
    emit changed();
}
void ApplicationController::setStorageSaver(bool value) {
    if (m_storageSaver == value)
        return;
    m_storageSaver = value;
    QMetaObject::invokeMethod(m_context, [this, value] { m_engine->setStorageSaver(value); });
    persist();
    emit changed();
}
void ApplicationController::setAdvanced(bool value) {
    m_advanced = value;
    persist();
    emit changed();
}
static QString playerLabel(const QString& path) {
    const auto name = QFileInfo(path).completeBaseName();
    if (name.compare("vlc", Qt::CaseInsensitive) == 0)
        return "VLC";
    if (name.startsWith("mpc-", Qt::CaseInsensitive))
        return "Media Player Classic";
    if (name.compare("wmplayer", Qt::CaseInsensitive) == 0)
        return "Windows Media Player";
    return name.isEmpty() ? "Media player" : name;
}
QString ApplicationController::playerName() const {
    return playerLabel(m_playerPath);
}
QVariantList ApplicationController::installedPlayers() const {
    auto paths = installedPlayerPaths(m_vlcPath);
    if (validPlayer(m_playerPath) && !paths.contains(m_playerPath, Qt::CaseInsensitive))
        paths.prepend(m_playerPath);
    QVariantList players;
    for (const auto& path : paths) {
        players.append(
            QVariantMap{{"name", playerLabel(path)},
                        {"path", QDir::toNativeSeparators(path)},
                        {"url", QUrl::fromLocalFile(path)},
                        {"current", path.compare(m_playerPath, Qt::CaseInsensitive) == 0}});
    }
    return players;
}
void ApplicationController::setPlayerPath(QUrl url) {
    if (!url.isLocalFile() || !validPlayer(url.toLocalFile())) {
        fail("Choose a local media player application (.exe) that supports HTTP streams.");
        return;
    }
    m_playerPath = QFileInfo(url.toLocalFile()).absoluteFilePath();
    if (validVlc(m_playerPath))
        m_vlcPath = m_playerPath;
    persist();
    emit changed();
}
void ApplicationController::cancelPreview(const QString& id) {
    if (m_previews)
        m_previews->cancel(id);
    m_previewStatus.remove(id);
    m_previewFailedBytes.remove(id);
    m_previewRetryAfter.remove(id);
    m_previewFailures.remove(id);
}
void ApplicationController::capturePreview(QString id, QUrl url, bool refresh) {
    if (!m_generatePreviews || m_stopping || m_forgotten.contains(id) || m_removals.contains(id))
        return;
    const auto entry = historyEntry(id);
    if (refresh ? entry.value("artworkMode") != "frame" : !needsFrame(entry))
        return;
    const auto row = session(id);
    if (!videoFile(row.value("selectedName").toString()) || !validVlc(m_vlcPath) ||
        row.value("torrentState", row.value("state"))
            .toString()
            .contains("pause", Qt::CaseInsensitive))
        return;
    // Start near the buffered opening. Only an explicit refresh asks for a later still.
    m_previews->submit(id, url, m_vlcPath, ownedFramePath(m_dataRoot, id),
                       refresh ? QRandomGenerator::global()->bounded(30, 91) : 3);
}
void ApplicationController::artworkReady(QString id, QString kind) {
    if (m_stopping || m_forgotten.contains(id) ||
        (m_removals.contains(id) && (kind != "poster" || m_removals.value(id) == Removal::Forget)))
        return;
    // A poster and a captured still can finish independently for this stream.
    if (kind != "poster")
        cancelPreview(id);
    for (auto& value : m_history) {
        auto row = value.toMap();
        if (row.value("id").toString() != id)
            continue;
        if (kind == "reset") {
            const auto path = ownedThumbnailPath(m_dataRoot, id);
            if (QFile::exists(path) && !QFile::remove(path)) {
                fail("Could not remove the custom cover.");
                return;
            }
        }
        if (kind == "custom")
            m_posters->cancel(id);
        if (kind != "captured" && kind != "poster")
            row["artworkChoice"] = kind == "frame" ? "frame" : "cover";
        if (kind == "custom" || kind == "reset")
            row["hasCustomCover"] = kind == "custom";
        ensureThumbnail(row);
        value = row;
        for (auto& item : m_sessions) {
            auto active = item.toMap();
            if (active.value("id") == id) {
                updateSessionArtwork(active, row);
                item = active;
                break;
            }
        }
        persist();
        emit changed();
        return;
    }
}
void ApplicationController::requestPreview(QString id, bool refresh) {
    const int index = session(id).value("selected", -1).toInt();
    if (index < 0 || m_stopping)
        return;
    QMetaObject::invokeMethod(m_context, [this, id, index, refresh] {
        const QUrl url = m_http->previewUrl(id + "/" + QString::number(index));
        QMetaObject::invokeMethod(this, [this, id, index, url, refresh] {
            if (session(id).value("selected", -1).toInt() == index)
                capturePreview(id, url, refresh);
        });
    });
}
void ApplicationController::setArtworkMode(QString id, QString mode) {
    const auto entry = historyEntry(id);
    if (entry.isEmpty() || (mode != "frame" && mode != "cover"))
        return;
    if (mode == "cover" || QFileInfo(ownedFramePath(m_dataRoot, id)).isFile()) {
        artworkReady(id, mode);
        return;
    }
    if (!m_generatePreviews || !validVlc(m_vlcPath)) {
        fail("Enable video previews and select an installed VLC in Settings to capture a frame.");
        return;
    }
    const auto row = session(id);
    if (row.isEmpty()) {
        fail("Reopen this stream to capture its first video frame.");
        return;
    }
    artworkReady(id, "frame");
    requestPreview(id);
}
void ApplicationController::resetLibraryArtwork(QString id) {
    if (historyEntry(id).value("hasCustomCover").toBool())
        artworkReady(id, "reset");
}
void ApplicationController::refreshPreview(QString id) {
    if (!m_generatePreviews || !validVlc(m_vlcPath)) {
        fail("Enable video previews and select an installed VLC in Settings to capture a frame.");
        return;
    }
    const auto row = session(id);
    if (!videoFile(row.value("selectedName").toString()) || row.value("selected", -1).toInt() < 0) {
        fail("Select a video in an active session to capture its preview.");
        return;
    }
    if (row.value("torrentState", row.value("state"))
            .toString()
            .contains("pause", Qt::CaseInsensitive)) {
        fail("Resume this stream to capture a new frame.");
        return;
    }
    if (historyEntry(id).value("artworkChoice") != "frame")
        artworkReady(id, "frame");
    requestPreview(id, true);
}
bool ApplicationController::setLibraryArtwork(QString id, QUrl file) {
    if (historyEntry(id).isEmpty() || !file.isLocalFile() ||
        QFileInfo(file.toLocalFile()).size() > 20 * 1024 * 1024) {
        fail("Choose a local image under 20 MB for an existing library entry.");
        return false;
    }
    QImageReader reader(file.toLocalFile());
    reader.setAutoTransform(true);
    const auto size = reader.size();
    if (!size.isValid() || size.width() > 4096 || size.height() > 4096) {
        fail("Choose an image no larger than 4096 × 4096 pixels.");
        return false;
    }
    reader.setScaledSize(size.scaled(512, 512, Qt::KeepAspectRatio));
    const auto image = reader.read();
    if (image.isNull()) {
        fail("This image could not be opened.");
        return false;
    }
    if (!writeArtworkImage(ownedThumbnailPath(m_dataRoot, id), image)) {
        fail("Could not save the library artwork.");
        return false;
    }
    artworkReady(id, "custom");
    return true;
}
QVariantList ApplicationController::searchResults() const {
    return m_search->results();
}
bool ApplicationController::searchBusy() const {
    return m_search->busy();
}
QString ApplicationController::searchMessage() const {
    return m_search->message();
}
bool ApplicationController::configureSearch(QString feed, QString apiKey) {
    QUrl url(feed.trimmed());
    QUrlQuery query(url);
    for (const auto& [key, value] : query.queryItems(QUrl::FullyDecoded)) {
        if (key.compare("apikey", Qt::CaseInsensitive) != 0)
            continue;
        if (apiKey.isEmpty())
            apiKey = value;
        query.removeAllQueryItems(key);
    }
    url.setQuery(query);
    const bool sameOrigin = SearchService::sameOrigin(url, QUrl(m_searchFeed));
    // A provider switch must also prevent an environment key resurfacing after restart.
    const bool useEnvironment = m_searchUseEnvironment && (sameOrigin || m_searchFeed.isEmpty());
    if (apiKey.isEmpty() && sameOrigin)
        apiKey = m_searchKey;
    if (apiKey.isEmpty() && useEnvironment)
        apiKey = qEnvironmentVariable("BITFLY_SEARCH_API_KEY");
    const auto encrypted = protectSecret(apiKey);
    if (!apiKey.isEmpty() && encrypted.isEmpty()) {
        fail("Could not protect the indexer key with your Windows account.");
        return false;
    }
    if (!m_search->configure(url, apiKey)) {
        emit changed();
        return false;
    }
    m_searchFeed = url.toString();
    m_searchUseEnvironment = useEnvironment;
    m_searchKey = apiKey;
    m_protectedSearchKey = QString::fromLatin1(encrypted.toBase64());
    persist();
    emit changed();
    return m_store.error().isEmpty();
}
void ApplicationController::forgetSearch() {
    m_searchFeed.clear();
    m_searchKey.clear();
    m_protectedSearchKey.clear();
    m_searchUseEnvironment = false;
    m_search->clearConnection();
    persist();
    emit changed();
}
void ApplicationController::search(QString query) {
    m_search->search(std::move(query));
}
void ApplicationController::cancelSearch() {
    m_search->cancel();
}
void ApplicationController::openSearchResult(int index) {
    m_search->openResult(index);
}
QString ApplicationController::updateMode() const {
    return m_updates->mode();
}
QString ApplicationController::updateMessage() const {
    return m_updates->message();
}
bool ApplicationController::updateBusy() const {
    return m_updates->busy();
}
double ApplicationController::updateProgress() const {
    return m_updates->progress();
}
bool ApplicationController::updateReady() const {
    return m_updates->ready();
}
QString ApplicationController::availableVersion() const {
    return m_updates->availableVersion();
}
void ApplicationController::checkUpdates() {
    m_updates->check();
}
void ApplicationController::downloadUpdate() {
    m_updates->download();
}
void ApplicationController::installUpdate() {
    if (!m_updates->applyAndRestart())
        return;
    QCoreApplication::quit();
}
void ApplicationController::setCloudflareEnabled(bool enabled) {
    if (enabled == m_cloudflareEnabled)
        return;
    m_cloudflareEnabled = enabled;
    persist();
    emit changed();
    if (enabled)
        refreshCloudflare();
}
bool ApplicationController::cloudflareInstalled() const {
    return m_cloudflareEnabled && m_networkAssistant->installed();
}
bool ApplicationController::cloudflareBusy() const {
    return m_cloudflareEnabled && m_networkAssistant->busy();
}
QString ApplicationController::cloudflareStatus() const {
    return m_cloudflareEnabled ? m_networkAssistant->status() : QString{};
}
void ApplicationController::refreshCloudflare() {
    if (m_cloudflareEnabled)
        m_networkAssistant->refresh();
}
void ApplicationController::connectCloudflare() {
    if (m_cloudflareEnabled)
        m_networkAssistant->connectClient();
}
void ApplicationController::disconnectCloudflare() {
    if (m_cloudflareEnabled)
        m_networkAssistant->disconnectClient();
}
void ApplicationController::setCloudflareMode(QString mode) {
    if (m_cloudflareEnabled)
        m_networkAssistant->setMode(std::move(mode));
}
void ApplicationController::openCloudflareDownload() {
    if (m_cloudflareEnabled)
        m_networkAssistant->openDownloadPage();
}
void ApplicationController::openCloudflareClient() {
    if (m_cloudflareEnabled)
        m_networkAssistant->openClient();
}
} // namespace bitfly
