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
    Reply(QByteArray bytes, QObject* parent) : QNetworkReply(parent), m_data(std::move(bytes)) {
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, 200);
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
    QNetworkReply* createRequest(Operation, const QNetworkRequest& request, QIODevice*) override {
        requests.append(request);
        return new Reply(responses.isEmpty() ? QByteArray{} : responses.takeFirst(), this);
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
        QTRY_COMPARE(ready.size(), 2);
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
