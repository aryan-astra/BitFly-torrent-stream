#include "app/SubtitleService.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

using namespace bitfly;
namespace {
const QByteArray srt = "1\r\n00:00:00,250 --> 00:00:01,500\r\nTest caption\r\n";
const QUrl fileUrl("https://files.thesubtitledb.org/get/test_token-234");

QJsonObject release(qint64 id, const QString& name, QString language = "en", int cues = 350) {
    return {{"id", id},
            {"release_name", name},
            {"language", language},
            {"cues", cues},
            {"format", "srt"},
            {"download_url", "https://api.thesubtitledb.org/get/" + QString::number(id)}};
}

QByteArray catalog(QJsonArray rows = {release(17, "Orbit.2020")}, QString title = "Orbit",
                   QString type = "movie", int year = 2020) {
    QJsonObject info{{"name", title}, {"media_type", type}, {"year", year}};
    return QJsonDocument(QJsonObject{{"title", info}, {"subtitles", QJsonObject{{"items", rows}}}})
        .toJson();
}

struct Response {
    QByteArray data;
    int status = 200;
    QUrl redirect;
};

class Reply final : public QNetworkReply {
  public:
    Reply(Response response, QObject* parent)
        : QNetworkReply(parent), m_data(std::move(response.data)) {
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, response.status);
        setAttribute(QNetworkRequest::RedirectionTargetAttribute, response.redirect);
        open(ReadOnly);
        QTimer::singleShot(0, this, [this] {
            if (!isFinished())
                emit readyRead();
            if (!isFinished()) {
                setFinished(true);
                emit finished();
            }
        });
    }
    void abort() override {
        setError(OperationCanceledError, "aborted");
        setFinished(true);
        emit finished();
    }
    qint64 bytesAvailable() const override {
        return m_data.size() + QNetworkReply::bytesAvailable();
    }
    qint64 readData(char* target, qint64 length) override {
        if (m_data.isEmpty())
            return -1;
        auto count = qMin(length, qint64(m_data.size()));
        memcpy(target, m_data.constData(), size_t(count));
        m_data.remove(0, count);
        return count;
    }

  private:
    QByteArray m_data;
};

class Network final : public QNetworkAccessManager {
  public:
    QList<QNetworkRequest> requests;
    QList<Response> responses;
    QNetworkReply* createRequest(Operation, const QNetworkRequest& request, QIODevice*) override {
        requests.append(request);
        return new Reply(responses.isEmpty() ? Response{{}, 500} : responses.takeFirst(), this);
    }
};

class SubtitleTests final : public QObject {
    Q_OBJECT
    QTemporaryDir cache;
    Network network;
    SubtitleService service{network, cache.path()};

  private slots:
    void init() {
        QVERIFY(cache.isValid());
        service.cancel();
        network.requests.clear();
        network.responses.clear();
        for (const auto& file : QDir(cache.path()).entryList(QDir::Files))
            QVERIFY(QFile::remove(cache.filePath(file)));
    }

    void onlyCleanTitlesAndExplicitLanguage() {
        for (const auto* invalid :
             {"", "C:\\Private\\Orbit.mkv", "https://example.com/foo", "magnet:?xt=urn:btih:123",
              "Orbit Season 2", "../secret", "1bcdef0123456789abcdef0123456789abcdef01"}) {
            service.search(invalid, "en", true);
            QVERIFY(!service.busy());
            QVERIFY(!service.message().isEmpty());
        }
        service.search("Orbit", "en&private", true);
        QVERIFY(network.requests.isEmpty());
    }

    void episodeRankingDownloadAndOfflineReuse() {
        auto bad = release(6, "Orbit.S02E03");
        bad["download_url"] = "https://example.org/secret";
        auto wrongFormat = release(7, "Orbit.S02E03");
        wrongFormat["format"] = "zip";
        const auto rows = QJsonArray{release(1, "Orbit.S02E03.DVDRip", "en", 700),
                                     release(2, "Orbit.S02E04.1080p.BluRay"),
                                     release(3, "Orbit.S02E03", "fr"),
                                     release(4200000000LL, "Orbit.S02E03.1080p.BluRay"),
                                     release(1, "Duplicate"),
                                     bad,
                                     wrongFormat};
        network.responses = {{catalog(rows, "Orbit", "tv")}, {{}, 302, fileUrl}, {srt}};
        const auto media = "Orbit.S02E03.1080p.BluRay-Private.mkv";
        QSignalSpy ready(&service, &SubtitleService::ready);
        bool idleBeforeReady = false;
        auto connection = connect(&service, &SubtitleService::changed, &service, [&] {
            if (!service.busy() && ready.isEmpty())
                idleBeforeReady = true;
        });
        service.search(media, "en", true);
        QTRY_VERIFY(!service.busy());
        disconnect(connection);
        QVERIFY(!idleBeforeReady);
        QCOMPARE(ready.size(), 1);
        QCOMPARE(service.results().size(), 2);
        QCOMPARE(network.requests.size(), 3);
        const auto search = network.requests.first().url();
        QCOMPARE(search.path(), "/v1/by-title/season/2/episode/3");
        QCOMPARE(QUrlQuery(search).queryItemValue("q"), "Orbit");
        QCOMPARE(QUrlQuery(search).queryItemValue("lang"), "en");
        QVERIFY(!search.toString().contains("Private"));
        QCOMPARE(network.requests.at(1).url().path(), "/get/4200000000");
        QCOMPARE(network.requests.last().url(), fileUrl);
        for (const auto& request : network.requests) {
            QCOMPARE(request.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt(),
                     int(QNetworkRequest::ManualRedirectPolicy));
            QCOMPARE(request.attribute(QNetworkRequest::CookieLoadControlAttribute).toInt(),
                     int(QNetworkRequest::Manual));
        }
        QFile saved(ready.first().first().toString());
        QVERIFY(!saved.fileName().contains("Orbit"));
        QVERIFY(saved.fileName().endsWith(".srt"));
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QCOMPARE(saved.readAll(), srt);
        saved.close();
        service.search(media, "en", true);
        QCOMPARE(ready.size(), 2);
        QCOMPARE(network.requests.size(), 3);
        QVERIFY(saved.open(QIODevice::WriteOnly));
        saved.write("<html>Error</html>");
        saved.close();
        service.search(media, "en", true);
        QTRY_VERIFY(!service.busy());
        QCOMPARE(ready.size(), 2);
        QCOMPARE(network.requests.size(), 4);
    }

    void manualSelectionAndCancellation() {
        network.responses = {{catalog()}, {srt}, {catalog()}, {srt}};
        QSignalSpy ready(&service, &SubtitleService::ready);
        service.search("Orbit.2020.mp4", "en", false);
        QTRY_VERIFY(!service.busy());
        QCOMPARE(service.results().size(), 1);
        service.download(-1);
        service.download(1);
        QCOMPARE(network.requests.size(), 1);
        service.download(0);
        service.cancel();
        QVERIFY(service.results().isEmpty());
        service.search("Orbit.2020.mp4", "en", false);
        QTRY_VERIFY(!service.busy());
        QVERIFY(ready.isEmpty());
        service.download(0);
        QTRY_COMPARE(ready.size(), 1);
        QCOMPARE(network.requests.size(), 4);
    }

    void rejectsWrongMatches() {
        for (const auto& response :
             {catalog(), catalog({release(10, "Wrong")}, "Other", "movie", 2021),
              catalog({release(11, "Wrong")}, "Orbit", "tv", 2021)}) {
            network.responses = {{response}};
            service.search("Orbit.2021.mkv", "en", true);
            QTRY_VERIFY(!service.busy());
            QVERIFY(service.results().isEmpty());
        }
        QCOMPARE(network.requests.size(), 3);
    }

    void boundsCacheWithoutRemovingOtherFiles() {
        for (int i = 0; i < 65; ++i) {
            const auto file = QString("tsdb-%1-17.srt").arg(i, 64, 16, QChar('0'));
            QFile old(cache.filePath(file));
            QVERIFY(old.open(QIODevice::WriteOnly));
            old.write(srt);
        }
        QFile unrelated(cache.filePath("tsdb-personal.srt"));
        QVERIFY(unrelated.open(QIODevice::WriteOnly));
        unrelated.close();
        network.responses = {{catalog()}, {srt}};
        QSignalSpy ready(&service, &SubtitleService::ready);
        service.search("Orbit.2020.mp4", "en", true);
        QTRY_COMPARE(ready.size(), 1);
        QVERIFY(unrelated.exists());
        QVERIFY(QFile::exists(ready.first().first().toString()));
        QCOMPARE(QDir(cache.path()).entryList(QDir::Files).size(), 65);
    }

    void rejectsInvalidAndOversizedFiles() {
        QSignalSpy ready(&service, &SubtitleService::ready);
        for (const auto& data :
             {QByteArray("<html>no</html>"), QByteArray("PK\x03\x04") + srt, srt + '\0',
              srt + '\xFF', srt + QByteArray(2 * 1024 * 1024, ' ')}) {
            network.responses = {{catalog()}, {data}};
            service.search("Orbit.2020.mkv", "en", true);
            QTRY_VERIFY(!service.busy());
            QVERIFY(!service.message().isEmpty());
            QVERIFY(ready.isEmpty());
        }
        QVERIFY(QDir(cache.path()).entryList(QDir::Files).isEmpty());
    }

    void refusesUntrustedRedirects() {
        for (const auto* target :
             {"file:///secret", "http://files.thesubtitledb.org/get/test",
              "https://files.thesubtitledb.org.evil.test/get/test",
              "https://files.thesubtitledb.org/get/../secret", "https://127.0.0.1/get/file"}) {
            network.requests.clear();
            network.responses = {{catalog()}, {{}, 302, QUrl(target)}};
            service.search("Orbit.2020.mkv", "en", true);
            QTRY_VERIFY(!service.busy());
            QCOMPARE(network.requests.size(), 2);
        }
    }

    void liveProvider() {
        if (qgetenv("BITFLY_TEST_SUBTITLE_NETWORK") != "1")
            QSKIP("Set BITFLY_TEST_SUBTITLE_NETWORK for the opt-in provider smoke test.");
        QNetworkAccessManager internet;
        SubtitleService online(internet, cache.path());
        QSignalSpy ready(&online, &SubtitleService::ready);
        online.search("Big.Buck.Bunny.2008.mkv", "en", true);
        QTRY_VERIFY_WITH_TIMEOUT(!online.busy(), 25000);
        QVERIFY2(ready.size() == 1, qPrintable(online.message()));
        QVERIFY(QFile::exists(ready.first().first().toString()));
    }
};
} // namespace

QTEST_GUILESS_MAIN(SubtitleTests)
#include "subtitle_tests.moc"
