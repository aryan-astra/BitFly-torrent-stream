#include "../src/app/Platform.h"
#include "../src/app/SessionStore.h"
#include "../src/app/SubtitleTracks.h"
#include "../src/app/ThumbnailArt.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

using namespace bitfly;

class AppTests final : public QObject {
    Q_OBJECT
    static bool writeFile(const QString& path, const QByteArray& content) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
    }

  private slots:
    void passesSubtitlesAsSeparatePlayerArguments() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("Selected + one & two.srt");
        QVERIFY(writeFile(path, "1\n00:00:00,010 --> 00:00:02,000\nHere\n"));
        const auto native = QDir::toNativeSeparators(path);
        const QUrl url("http://127.0.0.1:4001/episode%201");
        const auto stream = url.toString(QUrl::FullyEncoded);
        const auto vlc = playerArguments("VLC.exe", url, 20, path);
        QVERIFY(vlc.contains("--start-time=20"));
        QVERIFY(vlc.contains("--sub-file=" + native));
        QCOMPARE(vlc.last(), stream);
        const auto mpv = playerArguments("mpv.exe", url, 0, path);
        QCOMPARE(mpv.mid(mpv.size() - 3), (QStringList{"--sub-file=" + native, "--", stream}));
        for (const auto& player : {"mpc-hc64.exe", "mpc-be.exe"}) {
            QVERIFY(playerSupportsSubtitles(player));
            QCOMPARE(playerArguments(player, url, 0, path),
                     (QStringList{"/new", "/close", "/sub", native, stream}));
        }
        QVERIFY(!playerSupportsSubtitles("other.exe"));
        QCOMPARE(playerArguments("other.exe", url, 0, path), QStringList{stream});
        QCOMPARE(playerArguments("vlc.exe", url, 0, "https://example.org/sub.srt"),
                 playerArguments("vlc.exe", url));
        QVERIFY(playerArguments("vlc.exe", QUrl("http://example.org/"), 0, path).isEmpty());
        QVERIFY(QFile::remove(path));
        QCOMPARE(playerArguments("vlc.exe", url, 0, path), playerArguments("vlc.exe", url));
    }

    void findsOnlyMatchingSidecarsAndPrefersRequestedLanguage() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto video = directory.filePath("[Series].S01E01.mkv");
        const QByteArray cue = "1\r\n00:00:00,000 --> 00:00:01,000\r\nHello\r\n";
        QVERIFY(writeFile(directory.filePath("[Series].S01E010.srt"), cue));
        QVERIFY(writeFile(directory.filePath("[Series].S01E01.Part2.srt"), cue));
        QVERIFY(writeFile(directory.filePath("[Series].S01E01.srt"), QByteArray(1024, '\0')));
        QVERIFY(writeFile(directory.filePath("[Series].S01E01.en.vtt"), "WEBVTT\n\n"));
        QVERIFY(localSubtitlePath(video, "en").isEmpty());
        const auto fallback = directory.filePath("[Series].S01E01.srt");
        QVERIFY(writeFile(fallback, cue));
        QCOMPARE(localSubtitlePath(video, "en"), fallback);
        const auto hindi = directory.filePath("[Series].S01E01.hi.ass");
        QVERIFY(
            writeFile(hindi, "[Script Info]\n[Events]\nDialogue: 0,0:00:00.01,0:00:02.00,Here\n"));
        QCOMPARE(localSubtitlePath(video, "hi"), hindi);
        QVERIFY(QDir(directory.path()).mkdir("Subs"));
        const auto english = directory.filePath("Subs/[Series].S01E01.eng.sdh.vtt");
        QVERIFY(writeFile(english, "WEBVTT\n\n00:01.100 --> 00:02.200\nHello\n"));
        QCOMPARE(localSubtitlePath(video, "en"), english);
        QCOMPARE(localSubtitlePath(video, "fr"), fallback);
        QVERIFY(!validSubtitleFile("relative.srt"));
        QVERIFY(!validSubtitleFile("//server/share/untrusted.srt"));
    }

    void recognizesEmbeddedTracksInCachedHeadersAndVlcStatus() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto video = directory.filePath("video.mkv");
        const auto ebml = QByteArray::fromHex("1a45dfa3");
        QVERIFY(writeFile(video, ebml + "title S_TEXT/UTF8"));
        QVERIFY(!hasEmbeddedSubtitle(video));
        QVERIFY(writeFile(video, ebml + QByteArray::fromHex("868b") + "S_TEXT/UTF8"));
        QVERIFY(hasEmbeddedSubtitle(video));
        const auto mp4 = directory.filePath("video.mp4");
        const auto handler = QByteArray::fromHex("0000001466747970") + QByteArray(300000, '\0') +
                             "hdlr" + QByteArray(8, '\0');
        QVERIFY(writeFile(mp4, handler + "vide"));
        QVERIFY(!hasEmbeddedSubtitle(mp4));
        QVERIFY(writeFile(mp4, handler + "sbtl"));
        QVERIFY(hasEmbeddedSubtitle(mp4));
        QJsonObject categories{{"meta", QJsonObject{{"Type", "Subtitle"}}},
                               {"Stream 0", QJsonObject{{"Type", "Video"}}}};
        const auto status = [&] {
            return QJsonObject{{"information", QJsonObject{{"category", categories}}}};
        };
        QVERIFY(!hasSubtitleTrack(status()));
        categories.insert("Stream 1", QJsonObject{{"Type", "Subtitle"}});
        QVERIFY(hasSubtitleTrack(status()));
    }

    void parsesStableVersions() {
        const auto release = stableVersion("1.2.3");
        QVERIFY(release);
        QCOMPARE((*release)[0], 1);
        QCOMPARE((*release)[1], 2);
        QCOMPARE((*release)[2], 3);
        const auto built = stableVersion("v0.12.4+build.7");
        QVERIFY(built);
        QCOMPARE((*built)[0], 0);
        QCOMPARE((*built)[1], 12);
        QCOMPARE((*built)[2], 4);
        QVERIFY(!stableVersion("1.2"));
        QVERIFY(!stableVersion("1.2.3-rc.1"));
        QVERIFY(!stableVersion("01.2.3"));
        QVERIFY(!stableVersion("1.2.2147483648"));
        QVERIFY(!stableVersion("1.2.3+.."));
        QVERIFY(!stableVersion("1.2.3+build..7"));
    }

    void sessionStorePersistsValues() {
        QVERIFY2(QSqlDatabase::isDriverAvailable("QSQLITE"),
                 "Required Qt SQLite plugin is missing");
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath("settings.sqlite");
        {
            SessionStore store(path);
            QVERIFY2(store.error().isEmpty(), qPrintable(store.error()));
            QVERIFY(store.put("cacheLimit", 12));
            QVERIFY(store.put("advanced", true));
            QVERIFY(store.put("vlcPath", QStringLiteral("C:/Apps/VLC/vlc.exe")));
            QCOMPARE(store.get("cacheLimit").toInt(), 12);
            QCOMPARE(store.get("missing", QStringLiteral("fallback")).toString(),
                     QStringLiteral("fallback"));
        }
        {
            SessionStore store(path);
            QVERIFY2(store.error().isEmpty(), qPrintable(store.error()));
            QCOMPARE(store.get("cacheLimit").toInt(), 12);
            QVERIFY(store.get("advanced").toBool());
            QCOMPARE(store.get("vlcPath").toString(), QStringLiteral("C:/Apps/VLC/vlc.exe"));
            QVERIFY(store.put("cacheLimit", 16));
            QCOMPARE(store.get("cacheLimit").toInt(), 16);
            QVERIFY(store.putMany({{"cacheLimit", 20}, {"advanced", false}}));
            QCOMPARE(store.get("cacheLimit").toInt(), 20);
            QVERIFY(!store.get("advanced").toBool());
        }
    }
    void refusesFutureSchemaWithoutChangingIt() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("future.sqlite");
        const auto connection = QUuid::createUuid().toString();
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.exec("PRAGMA user_version=99"));
        }
        QSqlDatabase::removeDatabase(connection);
        {
            SessionStore store(path);
            QVERIFY(!store.error().isEmpty());
            QVERIFY(!store.put("test", true));
        }
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.exec("PRAGMA user_version"));
            QVERIFY(q.next());
            QCOMPARE(q.value(0).toInt(), 99);
            QVERIFY(q.exec("SELECT count(*) FROM sqlite_master WHERE name='settings'"));
            QVERIFY(q.next());
            QCOMPARE(q.value(0).toInt(), 0);
        }
        QSqlDatabase::removeDatabase(connection);
    }

    void refusesWritesAfterCorruptSetting_data() {
        QTest::addColumn<QByteArray>("corrupt");
        QTest::newRow("truncated-json") << QByteArray("{");
        QTest::newRow("non-object") << QByteArray("[]");
        QTest::newRow("missing-value") << QByteArray("{}");
    }

    void refusesWritesAfterCorruptSetting() {
        QFETCH(QByteArray, corrupt);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("corrupt-setting.sqlite");
        {
            SessionStore store(path);
            QVERIFY(store.putMany(
                {{"queue", QVariantList{QStringLiteral("saved media")}}, {"advanced", true}}));
            QVERIFY(store.put("nullable", QVariant()));
            QVERIFY(store.get("nullable").isNull());
            QVERIFY(store.error().isEmpty());
        }
        const auto connection = QUuid::createUuid().toString();
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.prepare("UPDATE settings SET value=? WHERE key='queue'"));
            q.addBindValue(corrupt);
            QVERIFY(q.exec());
            QCOMPARE(q.numRowsAffected(), 1);
        }
        QSqlDatabase::removeDatabase(connection);
        {
            SessionStore store(path);
            QVERIFY(store.error().isEmpty());
            QVERIFY(store.get("queue", QVariantList{}).toList().isEmpty());
            QVERIFY2(!store.error().isEmpty(),
                     "Corrupt stored JSON must not silently use defaults.");
            QVERIFY(!store.putMany({{"queue", QVariantList{}}, {"advanced", false}}));
        }
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.exec("SELECT value FROM settings WHERE key='queue'"));
            QVERIFY(q.next());
            QCOMPARE(q.value(0).toByteArray(), corrupt);
            QVERIFY(q.exec("SELECT value FROM settings WHERE key='advanced'"));
            QVERIFY(q.next());
            QCOMPARE(q.value(0).toByteArray(), QByteArray("{\"value\":true}"));
        }
        QSqlDatabase::removeDatabase(connection);
    }

    void failedInitializationPreservesSchemaVersion() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("conflicting-schema.sqlite");
        const auto connection = QUuid::createUuid().toString();
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.exec("CREATE TABLE sentinel(id INTEGER)"));
            QVERIFY(q.exec("CREATE INDEX settings ON sentinel(id)"));
        }
        QSqlDatabase::removeDatabase(connection);
        {
            SessionStore store(path);
            QVERIFY(!store.error().isEmpty());
            QVERIFY(!store.put("queue", QVariantList{}));
        }
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.exec("PRAGMA user_version"));
            QVERIFY(q.next());
            QCOMPARE(q.value(0).toInt(), 0);
        }
        QSqlDatabase::removeDatabase(connection);
    }

    void storesArtworkSeparatelyUnderOwnedPaths() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto cover = ownedThumbnailPath(directory.path(), "../outside");
        const auto frame = ownedFramePath(directory.path(), "../outside");
        const auto poster = ownedPosterPath(directory.path(), "../outside");
        for (const auto& path : {cover, frame, poster})
            QCOMPARE(QFileInfo(path).absolutePath(), directory.filePath("thumbnails"));
        QVERIFY(cover != frame && frame != poster && cover != poster);
        QImage image(32, 64, QImage::Format_RGB32);
        image.fill(Qt::cyan);
        QVERIFY(writeArtworkImage(cover, image));
        QCOMPARE(QImage(cover), image);
        QVERIFY(!writePoster(poster, {}));
        QVERIFY(!QFileInfo::exists(poster));
    }
};

QTEST_MAIN(AppTests)
#include "app_tests.moc"
