#include "OfflineMedia.h"
#include "app/ApplicationController.h"
#include "app/Platform.h"
#include "app/PosterService.h"
#include "app/ThumbnailArt.h"
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QNetworkReply>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QUuid>
#include <algorithm>

using namespace bitfly;
class ControllerTests final : public QObject {
    Q_OBJECT
    void seed(const QString& root, QVariantList history = {}) {
        SessionStore store(root + "/sessions.sqlite");
        QVERIFY(store.putMany(
            {{"dhtEnabled", false}, {"localDiscoveryEnabled", false}, {"history", history}}));
    }
    void seedEpisodes(const QTemporaryDir& directory, QVariantList history = {},
                      QVariantList queue = {}) {
        seed(directory.path(), history);
        const auto vlc = directory.filePath("vlc.exe");
        QVERIFY(QFile::copy(QCoreApplication::applicationFilePath(), vlc));
        SessionStore store(directory.filePath("sessions.sqlite"));
        QVERIFY(store.putMany({{"playerPath", vlc}, {"vlcPath", vlc}, {"queue", queue}}));
        // Original torrent indices differ from display order. No peers or payload are
        // available, so the controller can prepare playback but never run a player.
        QFile torrent(directory.filePath("episodes.torrent"));
        QVERIFY(torrent.open(QIODevice::WriteOnly));
        torrent.write("d4:infod5:filesl"
                      "d6:lengthi65536e4:pathl5:Z.mkvee"
                      "d6:lengthi65536e4:pathl5:B.txtee"
                      "d6:lengthi65536e4:pathl5:A.aviee"
                      "d6:lengthi65536e4:pathl5:C.mp4ee"
                      "e4:name6:Season12:piece lengthi262144e6:pieces20:");
        torrent.write(QByteArray(20, '\0'));
        torrent.write("ee");
    }
  private slots:
    void subtitleChoicesAreScopedToOriginalVideoIndices() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        seedEpisodes(directory);
        OfflineSubtitles network;
        QFile captions(directory.filePath("Local #1 & 2.srt"));
        QVERIFY(captions.open(QIODevice::WriteOnly));
        captions.write("1\n00:00:00,000 --> 00:00:01,000\nHello\n");
        captions.close();
        const auto file = QUrl::fromLocalFile(captions.fileName());
        QString id;
        {
            ApplicationController controller(nullptr, directory.path(), nullptr, &network);
            QCOMPARE(controller.property("autoSubtitles"), QVariant(false));
            QCOMPARE(controller.property("subtitleLanguage").toString(), "en");
            QSignalSpy choose(&controller, &ApplicationController::fileSelectionRequested);
            controller.openInput(directory.filePath("episodes.torrent"));
            QTRY_COMPARE_WITH_TIMEOUT(choose.size(), 1, 10000);
            id = choose.first().first().toString();
            QVERIFY(!controller.setSubtitle("missing", 0, file));
            QVERIFY(!controller.setSubtitle(id, 1, file));
            QVERIFY(!controller.setSubtitle(id, 0, QUrl("https://example.org/sub.srt")));
            QVERIFY(controller.setSubtitle(id, 3, file));
            QVERIFY(controller.subtitleName(id, 0).isEmpty());
            QCOMPARE(controller.subtitleName(id, 3), "Local #1 & 2.srt");
            controller.setSubtitleLanguage("HI");
            controller.setSubtitleLanguage("../");
            controller.setAutoSubtitles(true);
            QVERIFY(network.requests.isEmpty());
        }
        ApplicationController controller(nullptr, directory.path(), nullptr, &network);
        QTRY_VERIFY_WITH_TIMEOUT(
            !controller.sessions().isEmpty() &&
                !controller.sessions().first().toMap().value("files").toList().isEmpty(),
            10000);
        QCOMPARE(controller.property("autoSubtitles"), QVariant(true));
        QCOMPARE(controller.property("subtitleLanguage").toString(), "hi");
        QCOMPARE(controller.subtitleName(id, 3), "Local #1 & 2.srt");
        controller.clearSubtitle(id, 3);
        QVERIFY(controller.subtitleName(id, 3).isEmpty());
        QVERIFY(captions.exists());
        QVERIFY(network.requests.isEmpty());
    }

    void subtitleSearchAppliesOnlyToTargetAndReusesDownloads() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        seedEpisodes(directory);
        OfflineSubtitles network;
        ApplicationController controller(nullptr, directory.path(), nullptr, &network);
        QSignalSpy choose(&controller, &ApplicationController::fileSelectionRequested);
        controller.openInput(directory.filePath("episodes.torrent"));
        QTRY_COMPARE_WITH_TIMEOUT(choose.size(), 1, 10000);
        const auto id = choose.first().first().toString();
        controller.searchSubtitles(id, 1, "Dune", "en");
        QVERIFY(network.requests.isEmpty());
        controller.searchSubtitles(id, 2, "Dune", "en");
        QTRY_COMPARE(controller.subtitleResults().size(), 1);
        controller.downloadSubtitle(id, 0, 0);
        QCOMPARE(network.requests.size(), 1);
        controller.downloadSubtitle(id, 2, 0);
        QTRY_COMPARE(controller.subtitleName(id, 2), QString("Dune · EN"));
        QVERIFY(controller.subtitleName(id, 0).isEmpty());
        QCOMPARE(network.requests.size(), 2);
        controller.downloadSubtitle(id, 2, 0);
        QCOMPARE(network.requests.size(), 2);
        controller.cancelSubtitleSearch();
        QVERIFY(controller.subtitleResults().isEmpty());
        controller.searchSubtitles(id, 0, "Dune", "en");
        controller.cancelSubtitleSearch();
        QCoreApplication::processEvents();
        QVERIFY(controller.subtitleResults().isEmpty());
        QVERIFY(controller.subtitleName(id, 0).isEmpty());
    }

    void storageSaverRequiresOptInAndSurvivesRestart() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        seed(directory.path());
        {
            ApplicationController controller(nullptr, directory.path());
            QCOMPARE(controller.property("storageSaver"), QVariant(false));
            QVERIFY(controller.setProperty("storageSaver", true));
        }
        ApplicationController controller(nullptr, directory.path());
        QCOMPARE(controller.property("storageSaver"), QVariant(true));
        controller.setStorageSaver(false);
        SessionStore store(directory.filePath("sessions.sqlite"));
        QCOMPARE(store.get("storageSaver"), QVariant(false));
    }

    void reopensFromMatchingOriginalAfterPurgingCachedEpisodes() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        seedEpisodes(directory);
        const auto path = directory.filePath("episodes.torrent");
        QString id;
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy choose(&controller, &ApplicationController::fileSelectionRequested);
            controller.openInput(path);
            QTRY_COMPARE_WITH_TIMEOUT(choose.size(), 1, 10000);
            id = choose.first().first().toString();
        }
        {
            ApplicationController controller(nullptr, directory.path());
            QTRY_VERIFY_WITH_TIMEOUT(
                !controller.sessions().isEmpty() &&
                    controller.sessions().first().toMap().value("needsSelection").toBool(),
                10000);
            QCOMPARE(controller.history().first().toMap().value("input").toString(), path);
            QVERIFY(!controller.history().first().toMap().value("magnet").toString().isEmpty());
            const auto managed =
                QFileInfo(controller.sessions().first().toMap().value("savePath").toString())
                    .absolutePath();
            QVERIFY(QFileInfo::exists(QDir(managed).filePath(".torrent")));
            controller.remove(id, true);
            QTRY_VERIFY_WITH_TIMEOUT(controller.sessions().isEmpty() && !QFileInfo::exists(managed),
                                     10000);
        }
        ApplicationController controller(nullptr, directory.path());
        QSignalSpy choose(&controller, &ApplicationController::fileSelectionRequested);
        controller.relaunch(id);
        // The test has neither trackers nor peers. Only matching metadata can
        // reconstruct the chooser after the managed copy has been removed.
        QTRY_COMPARE_WITH_TIMEOUT(choose.size(), 1, 10000);
        QCOMPARE(choose.first().first().toString(), id);
        QCOMPARE(controller.history().first().toMap().value("input").toString(), path);
    }

    void timedSeedingDoesNotResumeAfterShutdown() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        seedEpisodes(directory);
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy choose(&controller, &ApplicationController::fileSelectionRequested);
            controller.openInput(directory.filePath("episodes.torrent"));
            QTRY_COMPARE_WITH_TIMEOUT(choose.size(), 1, 10000);
            const auto id = choose.first().first().toString();
            QVERIFY(controller.submitFiles(id, {2}, true));
            QTRY_COMPARE_WITH_TIMEOUT(
                controller.sessions().first().toMap().value("selected").toInt(), 2, 10000);
            controller.pause(id, true);
            controller.setSeedMinutes(30);
            controller.finishSession(id, "seed");
        }
        ApplicationController controller(nullptr, directory.path());
        // The initial restore snapshot already says paused while the worker
        // is still validating metadata and has not exposed any files yet.
        QTRY_VERIFY_WITH_TIMEOUT(
            !controller.sessions().isEmpty() &&
                !controller.sessions().first().toMap().value("files").toList().isEmpty() &&
                controller.sessions().first().toMap().value("state").toString() == "paused",
            10000);
        QCOMPARE(controller.sessions().first().toMap().value("selected").toInt(), 2);
    }

    void pendingChoiceSurvivesQueueAndRestartWithoutSelectingAPreview() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QVariantMap other{{"id", "other"}, {"fileIndex", 3}, {"name", "other.mp4"}};
        seedEpisodes(directory, {}, {other});
        QString id;
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy choose(&controller, &ApplicationController::fileSelectionRequested);
            controller.openTorrent(QUrl::fromLocalFile(directory.filePath("episodes.torrent")));
            QTRY_COMPARE_WITH_TIMEOUT(choose.size(), 1, 10000);
            id = choose.first().first().toString();
            QCOMPARE(controller.sessions().first().toMap().value("id").toString(), id);
            QVERIFY(controller.sessions().first().toMap().value("needsSelection").toBool());
            QCOMPARE(controller.history().first().toMap().value("fileIndex").toInt(), -1);
            QVERIFY(controller.submitFiles(id, {3.0, 0}, false));
            QCOMPARE(controller.queue().size(), 3);
            QCOMPARE(controller.queue().first().toMap(), other);
            QCOMPARE(controller.queue().at(1).toMap().value("fileIndex").toInt(), 3);
            QCOMPARE(controller.queue().last().toMap().value("fileIndex").toInt(), 0);
            QVERIFY(controller.queue().last().toMap().value("name").toString().endsWith("Z.mkv"));
            QVERIFY(!controller.notice().isEmpty());
            controller.setGeneratePreviews(false);
            controller.setGeneratePreviews(true);
            QCOMPARE(choose.size(), 1);
        }
        ApplicationController controller(nullptr, directory.path());
        QSignalSpy choose(&controller, &ApplicationController::fileSelectionRequested);
        QTRY_VERIFY_WITH_TIMEOUT(
            !controller.sessions().isEmpty() &&
                controller.sessions().first().toMap().value("needsSelection").toBool(),
            10000);
        QCOMPARE(choose.size(), 0);
        QCOMPARE(controller.sessions().first().toMap().value("selected").toInt(), -1);
        QCOMPARE(controller.history().first().toMap().value("fileIndex").toInt(), -1);
        QCOMPARE(controller.queue().size(), 3);
        controller.relaunch(id);
        QCOMPARE(choose.size(), 1);
        controller.playQueued(1);
        QCOMPARE(controller.queue().size(), 2);
        QCOMPARE(controller.queue().first().toMap(), other);
        QCOMPARE(controller.queue().last().toMap().value("fileIndex").toInt(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(controller.sessions().first().toMap().value("selected").toInt(),
                                  3, 10000);
        QCOMPARE(controller.history().first().toMap().value("fileIndex").toInt(), 3);
        QCOMPARE(choose.size(), 1);
        QVERIFY(controller.error().isEmpty());
    }
    void playFilesPrioritizesOrderedChoicesAndProtectsPendingPlayback() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        const QVariantMap saved{{"id", id},
                                {"input", directory.filePath("episodes.torrent")},
                                {"fileIndex", -1},
                                {"selected", 0}};
        const QVariantMap other{{"id", "other"}, {"fileIndex", 2}, {"name", "other.mp4"}};
        seedEpisodes(directory, {saved}, {other});
        ApplicationController controller(nullptr, directory.path());
        QSignalSpy choose(&controller, &ApplicationController::fileSelectionRequested);
        controller.relaunch(id);
        QTRY_COMPARE_WITH_TIMEOUT(choose.size(), 1, 10000);
        QCOMPARE(controller.sessions().first().toMap().value("selected").toInt(), -1);
        QCOMPARE(controller.history().first().toMap().value("fileIndex").toInt(), -1);
        QVERIFY(controller.submitFiles(id, {0, 2}, false));
        const auto originalQueue = controller.queue();
        QVERIFY(!controller.submitFiles(id, {3, 2}, false));
        QVERIFY(!controller.submitFiles(id, {2, 2}, true));
        QVERIFY(!controller.submitFiles(id, {}, true));
        QVERIFY(!controller.submitFiles("missing", {0}, true));
        for (const auto& invalid : QVariantList{1, -1, 4, 0.25, false, "0", QVariant()}) {
            QVERIFY(!controller.submitFiles(id, {3, invalid}, true));
            QCOMPARE(controller.queue(), originalQueue);
        }
        controller.clearError();
        QVERIFY(controller.submitFiles(id, {2, 3, 0}, true));
        QCOMPARE(controller.queue().size(), 3);
        QCOMPARE(controller.queue().at(0).toMap().value("fileIndex").toInt(), 3);
        QCOMPARE(controller.queue().at(1).toMap().value("fileIndex").toInt(), 0);
        QCOMPARE(controller.queue().last().toMap(), other);
        const auto upNext = controller.queue();
        controller.playQueued(0);
        QVERIFY(!controller.error().isEmpty());
        QCOMPARE(controller.queue(), upNext);
        QTRY_COMPARE_WITH_TIMEOUT(controller.sessions().first().toMap().value("selected").toInt(),
                                  2, 10000);
        QCOMPARE(controller.history().first().toMap().value("fileIndex").toInt(), 2);
        QVERIFY(!controller.sessions().first().toMap().value("needsSelection").toBool());
        QCOMPARE(choose.size(), 1);
        SessionStore store(directory.filePath("sessions.sqlite"));
        QCOMPARE(store.get("queue").toList(), upNext);
    }
    void batchQueueCapacityIsCheckedBeforePlayback() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVariantList entries;
        for (int i = 0; i < 199; ++i)
            entries.append(QVariantMap{{"id", "other"}, {"fileIndex", i}});
        seedEpisodes(directory, {}, entries);
        ApplicationController controller(nullptr, directory.path());
        QSignalSpy choose(&controller, &ApplicationController::fileSelectionRequested);
        controller.openInput(directory.filePath("episodes.torrent"));
        QTRY_COMPARE_WITH_TIMEOUT(choose.size(), 1, 10000);
        const auto id = choose.first().first().toString();
        QVERIFY(!controller.submitFiles(id, {3, 2}, false));
        QVERIFY(!controller.submitFiles(id, {0, 3, 2}, true));
        QCOMPARE(controller.queue(), entries);
        QCOMPARE(controller.sessions().first().toMap().value("selected").toInt(), -1);
        QVERIFY(controller.submitFiles(id, {0, 3}, true));
        QCOMPARE(controller.queue().size(), 200);
        QCOMPARE(controller.queue().first().toMap().value("fileIndex").toInt(), 3);
        QTRY_COMPARE_WITH_TIMEOUT(controller.sessions().first().toMap().value("selected").toInt(),
                                  0, 10000);
    }
    void reopensExplicitQueuedChoiceAndOffersRetryForStaleSelection() {
        for (const int file : {3, 99}) {
            QTemporaryDir directory;
            QVERIFY(directory.isValid());
            const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            seedEpisodes(directory,
                         {QVariantMap{{"id", id},
                                      {"input", directory.filePath("episodes.torrent")},
                                      {"fileIndex", 0}}},
                         {QVariantMap{{"id", id}, {"fileIndex", file}}});
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy choose(&controller, &ApplicationController::fileSelectionRequested);
            controller.playQueued(0);
            QCOMPARE(controller.queue().size(), 1);
            if (file == 99) {
                QTRY_COMPARE_WITH_TIMEOUT(choose.size(), 1, 10000);
                QCOMPARE(controller.queue().size(), 1);
                QCOMPARE(controller.queue().first().toMap().value("fileIndex").toInt(), 99);
                QCOMPARE(controller.history().first().toMap().value("fileIndex").toInt(), -1);
                QVERIFY(controller.submitFiles(id, {3}, true));
            }
            QTRY_VERIFY_WITH_TIMEOUT(
                !controller.sessions().isEmpty() &&
                    controller.sessions().first().toMap().value("selected").toInt() == 3,
                10000);
            QCOMPARE(controller.history().first().toMap().value("fileIndex").toInt(), 3);
            QCOMPARE(controller.queue().size(), file == 99 ? 1 : 0);
            QCOMPARE(choose.size(), file == 99 ? 1 : 0);
        }
    }
    void reopensLinkOnlyEntryBeforeChoosingAFile() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        QFile player(directory.filePath("vlc.exe"));
        QVERIFY(QFile::copy(QCoreApplication::applicationFilePath(), player.fileName()));
        QFile torrent(directory.filePath("fixture.torrent"));
        QVERIFY(torrent.open(QIODevice::WriteOnly));
        torrent.write(
            "d4:infod6:lengthi255946e4:name11:preview.avi12:piece lengthi262144e6:pieces20:");
        torrent.write(QByteArray(20, '\0'));
        torrent.write("ee");
        torrent.close();
        seed(directory.path(), {QVariantMap{{"id", id}, {"input", torrent.fileName()}}});
        {
            SessionStore store(directory.filePath("sessions.sqlite"));
            QVERIFY(store.put("playerPath", player.fileName()));
            QVERIFY(store.put("generatePreviews", false));
        }
        ApplicationController controller(nullptr, directory.path());
        QSignalSpy ready(&controller, &ApplicationController::workerReady);
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
        QVERIFY(!controller.savedStreams().first().toMap().value("available").toBool());
        controller.relaunch(id);
        QTRY_COMPARE_WITH_TIMEOUT(controller.sessions().size(), 1, 10000);
        QTRY_COMPARE_WITH_TIMEOUT(controller.sessions().first().toMap().value("selected").toInt(),
                                  0, 10000);
        QCOMPARE(controller.sessions().first().toMap().value("state").toString(), "preparing");
        QCOMPARE(controller.history().first().toMap().value("fileIndex").toInt(), 0);
        QVERIFY(controller.error().isEmpty());
    }
    void keepsQueuedFileWhenAnotherFileIsReconnecting() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        const auto missing = directory.filePath("missing.torrent");
        seedEpisodes(directory, {QVariantMap{{"id", id},
                                             {"selected", 3},
                                             {"savePath", directory.path()},
                                             {"fileName", "vlc.exe"},
                                             {"input", missing}}});
        ApplicationController controller(nullptr, directory.path());
        QSignalSpy ready(&controller, &ApplicationController::workerReady);
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
        QCOMPARE(controller.history().first().toMap().value("fileIndex", -1).toInt(), 3);
        QVERIFY(controller.savedStreams().first().toMap().value("available").toBool());
        controller.enqueue(id, 3);
        controller.enqueue(id, 2);
        const auto original = controller.queue();
        controller.playQueued(0);
        controller.playQueued(1);
        QCOMPARE(controller.queue(), original);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.error().isEmpty() && controller.notice().isEmpty(),
                                 10000);
        QCOMPARE(controller.queue(), original);
        SessionStore store(directory.filePath("sessions.sqlite"));
        QCOMPARE(store.get("queue").toList(), original);

        // Repair the input and retry immediately. A reorder during reconnect must
        // consume only the accepted file, never its replacement at position zero.
        QVERIFY(QFile::copy(directory.filePath("episodes.torrent"), missing));
        controller.playQueued(0);
        controller.moveQueue(0, 1);
        QTRY_COMPARE_WITH_TIMEOUT(controller.queue().size(), 1, 10000);
        QCOMPARE(controller.sessions().first().toMap().value("selected").toInt(), 3);
        QCOMPARE(controller.queue().first(), original.last());
        QCOMPARE(store.get("queue").toList(), controller.queue());
        QVERIFY(controller.error().isEmpty());
    }
    void asynchronousReopenFailureKeepsQueuedFile() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        const auto path = directory.filePath("episodes.torrent");
        seedEpisodes(directory, {QVariantMap{{"id", id}, {"input", path}}});
        ApplicationController controller(nullptr, directory.path());
        QSignalSpy choose(&controller, &ApplicationController::fileSelectionRequested);
        // libtorrent rejects the duplicate asynchronously, after sessionAdded.
        controller.openInput(path);
        QTRY_COMPARE_WITH_TIMEOUT(choose.size(), 1, 10000);
        controller.enqueue(id, 3);
        controller.playQueued(0);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.error().isEmpty() && controller.notice().isEmpty(),
                                 10000);
        QCOMPARE(controller.sessions().size(), 2);
        QCOMPARE(controller.queue().size(), 1);
        QCOMPARE(controller.queue().first().toMap().value("id").toString(), id);
        SessionStore store(directory.filePath("sessions.sqlite"));
        QCOMPARE(store.get("queue").toList(), controller.queue());
    }
    void retainsLibraryAndOwnsArtworkPaths() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVariantList history;
        for (int i = 0; i < 105; ++i)
            history.append(QVariantMap{
                {"id", QString::number(i)},
                {"name", "Saved media"},
                {"magnet", "magnet:?xt=urn:btih:0123456789012345678901234567890123456789"}});
        history.append(QVariantMap{{"id", "../outside"}, {"name", "Malformed old identity"}});
        seed(directory.path(), history);
        const QString outside = directory.filePath("outside.png");
        QFile sentinel(outside);
        QVERIFY(sentinel.open(QIODevice::WriteOnly));
        sentinel.write("keep");
        sentinel.close();
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy ready(&controller, &ApplicationController::workerReady);
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            QCOMPARE(controller.history().size(), history.size());
            QCOMPARE(controller.savedStreams().size(), history.size());
            for (const auto& value : controller.savedStreams()) {
                const auto row = value.toMap();
                QVERIFY(row.value("thumbnail").toString().isEmpty());
                QCOMPARE(row.value("thumbnailKind").toString(), "none");
                QVERIFY(row.contains("available"));
                QVERIFY(!row.value("available").toBool());
            }
            QVERIFY(QFileInfo::exists(outside));
        }
        SessionStore store(directory.filePath("sessions.sqlite"));
        QCOMPARE(store.get("history").toList().size(), history.size());
        QCOMPARE(store.get("history").toList().first().toMap().value("magnet"),
                 history.first().toMap().value("magnet"));
    }
    void persistsSettingsAndCustomArtworkWithoutExposingSearchKey() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        seed(directory.path(), {QVariantMap{{"id", id}, {"name", "My film"}}});
        QImage image(80, 40, QImage::Format_RGB32);
        image.fill(Qt::red);
        const QString imagePath = directory.filePath("chosen.png");
        QVERIFY(image.save(imagePath));
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy ready(&controller, &ApplicationController::workerReady);
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            controller.setReducedMotion(true);
            controller.setGeneratePreviews(false);
            controller.setConnectionLimit(2000);
            controller.setStreamAheadMiB(-1);
            controller.setDownloadLimitKiB(-1);
            controller.setLibraryArtwork(id, QUrl::fromLocalFile(imagePath));
            QCOMPARE(controller.history().first().toMap().value("thumbnailKind").toString(),
                     "custom");
            QCOMPARE(QImage(ownedThumbnailPath(directory.path(), id)).size(), QSize(512, 256));
            controller.configureSearch("http://127.0.0.1:9117/feed?apikey=private-test-key", "");
            QVERIFY(!controller.property("searchFeed").toString().contains("private-test-key"));
            QVERIFY(controller.searchKeySaved());
            QCOMPARE(controller.connectionLimit(), 1000);
            QCOMPARE(controller.streamAheadMiB(), 8);
        }
        {
            SessionStore store(directory.filePath("sessions.sqlite"));
            QVERIFY(!store.get("searchKeyProtected").toString().contains("private-test-key"));
            QCOMPARE(unprotectSecret(QByteArray::fromBase64(
                         store.get("searchKeyProtected").toString().toLatin1())),
                     "private-test-key");
        }
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy ready(&controller, &ApplicationController::workerReady);
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            QVERIFY(controller.property("reducedMotion").toBool());
            QVERIFY(!controller.property("generatePreviews").toBool());
            QCOMPARE(controller.history().first().toMap().value("thumbnailKind").toString(),
                     "custom");
            QCOMPARE(QImage(ownedThumbnailPath(directory.path(), id)).pixelColor(250, 120),
                     QColor(Qt::red));
        }
    }
    void bindsSearchKeyToTheSavedOrigin() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        seed(directory.path());
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy ready(&controller, &ApplicationController::workerReady);
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            QVERIFY(controller.configureSearch("https://first.example/feed?ApiKey=test-indexer-key",
                                               ""));
            QCOMPARE(controller.searchFeed(), "https://first.example/feed");
            QVERIFY(controller.configureSearch("https://first.example:443/other", ""));
            QVERIFY(controller.searchKeySaved());
            QVERIFY(!controller.configureSearch("http://insecure.example/feed", ""));
            QCOMPARE(controller.searchFeed(), "https://first.example:443/other");
            QVERIFY(controller.searchKeySaved());
            QVERIFY(controller.configureSearch("https://first.example:9443/feed", ""));
            QVERIFY(!controller.searchKeySaved());
            QVERIFY(controller.configureSearch("https://first.example/feed", "new-key"));
            QVERIFY(controller.configureSearch("https://second.example/feed", ""));
            QVERIFY(!controller.searchKeySaved());
            QVERIFY(controller.configureSearch("https://second.example/feed", "test-key"));
            controller.forgetSearch();
            QVERIFY(!controller.searchKeySaved());
            QVERIFY(controller.searchFeed().isEmpty());
            QVERIFY(controller.searchResults().isEmpty());
        }
        SessionStore store(directory.filePath("sessions.sqlite"));
        QVERIFY(store.get("searchFeed").toString().isEmpty());
        QVERIFY(store.get("searchKeyProtected").toString().isEmpty());
        QVERIFY(!store.get("searchUseEnvironment", true).toBool());
    }
    void replacesLegacyGeneratedArtWithAnOptInPoster() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        // No video metadata, so the fixture cannot trigger a live network request.
        seed(directory.path(), {QVariantMap{{"id", id},
                                            {"name", "Fixture"},
                                            {"hasVideo", false},
                                            {"artworkMode", "frame"},
                                            {"thumbnailKind", "generated"}}});
        const auto cover = ownedThumbnailPath(directory.path(), id);
        const auto poster = ownedPosterPath(directory.path(), id);
        QImage image(300, 450, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QVERIFY(writeArtworkImage(cover, image));
        QBuffer jpeg;
        QVERIFY(jpeg.open(QIODevice::WriteOnly));
        QVERIFY(image.save(&jpeg, "JPEG"));
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy ready(&controller, &ApplicationController::workerReady);
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            auto saved = [&] { return controller.savedStreams().first().toMap(); };
            QVERIFY(!controller.property("onlinePosters").toBool());
            QVERIFY(!QFile::exists(cover));
            QCOMPARE(saved().value("thumbnailKind").toString(), "none");
            auto* service = controller.findChild<PosterService*>();
            QVERIFY(service);
            service->ready(id, jpeg.data());
            QVERIFY(!QFile::exists(poster));
            QVERIFY(controller.setProperty("onlinePosters", true));
            service->ready(id, jpeg.data());
            QCOMPARE(saved().value("thumbnailKind").toString(), "poster");
            QCOMPARE(QUrl(saved().value("thumbnail").toString()).toLocalFile(), poster);
            QCOMPARE(QImage(poster).size(), image.size());
            image.fill(Qt::red);
            const auto custom = directory.filePath("local.png");
            QVERIFY(image.save(custom));
            controller.setLibraryArtwork(id, QUrl::fromLocalFile(custom));
            service->ready(id, "late reply");
            QCOMPARE(saved().value("thumbnailKind").toString(), "custom");
            QVERIFY(saved().value("hasPoster").toBool());
            controller.resetLibraryArtwork(id);
            QCOMPARE(saved().value("thumbnailKind").toString(), "poster");
            QCOMPARE(QImage(poster).size(), image.size());
        }
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy ready(&controller, &ApplicationController::workerReady);
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            QVERIFY(controller.property("onlinePosters").toBool());
            controller.setOnlinePosters(false);
            QCOMPARE(controller.savedStreams().first().toMap().value("thumbnailKind").toString(),
                     "poster");
            controller.removeLibraryEntry(id);
            QTRY_VERIFY_WITH_TIMEOUT(controller.savedStreams().isEmpty(), 5000);
            QVERIFY(!QFile::exists(poster));
        }
    }
    void backfillsLegacyTitlesWithoutReplacingExplicitFrameChoices() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        seed(directory.path(),
             {QVariantMap{{"id", id},
                          {"name", "Dune"},
                          {"artworkMode", "frame"},
                          {"thumbnailKind", "frame"},
                          {"frameRequested", true}},
              QVariantMap{
                  {"id", "pending"}, {"name", "Unconfirmed title"}, {"awaitingFileList", true}},
              QVariantMap{{"id", "audio"}, {"name", "Music"}, {"hasVideo", false}},
              QVariantMap{{"id", "bad"}, {"name", "https://example.org/secret"}}});
        QImage frame(480, 270, QImage::Format_RGB32);
        frame.fill(Qt::red);
        QVERIFY(writeArtworkImage(ownedFramePath(directory.path(), id), frame));
        QImage poster(300, 450, QImage::Format_RGB32);
        poster.fill(Qt::blue);
        QBuffer jpeg;
        QVERIFY(jpeg.open(QIODevice::WriteOnly));
        QVERIFY(poster.save(&jpeg, "JPEG"));
        OfflinePosters network;
        {
            ApplicationController controller(nullptr, directory.path(), &network);
            QSignalSpy ready(&controller, &ApplicationController::workerReady);
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            auto saved = [&] { return controller.savedStreams().first().toMap(); };
            // A first launch with an injected transport needs no manual lookup.
            QVERIFY(controller.property("onlinePosters").toBool());
            QCOMPARE(saved().value("thumbnailKind").toString(), "frame");
            QVERIFY(!saved().value("frameUrl").toString().isEmpty());
            QVERIFY(saved().value("coverUrl").toString().isEmpty());
            QVERIFY(controller.posterBusy());
            QCOMPARE(network.requests.size(), 1);
            QCOMPARE(network.requests.first(), QUrl("https://freeapi.pro/api/msearch?q=Dune"));
            auto* service = controller.findChild<PosterService*>();
            QVERIFY(service);
            service->ready(id, jpeg.data());
            QCOMPARE(saved().value("thumbnailKind").toString(), "poster");
            QVERIFY(saved().value("hasFrame").toBool());
            const auto posterUrl = saved().value("coverUrl").toString();
            const auto frameUrl = saved().value("frameUrl").toString();
            QVERIFY(!posterUrl.isEmpty() && !frameUrl.isEmpty() && posterUrl != frameUrl);
            QCOMPARE(saved().value("thumbnail").toString(), posterUrl);
            controller.setArtworkMode(id, "frame");
            QCOMPARE(saved().value("coverUrl").toString(), posterUrl);
            QCOMPARE(saved().value("thumbnail").toString(), frameUrl);
            QCOMPARE(saved().value("thumbnailKind").toString(), "frame");
            service->ready(id, jpeg.data());
            QCOMPARE(saved().value("thumbnailKind").toString(), "frame");
        }
        {
            ApplicationController controller(nullptr, directory.path(), &network);
            QSignalSpy ready(&controller, &ApplicationController::workerReady);
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            controller.findPosters();
            QCOMPARE(network.requests.size(), 1);
            QCOMPARE(controller.savedStreams().first().toMap().value("thumbnailKind").toString(),
                     "frame");
            controller.setArtworkMode(id, "cover");
            QCOMPARE(controller.savedStreams().first().toMap().value("thumbnailKind").toString(),
                     "poster");
        }
    }
    void switchesArtworkOfflineAndPurgesOnlyOwnedFiles() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        const auto root = directory.filePath("cache/torrents/" + id);
        const auto data = root + "/data";
        QVERIFY(QDir().mkpath(data + "/clips"));
        QFile marker(root + "/.retained");
        QVERIFY(marker.open(QIODevice::WriteOnly));
        QCOMPARE(marker.write(id.toUtf8()), id.size());
        marker.close();
        QFile video(data + "/clips/short.avi");
        QVERIFY(video.open(QIODevice::WriteOnly));
        QCOMPARE(video.write("payload"), 7);
        video.close();
        seed(directory.path(), {QVariantMap{{"id", id},
                                            {"name", "My film"},
                                            {"savePath", data},
                                            {"fileName", "clips/short.avi"},
                                            {"total", 12345},
                                            {"thumbnailKind", "frame"}}});
        const auto legacy = directory.filePath("thumbnails/" + id + ".png");
        const auto frame = ownedFramePath(directory.path(), id);
        const auto cover = ownedThumbnailPath(directory.path(), id);
        const auto input = directory.filePath("chosen.png");
        QImage still(64, 32, QImage::Format_RGB32);
        still.fill(Qt::blue);
        QVERIFY(writeArtworkImage(legacy, still));
        QImage custom(40, 80, QImage::Format_RGB32);
        custom.fill(Qt::red);
        QVERIFY(custom.save(input));
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy ready(&controller, &ApplicationController::workerReady);
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            controller.setGeneratePreviews(false);
            auto saved = [&] { return controller.savedStreams().first().toMap(); };
            QCOMPARE(saved().value("fileName").toString(), "clips/short.avi");
            QCOMPARE(saved().value("total").toInt(), 12345);
            QCOMPARE(saved().value("artworkMode").toString(), "frame");
            QCOMPARE(saved().value("thumbnailKind").toString(), "frame");
            QVERIFY(saved().value("hasFrame").toBool());
            QVERIFY(!QFile::exists(legacy));
            QCOMPARE(QImage(frame), still);
            controller.setArtworkMode(id, "frame");
            controller.setOnlinePosters(true);
            QCOMPARE(saved().value("thumbnailKind").toString(), "frame");
            controller.setOnlinePosters(false);
            controller.setLibraryArtwork(id, QUrl::fromLocalFile(input));
            QCOMPARE(saved().value("artworkMode").toString(), "cover");
            QCOMPARE(saved().value("thumbnailKind").toString(), "custom");
            QCOMPARE(QUrl(saved().value("thumbnail").toString()).toLocalFile(), cover);
            QVERIFY(saved().value("hasFrame").toBool());
            const auto posterUrl = saved().value("coverUrl").toString();
            const auto frameUrl = saved().value("frameUrl").toString();
            QVERIFY(!posterUrl.isEmpty() && !frameUrl.isEmpty() && posterUrl != frameUrl);
            QCOMPARE(saved().value("thumbnail").toString(), posterUrl);
            controller.setArtworkMode(id, "frame");
            QCOMPARE(saved().value("coverUrl").toString(), posterUrl);
            QCOMPARE(saved().value("thumbnail").toString(), frameUrl);
            QVERIFY(controller.error().isEmpty());
            QCOMPARE(QUrl(saved().value("thumbnail").toString()).toLocalFile(), frame);
            QVERIFY(saved().value("hasCustomCover").toBool());
        }
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy ready(&controller, &ApplicationController::workerReady);
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            auto saved = [&] { return controller.savedStreams().first().toMap(); };
            QCOMPARE(saved().value("thumbnailKind").toString(), "frame");
            QCOMPARE(QImage(frame), still);
            controller.setArtworkMode(id, "cover");
            QCOMPARE(saved().value("thumbnailKind").toString(), "custom");
            QCOMPARE(QImage(cover).pixelColor(0, 0), QColor(Qt::red));
            controller.refreshPreview(id);
            QVERIFY(!controller.error().isEmpty());
            QCOMPARE(saved().value("thumbnailKind").toString(), "custom");
            controller.clearError();
            controller.resetLibraryArtwork(id);
            QCOMPARE(saved().value("thumbnailKind").toString(), "none");
            QVERIFY(!saved().value("hasCustomCover").toBool());
            QVERIFY(!QFile::exists(cover));
            QCOMPARE(QImage(frame), still);
            QVERIFY(saved().value("available").toBool());
            controller.enqueue(id, 0);
            controller.clearDownload(id);
            QTRY_VERIFY_WITH_TIMEOUT(!saved().value("available").toBool(), 5000);
            QVERIFY(!QFileInfo::exists(root));
            QCOMPARE(controller.queue().size(), 1);
            QCOMPARE(QImage(frame), still);
            QVERIFY(!QFileInfo::exists(cover));
            controller.removeLibraryEntry(id);
            QTRY_VERIFY_WITH_TIMEOUT(controller.savedStreams().isEmpty(), 5000);
            QVERIFY(controller.queue().isEmpty());
            QVERIFY(!QFile::exists(frame));
            QVERIFY(!QFile::exists(cover));
            QCOMPARE(QImage(input), custom);
        }
    }
    void missingFrameFallsBackToRetainedCover() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        seed(directory.path(), {QVariantMap{{"id", id},
                                            {"name", "My film"},
                                            {"thumbnailKind", "frame"},
                                            {"artworkMode", "frame"},
                                            {"hasCustomCover", true},
                                            {"hasFrame", true}}});
        const auto cover = ownedThumbnailPath(directory.path(), id);
        QImage custom(64, 32, QImage::Format_RGB32);
        custom.fill(Qt::green);
        QVERIFY(writeArtworkImage(cover, custom));
        ApplicationController controller(nullptr, directory.path());
        QSignalSpy ready(&controller, &ApplicationController::workerReady);
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
        const auto saved = controller.savedStreams().first().toMap();
        QCOMPARE(saved.value("thumbnailKind").toString(), "custom");
        QVERIFY(!saved.value("hasFrame").toBool());
        QCOMPARE(QImage(cover), custom);
        controller.setArtworkMode(id, "cover");
        controller.setGeneratePreviews(false);
        controller.setGeneratePreviews(true);
        QCOMPARE(controller.savedStreams().first().toMap().value("artworkMode").toString(),
                 "cover");
    }
    void preparesPreviewWithoutLaunchingPlayer() {
        QTemporaryDir directory;
        const auto vlc = directory.filePath("vlc.exe");
        QFile player(vlc);
        QVERIFY(QFile::copy(QCoreApplication::applicationFilePath(), player.fileName()));
        seed(directory.path());
        {
            SessionStore store(directory.filePath("sessions.sqlite"));
            QVERIFY(store.put("vlcPath", vlc));
        }
        const auto torrent = directory.filePath("preview.torrent");
        QFile metadata(torrent);
        QVERIFY(metadata.open(QIODevice::WriteOnly));
        metadata.write(
            "d4:infod6:lengthi255946e4:name11:preview.avi12:piece lengthi262144e6:pieces20:");
        metadata.write(QByteArray(20, '\0'));
        metadata.write("ee");
        metadata.close();
        ApplicationController controller(nullptr, directory.path());
        QSignalSpy ready(&controller, &ApplicationController::workerReady);
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
        controller.openTorrent(QUrl::fromLocalFile(torrent));
        QTRY_VERIFY_WITH_TIMEOUT(!controller.sessions().isEmpty(), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(controller.sessions().first().toMap().value("selected").toInt(),
                                  0, 10000);
        QVERIFY(!controller.sessions().first().toMap().value("vlcRunning").toBool());
        QCOMPARE(controller.history().size(), 1);
        QCOMPARE(controller.history().first().toMap().value("fileIndex", -1).toInt(), 0);
        QVERIFY(controller.savedStreams().isEmpty());
    }
    void unavailableUpdateKeepsActiveAndPausedSessions() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        seed(directory.path());
        {
            SessionStore store(directory.filePath("sessions.sqlite"));
            QVERIFY(store.put("generatePreviews", false));
        }
        const auto torrent = directory.filePath("update.torrent");
        QFile metadata(torrent);
        QVERIFY(metadata.open(QIODevice::WriteOnly));
        metadata.write(
            "d4:infod6:lengthi255946e4:name11:preview.avi12:piece lengthi262144e6:pieces20:");
        metadata.write(QByteArray(20, '\0'));
        metadata.write("ee");
        metadata.close();
        QString id;
        {
            ApplicationController controller(nullptr, directory.path());
            QSignalSpy ready(&controller, &ApplicationController::workerReady);
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            controller.openTorrent(QUrl::fromLocalFile(torrent));
            QTRY_COMPARE_WITH_TIMEOUT(controller.sessions().size(), 1, 10000);
            id = controller.sessions().first().toMap().value("id").toString();
            controller.clearError();
            QVERIFY(controller.updateMode() != "velopack");
            const auto status = controller.updateMessage();
            controller.checkUpdates();
            controller.downloadUpdate();
            controller.installUpdate();
            QCOMPARE(controller.updateMessage(), status);
            QVERIFY(!controller.updateBusy());
            QVERIFY(!controller.updateReady());
            QVERIFY(controller.availableVersion().isEmpty());
            QVERIFY(controller.error().isEmpty());
            QCOMPARE(controller.sessions().size(), 1);
            controller.pause(id, true);
            QTRY_VERIFY_WITH_TIMEOUT(
                controller.sessions().first().toMap().value("state").toString().contains(
                    "pause", Qt::CaseInsensitive),
                3000);
            controller.installUpdate();
            QVERIFY(controller.error().isEmpty());
            QCOMPARE(controller.sessions().first().toMap().value("id").toString(), id);
        }
        SessionStore store(directory.filePath("sessions.sqlite"));
        QCOMPARE(store.get("history").toList().size(), 1);
        QCOMPARE(store.get("history").toList().first().toMap().value("id").toString(), id);
    }
    void defaultsLeaveTheSystemNetworkAlone() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        seed(directory.path());
        ApplicationController controller(nullptr, directory.path());
        QSignalSpy ready(&controller, &ApplicationController::workerReady);
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
        QVERIFY(!controller.property("cloudflareEnabled").toBool());
        controller.refreshCloudflare();
        QVERIFY(controller.cloudflareStatus().isEmpty());
        QVERIFY(!controller.cloudflareBusy());
        QVERIFY(controller.connectionLimit() >= 100 && controller.connectionLimit() <= 400);
        QCOMPARE(controller.streamAheadMiB(), 256);
        QCOMPARE(controller.seedMinutes(), 0);
        QCOMPARE(controller.uploadLimitKiB(), 256);
        QVERIFY(!controller.property("cacheLimitGiB").isValid());
    }
    void playerArgumentsUseDedicatedInstances() {
        QTemporaryDir directory;
        const auto vlc = directory.filePath("vlc.exe");
        QFile file(vlc);
        QVERIFY(QFile::copy(QCoreApplication::applicationFilePath(), file.fileName()));
        QVERIFY(validPlayer(vlc));
        const auto other = directory.filePath("Other Player.exe");
        QVERIFY(!validPlayer(other));
        QVERIFY(QFile::copy(QCoreApplication::applicationFilePath(), other));
        QVERIFY(validPlayer(other));
        QVERIFY(!validPlayer(directory.filePath("cmd.exe")));
        const QUrl url("http://127.0.0.1:1234/stream?token=test");
        QCOMPARE(playerArguments(other, url), QStringList{url.toString(QUrl::FullyEncoded)});
        QVERIFY(playerArguments(vlc, url).contains("--no-one-instance"));
        QVERIFY(playerArguments(vlc, url, 125).contains("--start-time=125"));
        QVERIFY(playerArguments(vlc, url, -10).contains("--start-time=0"));
        QVERIFY(playerArguments("mpv.exe", url).contains("--keep-open=no"));
        QVERIFY(playerArguments("mpc-hc64.exe", url).contains("/new"));
        QCOMPARE(playerArguments(vlc, url).last(), url.toString(QUrl::FullyEncoded));
    }
    void storageChangesWaitForAcceptanceAndFailedPurgeKeepsHistory() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        seed(directory.path(), {QVariantMap{{"id", "../outside"}, {"name", "Old entry"}}});
        ApplicationController controller(nullptr, directory.path());
        QSignalSpy ready(&controller, &ApplicationController::workerReady);
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
        const QString original = controller.cachePath();
        const auto nested = QDir(original).filePath("torrents/nested");
        QVERIFY(QDir().mkpath(nested));
        controller.setCachePath(QUrl::fromLocalFile(nested));
        QTRY_VERIFY_WITH_TIMEOUT(!controller.error().isEmpty(), 3000);
        QCOMPARE(controller.cachePath(), original);
        controller.clearError();
        const auto next = directory.filePath("other-drive");
        QVERIFY(QDir().mkpath(next));
        controller.setCachePath(QUrl::fromLocalFile(next));
        QTRY_COMPARE_WITH_TIMEOUT(controller.cachePath(), QFileInfo(next).canonicalFilePath(),
                                  3000);
        controller.enqueue("../outside", 2);
        controller.removeLibraryEntry("../outside");
        QTRY_VERIFY_WITH_TIMEOUT(!controller.error().isEmpty(), 3000);
        QCOMPARE(controller.history().size(), 1);
        QCOMPARE(controller.queue().size(), 1);
    }
};
QTEST_MAIN(ControllerTests)
#include "controller_tests.moc"
