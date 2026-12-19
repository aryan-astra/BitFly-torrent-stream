#include "app/PosterService.h"
#include <QBuffer>
#include <QImage>
#include <QNetworkReply>
#include <QSignalSpy>
#include <QTest>

using namespace bitfly;
namespace {
const QByteArray catalog = "{\"success\":true,\"results\":["
                           "{\"title\":\"Dune: Part "
                           "Two\",\"year\":2024,\"type\":\"Movie\",\"poster\":\"https://"
                           "m.media-amazon.com/images/M/B.jpg\"},"
                           "{\"title\":\"Dune\",\"year\":2021,\"type\":\"Movie\",\"poster\":"
                           "\"https://m.media-amazon.com/images/M/new.jpg\"},"
                           "{\"title\":\"Dune\",\"year\":1984,\"type\":\"Movie\",\"poster\":"
                           "\"https://m.media-amazon.com/images/M/old.jpg\"},"
                           "{\"title\":\"Dune\",\"year\":2000,\"type\":\"TV Mini "
                           "Series\",\"poster\":\"https://m.media-amazon.com/images/M/series.jpg\"}"
                           "]}";

class Reply final : public QNetworkReply {
  public:
    Reply(QByteArray bytes, int status, QObject* parent)
        : QNetworkReply(parent), m_data(std::move(bytes)) {
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, status);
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
    QList<QByteArray> responses;
    QList<int> statuses;
    QNetworkReply* createRequest(Operation, const QNetworkRequest& request, QIODevice*) override {
        requests.append(request);
        return new Reply(responses.isEmpty() ? QByteArray{} : responses.takeFirst(),
                         statuses.isEmpty() ? 200 : statuses.takeFirst(), this);
    }
};
} // namespace

class PosterTests final : public QObject {
    Q_OBJECT
  private slots:
    void extractsOnlyTheTitle() {
        auto query = posterQuery("[Group] Breaking.Bad.S05E03.Pilot.1080p.WEB-DL.mkv");
        QCOMPARE(query.title, "Breaking Bad");
        QVERIFY(query.series);
        query = posterQuery("Dune (1984) 2160p BluRay x265");
        QCOMPARE(query.title, "Dune");
        QCOMPARE(query.year, 1984);
        QVERIFY(!query.series);
        QCOMPARE(posterQuery("Back.to.the.Future.1985.mkv").title, "Back to the Future");
        QCOMPARE(posterQuery("1917 (2019)").title, "1917");
        QCOMPARE(posterQuery("1917 (2019)").year, 2019);
        QCOMPARE(posterQuery("शोले [1975] 720p").title, QStringLiteral("शोले"));
        QCOMPARE(posterQuery("Wall-E.2008.mp4").title, "Wall E");
        QCOMPARE(posterQuery("Dune [Source] WEBRip").title, "Dune");
        QVERIFY(posterQuery("The Wire Season 1").series);
        QCOMPARE(posterQuery("www.example.org - Panchayat S02 Hindi 1080p").title, "Panchayat");
        QCOMPARE(posterQuery("[Group] Dhurandhar Hindi (2025) [Source.com]").title, "Dhurandhar");
        QCOMPARE(posterQuery("Dune.2021.1080p.[site.com].mkv").title, "Dune");
        QCOMPARE(posterQuery("The Family Man COMPLETE Season 2 Hindi WEB-DL").title,
                 "The Family Man");
        QCOMPARE(posterQuery("The English Patient (1996) BluRay").title, "The English Patient");
        QCOMPARE(posterQuery("KGF Chapter 1 - Kannada WEBRip").title, "KGF Chapter 1");
        QCOMPARE(posterQuery("Hindi Medium 2017").title, "Hindi Medium");
    }
    void skipsNonTitlesAndIdentifiers() {
        for (const auto* name :
             {"", "Fetching metadata…", "private.torrent", "notes.pdf", "C:\\user\\movie.mkv",
              "../stuff", "https://tracker.invalid", "user@example.com", "magnet:?xt=urn:btih:test",
              "0123456789abcdef0123456789abcdef01234567", "tt12345678", "Dune\nsecret",
              "1080p.WEBRip"})
            QVERIFY2(posterQuery(QString::fromUtf8(name)).title.isEmpty(), name);
    }
    void matchesExactTitleYearAndSeries() {
        QCOMPARE(matchPoster(posterQuery("DUNE.1984.mkv"), catalog).fileName(), "old.jpg");
        QCOMPARE(matchPoster(posterQuery("Dune (2021)"), catalog).fileName(), "new.jpg");
        QCOMPARE(matchPoster(posterQuery("Dune S01E01"), catalog).fileName(), "series.jpg");
        QVERIFY(matchPoster(posterQuery("Dune 2024"), catalog).isEmpty());
        QVERIFY(matchPoster(posterQuery("Dune S01E01"), "{}").isEmpty());
        QCOMPARE(matchPoster(posterQuery("Dune S02 2001"), catalog).fileName(), "series.jpg");
        const auto subtitled =
            QByteArray(catalog).replace("\"Dune\"", "\"Demon Slayer: Kimetsu no Yaiba\"");
        QCOMPARE(matchPoster(posterQuery("Demon Slayer S01"), subtitled).fileName(), "series.jpg");
        const auto punctuated = QByteArray(catalog).replace("\"Dune\"", "\"K.G.F: Chapter 1\"");
        QCOMPARE(matchPoster(posterQuery("KGF Chapter 1 1984"), punctuated).fileName(), "old.jpg");
        const auto large =
            QByteArray(catalog).replace("old.jpg\"", "old._V1_.jpg\",\"posterWidth\":2000");
        QCOMPARE(matchPoster(posterQuery("Dune 1984"), large).fileName(), "old._V1_UX720_.jpg");
    }
    void refusesUntrustedImageLocations() {
        for (const auto* url : {"http://m.media-amazon.com/images/M/A.jpg",
                                "https://m.media-amazon.com.evil.example/images/M/A.jpg",
                                "https://m.media-amazon.com/images/M/../A.jpg",
                                "https://m.media-amazon.com/images/M/A.jpg?track=1",
                                "http://localhost/secret.jpg", "file:///C:/private.jpg"}) {
            const auto bad =
                QByteArray(catalog).replace("https://m.media-amazon.com/images/M/old.jpg", url);
            QVERIFY2(matchPoster(posterQuery("Dune 1984"), bad).isEmpty(), url);
        }
    }
    void sharesRequestsAndBoundsDecodedArt() {
        QImage original(900, 1350, QImage::Format_RGB32);
        original.fill(Qt::darkBlue);
        QBuffer jpeg;
        QVERIFY(jpeg.open(QIODevice::WriteOnly));
        QVERIFY(original.save(&jpeg, "JPEG"));
        Network network;
        network.responses = {catalog, jpeg.data()};
        PosterService posters(network);
        QSignalSpy ready(&posters, &PosterService::ready);
        const auto query = posterQuery("Dune (1984) BluRay");
        posters.enqueue("first", query);
        posters.enqueue("second", query);
        posters.enqueue("removed", query);
        posters.cancel("removed");
        QVERIFY(posters.busy());
        QVERIFY(posters.status().contains("1 of 1"));
        QTRY_COMPARE(ready.size(), 2);
        QVERIFY(!posters.busy());
        QCOMPARE(posters.status(), "1 matched");
        QCOMPARE(network.requests.size(), 2);
        QCOMPARE(network.requests.first().url(), QUrl("https://freeapi.pro/api/msearch?q=Dune"));
        QCOMPARE(network.requests.last().url().fileName(), "old.jpg");
        for (const auto& request : network.requests)
            QCOMPARE(request.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt(),
                     int(QNetworkRequest::ManualRedirectPolicy));
        for (const auto& args : ready) {
            QVERIFY(args.first() != "removed");
            QCOMPARE(QImage::fromData(args.last().toByteArray()).size(), QSize(720, 1080));
        }
    }
    void storesSmallerPostersWithoutChangingDecodedPixels() {
        QImage original(192, 288, QImage::Format_RGB32);
        for (int y = 0; y < original.height(); ++y)
            for (int x = 0; x < original.width(); ++x)
                original.setPixel(x, y, qRgb(x, y / 2, (x + y) / 2));
        QBuffer jpeg;
        QVERIFY(jpeg.open(QIODevice::WriteOnly));
        QVERIFY(original.save(&jpeg, "JPEG"));
        QBuffer baseline;
        QVERIFY(baseline.open(QIODevice::WriteOnly));
        QVERIFY(QImage::fromData(jpeg.data()).save(&baseline, "JPEG", 90));

        Network network;
        network.responses = {catalog, jpeg.data()};
        PosterService posters(network);
        QSignalSpy ready(&posters, &PosterService::ready);
        posters.enqueue("test", posterQuery("Dune 1984"));
        QTRY_COMPARE(ready.size(), 1);
        const auto stored = ready.first().last().toByteArray();
        QCOMPARE(QImage::fromData(stored, "JPEG"), QImage::fromData(baseline.data()));
        QVERIFY(stored.size() < baseline.size());
    }
    void retriesTransientErrorsOnceAndAllowsManualRescan() {
        Network network;
        network.statuses = {503, 503, 404};
        PosterService posters(network);
        const auto query = posterQuery("Dune 1984");
        posters.enqueue("test", query);
        QTRY_VERIFY_WITH_TIMEOUT(!posters.busy(), 5000);
        QCOMPARE(network.requests.size(), 2);
        QVERIFY(posters.status().contains("unavailable"));
        posters.enqueue("test", query);
        QVERIFY(!posters.busy());
        posters.resetResults();
        posters.enqueue("test", query);
        QTRY_VERIFY(!posters.busy());
        QCOMPARE(network.requests.size(), 3);
        QCOMPARE(posters.status(), "1 not found");
    }
    void neverDropsLongLibraries() {
        Network network;
        PosterService posters(network);
        for (int i = 0; i < 520; ++i)
            posters.enqueue(QString::number(i), posterQuery("Film " + QString::number(i)));
        QCOMPARE(network.requests.size(), 1);
        QVERIFY(posters.status().contains("1 of 520"));
        posters.clear();
        QVERIFY(!posters.busy());
    }
    void disablingStopsPendingAndActiveWork() {
        Network network;
        network.responses = {catalog, "unused"};
        PosterService posters(network);
        QSignalSpy ready(&posters, &PosterService::ready);
        posters.enqueue("active", posterQuery("Dune"));
        posters.enqueue("queued", posterQuery("Another Film"));
        posters.clear();
        QCoreApplication::processEvents();
        QCOMPARE(network.requests.size(), 1);
        QVERIFY(ready.isEmpty());
    }
};

QTEST_GUILESS_MAIN(PosterTests)
#include "poster_tests.moc"
