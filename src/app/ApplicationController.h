#pragma once
#include "SessionStore.h"
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <QSet>
#include <QStringList>
#include <QThread>
#include <QUrl>
#include <QVariantList>

namespace bitfly {
class TorrentEngine;
class HttpServer;
class PreviewCapture;
class PosterService;
class SearchService;
class SubtitleService;
class UpdateService;
class NetworkAssistant;
class ApplicationController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList sessions READ sessions NOTIFY changed)
    Q_PROPERTY(QVariantList savedStreams READ savedStreams NOTIFY savedStreamsChanged)
    Q_PROPERTY(QVariantList queue READ queue NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString notice READ notice NOTIFY changed)
    Q_PROPERTY(QString vlcPath READ vlcPath NOTIFY changed)
    Q_PROPERTY(QString playerPath READ playerPath NOTIFY changed)
    Q_PROPERTY(QString playerName READ playerName NOTIFY changed)
    Q_PROPERTY(bool reducedMotion MEMBER m_reducedMotion WRITE setReducedMotion NOTIFY changed)
    Q_PROPERTY(
        bool generatePreviews MEMBER m_generatePreviews WRITE setGeneratePreviews NOTIFY changed)
    Q_PROPERTY(bool onlinePosters MEMBER m_onlinePosters WRITE setOnlinePosters NOTIFY changed)
    Q_PROPERTY(QString posterStatus READ posterStatus NOTIFY posterStatusChanged)
    Q_PROPERTY(bool posterBusy READ posterBusy NOTIFY posterStatusChanged)
    Q_PROPERTY(
        bool autoSubtitles MEMBER m_autoSubtitles WRITE setAutoSubtitles NOTIFY subtitlesChanged)
    Q_PROPERTY(QString subtitleLanguage MEMBER m_subtitleLanguage WRITE setSubtitleLanguage NOTIFY
                   subtitlesChanged)
    Q_PROPERTY(QVariantList subtitleResults READ subtitleResults NOTIFY subtitlesChanged)
    Q_PROPERTY(bool subtitleBusy READ subtitleBusy NOTIFY subtitlesChanged)
    Q_PROPERTY(QString subtitleMessage READ subtitleMessage NOTIFY subtitlesChanged)
    Q_PROPERTY(
        int downloadLimitKiB MEMBER m_downloadLimitKiB WRITE setDownloadLimitKiB NOTIFY changed)
    Q_PROPERTY(bool dhtEnabled MEMBER m_dhtEnabled WRITE setDhtEnabled NOTIFY changed)
    Q_PROPERTY(bool localDiscoveryEnabled MEMBER m_localDiscoveryEnabled WRITE
                   setLocalDiscoveryEnabled NOTIFY changed)
    Q_PROPERTY(bool portMappingEnabled MEMBER m_portMappingEnabled WRITE setPortMappingEnabled
                   NOTIFY changed)
    Q_PROPERTY(QString cachePath READ cachePath NOTIFY changed)
    Q_PROPERTY(qint64 cacheBytes READ cacheBytes NOTIFY changed)
    Q_PROPERTY(int seedMinutes READ seedMinutes WRITE setSeedMinutes NOTIFY changed)
    Q_PROPERTY(int connectionLimit READ connectionLimit WRITE setConnectionLimit NOTIFY changed)
    Q_PROPERTY(int uploadLimitKiB READ uploadLimitKiB WRITE setUploadLimitKiB NOTIFY changed)
    Q_PROPERTY(int streamAheadMiB READ streamAheadMiB WRITE setStreamAheadMiB NOTIFY changed)
    Q_PROPERTY(bool storageSaver MEMBER m_storageSaver WRITE setStorageSaver NOTIFY changed)
    Q_PROPERTY(bool advanced READ advanced WRITE setAdvanced NOTIFY changed)
    Q_PROPERTY(QString updateMessage READ updateMessage NOTIFY changed)
    Q_PROPERTY(QString updateMode READ updateMode CONSTANT)
    Q_PROPERTY(QUrl releaseUrl READ releaseUrl NOTIFY changed)
    Q_PROPERTY(QString searchFeed READ searchFeed NOTIFY changed)
    Q_PROPERTY(bool searchKeySaved READ searchKeySaved NOTIFY changed)
    Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY changed)
    Q_PROPERTY(bool searchBusy READ searchBusy NOTIFY changed)
    Q_PROPERTY(QString searchMessage READ searchMessage NOTIFY changed)
    Q_PROPERTY(bool updateBusy READ updateBusy NOTIFY changed)
    Q_PROPERTY(double updateProgress READ updateProgress NOTIFY changed)
    Q_PROPERTY(bool updateReady READ updateReady NOTIFY changed)
    Q_PROPERTY(QString availableVersion READ availableVersion NOTIFY changed)
    Q_PROPERTY(
        bool cloudflareEnabled MEMBER m_cloudflareEnabled WRITE setCloudflareEnabled NOTIFY changed)
    Q_PROPERTY(bool cloudflareInstalled READ cloudflareInstalled NOTIFY changed)
    Q_PROPERTY(bool cloudflareBusy READ cloudflareBusy NOTIFY changed)
    Q_PROPERTY(QString cloudflareStatus READ cloudflareStatus NOTIFY changed)
  public:
    explicit ApplicationController(QObject* parent = nullptr, QString directory = {},
                                   QNetworkAccessManager* posterNetwork = nullptr,
                                   QNetworkAccessManager* subtitleNetwork = nullptr);
    ~ApplicationController() override;
    QVariantList sessions() const {
        return m_sessions;
    }
    QVariantList savedStreams() const {
        return m_savedStreams;
    }
    QVariantList history() const {
        return m_history;
    }
    QVariantList queue() const {
        return m_queue;
    }
    QString error() const {
        return m_error;
    }
    QString notice() const {
        return m_notice;
    }
    QString vlcPath() const {
        return m_vlcPath;
    }
    QString playerPath() const {
        return m_playerPath;
    }
    QString playerName() const;
    QString cachePath() const {
        return m_cachePath;
    }
    qint64 cacheBytes() const {
        return m_cacheBytes;
    }
    int seedMinutes() const {
        return m_seedMinutes;
    }
    int connectionLimit() const {
        return m_connectionLimit;
    }
    int uploadLimitKiB() const {
        return m_uploadLimitKiB;
    }
    int streamAheadMiB() const {
        return m_streamAheadMiB;
    }
    bool advanced() const {
        return m_advanced;
    }
    QString updateMessage() const;
    QString updateMode() const;
    QUrl releaseUrl() const {
        return m_releaseUrl;
    }
    void setCloudflareEnabled(bool enabled);
    void setSeedMinutes(int value);
    void setConnectionLimit(int value);
    void setUploadLimitKiB(int value);
    void setStreamAheadMiB(int value);
    void setStorageSaver(bool value);
    void setAdvanced(bool value);
    void setReducedMotion(bool value);
    void setGeneratePreviews(bool value);
    void setOnlinePosters(bool value);
    QString posterStatus() const;
    bool posterBusy() const;
    Q_INVOKABLE void findPosters();
    void setAutoSubtitles(bool enabled);
    void setSubtitleLanguage(QString language);
    QVariantList subtitleResults() const;
    bool subtitleBusy() const;
    QString subtitleMessage() const;
    Q_INVOKABLE QString subtitleName(QString id, int index) const;
    Q_INVOKABLE bool setSubtitle(QString id, int index, QUrl file);
    Q_INVOKABLE void clearSubtitle(QString id, int index);
    Q_INVOKABLE void searchSubtitles(QString id, int index, QString query = {},
                                     QString language = {});
    Q_INVOKABLE void downloadSubtitle(QString id, int index, int resultIndex);
    Q_INVOKABLE void cancelSubtitleSearch();
    void setDownloadLimitKiB(int value);
    void setDhtEnabled(bool value);
    void setLocalDiscoveryEnabled(bool value);
    void setPortMappingEnabled(bool value);
    QString searchFeed() const {
        return m_searchFeed;
    }
    bool searchKeySaved() const {
        return !m_searchKey.isEmpty();
    }
    QVariantList searchResults() const;
    bool searchBusy() const;
    QString searchMessage() const;
    bool updateBusy() const;
    double updateProgress() const;
    bool updateReady() const;
    QString availableVersion() const;
    bool cloudflareInstalled() const;
    bool cloudflareBusy() const;
    QString cloudflareStatus() const;
    Q_INVOKABLE bool configureSearch(QString feed, QString apiKey);
    Q_INVOKABLE void forgetSearch();
    Q_INVOKABLE void search(QString query);
    Q_INVOKABLE void cancelSearch();
    Q_INVOKABLE void openSearchResult(int index);
    Q_INVOKABLE void downloadUpdate();
    Q_INVOKABLE void installUpdate();
    Q_INVOKABLE void refreshCloudflare();
    Q_INVOKABLE void connectCloudflare();
    Q_INVOKABLE void disconnectCloudflare();
    Q_INVOKABLE void setCloudflareMode(QString mode);
    Q_INVOKABLE void openCloudflareDownload();
    Q_INVOKABLE void openCloudflareClient();
    Q_INVOKABLE QVariantList installedPlayers() const;
    Q_INVOKABLE void setPlayerPath(QUrl url);
    Q_INVOKABLE void refreshPreview(QString id);
    Q_INVOKABLE void setArtworkMode(QString id, QString mode);
    Q_INVOKABLE void resetLibraryArtwork(QString id);
    Q_INVOKABLE bool setLibraryArtwork(QString id, QUrl file);
    Q_INVOKABLE void openInput(QString input);
    Q_INVOKABLE void openTorrent(QUrl url);
    Q_INVOKABLE bool play(QString id, int index);
    Q_INVOKABLE bool submitFiles(QString id, QVariantList indices, bool playNow);
    Q_INVOKABLE void enqueue(QString id, int index);
    Q_INVOKABLE void moveQueue(int from, int to);
    Q_INVOKABLE void removeQueue(int index);
    Q_INVOKABLE void playQueued(int index);
    Q_INVOKABLE void pause(QString id, bool paused);
    Q_INVOKABLE void remove(QString id, bool deleteData);
    Q_INVOKABLE void finishSession(QString id, QString action);
    Q_INVOKABLE void setVlcPath(QUrl url);
    Q_INVOKABLE void setCachePath(QUrl url);
    Q_INVOKABLE void checkUpdates();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void clearNotice();
    Q_INVOKABLE void relaunch(QString id);
    Q_INVOKABLE void removeLibraryEntry(QString id);
    Q_INVOKABLE void clearDownload(QString id);
    Q_INVOKABLE void openStorageFolder();
    Q_INVOKABLE void revealSession(QString id);
  signals:
    void changed();
    void savedStreamsChanged();
    void searchResultReady();
    void posterStatusChanged();
    void subtitlesChanged();
    void fileSelectionRequested(QString id);
    void playbackEnded(QString id);
    void workerReady();

  private:
    void preparePlayback(QString id, QUrl url);
    void launch(QString id, int index, QUrl url, const QString& subtitle);
    QString videoName(const QString& id, int index) const;
    QVariantMap subtitleChoice(const QString& id, int index) const;
    QString subtitlePath(const QString& id, int index) const;
    bool attachSubtitle(const QString& id, int index, const QString& path, const QString& label);
    bool saveSubtitleChoice(const QString& id, int index, const QVariantMap& choice);
    bool findMissingSubtitle(const QString& id, int index, const QUrl& waitingPlayer = {});
    void cancelAutomaticSubtitles();
    void persist();
    void fail(QString message);
    void setNotice(QString message);
    QVariantMap updatedEntry(const QVariantMap& row);
    void syncHistoryWithSessions();
    void refreshSavedStreams();
    void rememberPlayback(QString id);
    void ensureThumbnail(QVariantMap& entry);
    void capturePreview(QString id, QUrl url, bool refresh = false);
    void requestPreview(QString id, bool refresh = false);
    void cancelPreview(const QString& id);
    void artworkReady(QString id, QString kind);
    void updateSessionArtwork(QVariantMap& row, const QVariantMap& entry) const;
    void applyNetworkSettings();
    void applyDiscoverySettings();
    bool requestSavedPlayback(QString id, int index, QVariant queuedEntry = {});
    void updateRelaunch(const QString& id, const QVariantMap& row);
    bool startQueued(int index);
    QVariantMap session(QString id) const;
    QVariantMap historyEntry(QString id) const;
    QString m_dataRoot;
    SessionStore m_store;
    PreviewCapture* m_previews = nullptr;
    PosterService* m_posters = nullptr;
    bool m_posterSaveFailed = false;
    SearchService* m_search = nullptr;
    QNetworkAccessManager* m_subtitleNetwork = nullptr;
    SubtitleService* m_subtitles = nullptr;
    QHash<QString, SubtitleService*> m_autoLookups;
    bool m_autoSubtitles = false;
    QString m_subtitleLanguage, m_subtitleId, m_subtitleFeedback, m_subtitleRelease;
    int m_subtitleIndex = -1;
    UpdateService* m_updates = nullptr;
    NetworkAssistant* m_networkAssistant = nullptr;
    QThread m_worker;
    QObject* m_context = nullptr;
    TorrentEngine* m_engine = nullptr;
    HttpServer* m_http = nullptr;
    QVariantList m_sessions, m_history, m_queue;
    QVariantList m_savedStreams;
    QSet<QString> m_savedActiveIds;
    qint64 m_savedRefreshAt = 0;
    QString m_error, m_notice, m_vlcPath, m_playerPath, m_cachePath;
    QStringList m_storageRoots;
    QUrl m_releaseUrl;
    qint64 m_cacheBytes = 0;
    int m_seedMinutes = 0;
    bool m_cloudflareEnabled = false;
    int m_connectionLimit = 200, m_uploadLimitKiB = 256, m_downloadLimitKiB = 0,
        m_streamAheadMiB = 256;
    bool m_reducedMotion = false, m_generatePreviews = true, m_onlinePosters = false;
    bool m_dhtEnabled = true, m_localDiscoveryEnabled = true, m_portMappingEnabled = false;
    bool m_advanced = false, m_stopping = false;
    bool m_storageSaver = false;
    QHash<QString, int> m_requested;
    struct PendingRelaunch {
        int fileIndex;
        QString key, token;
        QVariant queuedEntry;
    };
    QHash<QString, PendingRelaunch> m_pendingRelaunch;
    QSet<QString> m_forgotten;
    enum class Removal { Stop, FilesOnly, Forget };
    void purgeSaved(const QString& id, Removal action);
    QHash<QString, Removal> m_removals;
    QSet<QString> m_awaitingMetadata;
    QHash<QString, qint64> m_previewFailedBytes, m_previewRetryAfter;
    QHash<QString, int> m_previewFailures;
    QHash<QString, QString> m_previewStatus;
    QString m_searchFeed, m_searchKey, m_protectedSearchKey;
    bool m_searchUseEnvironment = true;
    QHash<QString, QProcess*> m_players;
    QHash<QString, quint64> m_timedSeeds;
    quint64 m_seedSerial = 0;
    QNetworkAccessManager m_network;
};
} // namespace bitfly
