#include "../src/app/NetworkAssistant.h"
#include "../src/app/SearchService.h"
#include "../src/app/UpdateService.h"
#ifdef BITFLY_VELOPACK
#include "../src/app/VelopackUpdate.h"
#endif
#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

using namespace bitfly;
namespace {
const QString magnet = "magnet:?xt=urn:btih:0123456789012345678901234567890123456789&dn=Example";
QByteArray feed(QString links = {}) {
    if (links.isEmpty())
        links = "<link>" + magnet.toHtmlEscaped() + "</link>";
    return ("<?xml version=\"1.0\"?><rss version=\"2.0\" "
            "xmlns:torznab=\"http://torznab.com/schemas/2015/feed\"><channel><item><title>Example "
            "video</title>" +
            links +
            "<size>12345</size><torznab:attr name=\"seeders\" "
            "value=\"17\"/><jackettindexer>Example source</jackettindexer></item></channel></rss>")
        .toUtf8();
}
} // namespace
class ServicesTests final : public QObject {
    Q_OBJECT
  private slots:
    void prefersTheHealthiestCopyOfAMagnetAndIgnoresMissingLinks() {
        const QUrl endpoint("http://127.0.0.1:9117/torznab");
        QString error;
        const auto data = QByteArrayLiteral(
            "<rss><channel><item><title>Missing</title></item>"
            "<item><title>First</"
            "title><link>magnet:?xt=urn:btih:0123456789012345678901234567890123456789"
            "&amp;dn=First</link><attr name='seeders' value='1'/></item>"
            "<item><title>Other</title><link>/torrent/2?apikey=secret</link></item>"
            "<item><title>Healthy</"
            "title><link>magnet:?dn=Second&amp;xt=urn:btih:0123456789012345678901234567890123456789"
            "</link><attr name='seeders' value='20'/></item></channel></rss>");
        const auto rows = SearchService::parseFeed(data, endpoint, &error);
        QVERIFY(error.isEmpty());
        QCOMPARE(rows.size(), 2);
        QCOMPARE(rows.first().toMap()["title"].toString(), "Healthy");
        QCOMPARE(rows.first().toMap()["seeders"].toInt(), 20);
        QCOMPARE(rows.last().toMap()["downloadUrl"].toUrl(), endpoint.resolved(QUrl("/torrent/2")));
    }
    void offlineCopiesNeverOfferAnUpdate() {
        UpdateService updates("1.0.4");
        QVERIFY(updates.mode() == "portable" || updates.mode() == "store");
        QSignalSpy changes(&updates, &UpdateService::changed);
        updates.check();
        updates.download();
        QVERIFY(!updates.applyAndRestart());
        QVERIFY(!updates.busy());
        QVERIFY(!updates.ready());
        QVERIFY(updates.availableVersion().isEmpty());
        QCOMPARE(changes.size(), 0);
    }
    void updatesRequireStableExactChannelPackagesAndSha256() {
        UpdatePackage full{
            "BitFly.Desktop",    "1.2.3", "Full", "BitFly.Desktop-1.2.3-win-x64-full.nupkg",
            QByteArray(64, 'A'), 100};
        QVERIFY(full.validFor("1.0.4", "win-x64", false));
        QVERIFY(!full.validFor("1.0.4", "win-arm64", false));
        QVERIFY(!full.validFor("1.0.4", "win-x64", true));
        QVERIFY(!full.validFor("1.2.3", "win-x64", false));
        QVERIFY(!full.validFor("1.2.4", "win-x64", false));
        auto delta = full;
        delta.type = "Delta";
        delta.fileName = "BitFly.Desktop-1.2.3-win-arm64-delta.nupkg";
        QVERIFY(delta.validFor("1.0.4", "win-arm64", true));
        QVERIFY(!delta.validFor("1.0.4", "win-x64", true));
        for (const auto& version : {"1.2.3-preview.1", "1.2.3+build", "v1.2.3", "1.2", "invalid"}) {
            auto broken = full;
            broken.version = version;
            broken.fileName.replace("1.2.3", version);
            QVERIFY(!broken.validFor("1.0.4", "win-x64", false));
        }
        for (const auto& name : {"../Update.exe", "BitFly.Desktop-1.2.3-win-x64-delta.nupkg",
                                 "Other-1.2.3-win-x64-full.nupkg"}) {
            auto broken = full;
            broken.fileName = name;
            QVERIFY(!broken.validFor("1.0.4", "win-x64", false));
        }
        auto broken = full;
        broken.id = "Other";
        QVERIFY(!broken.validFor("1.0.4", "win-x64", false));
        broken = full;
        broken.size = 0;
        QVERIFY(!broken.validFor("1.0.4", "win-x64", false));
        broken.size = 300 * 1024 * 1024;
        QVERIFY(!broken.validFor("1.0.4", "win-x64", false));
        broken = full;
        broken.sha256 = QByteArray(64, 'z');
        QVERIFY(!broken.validFor("1.0.4", "win-x64", false));
        broken.sha256.clear();
        QVERIFY(!broken.validFor("1.0.4", "win-x64", false));
    }
    void detectsPackageTamperingWithoutExecutingIt() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("release.nupkg");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("verified bytes"), 14);
        file.close();
        UpdatePackage asset;
        asset.sha256 =
            QCryptographicHash::hash("verified bytes", QCryptographicHash::Sha256).toHex();
        asset.size = 14;
        QVERIFY(asset.verified(path));
        asset.size = 13;
        QVERIFY(!asset.verified(path));
        asset.size = 14;
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("tampered bytes"), 14);
        file.close();
        QVERIFY(!asset.verified(path));
    }
#ifdef BITFLY_VELOPACK
    void nativeFileSourceChecksDownloadsAndRejectsTampering() {
        // A local feed and inert bytes exercise the real SDK without installing or contacting
        // GitHub.
        QTemporaryDir root;
        QVERIFY(root.isValid());
        auto write = [&](const QString& name, const QByteArray& data) {
            QFile file(root.filePath(name));
            return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
        };
        QVERIFY(QDir(root.path()).mkdir("current"));
        QVERIFY(QDir(root.path()).mkdir("packages"));
        QVERIFY(write("Update.exe", "inert updater"));
        QVERIFY(
            write("current/sq.version",
                  "<package><metadata><id>BitFly.Desktop</id>"
                  "<version>1.0.4</version><mainExe>BitFly.exe</mainExe></metadata></package>"));
        auto path = root.path().toUtf8();
        auto updater = path + "/Update.exe", packages = path + "/packages",
             manifest = path + "/current/sq.version", current = path + "/current";
        vpkc_locator_config_t layout{path.data(),     updater.data(), packages.data(),
                                     manifest.data(), current.data(), false};
        const QString channel =
            QSysInfo::buildCpuArchitecture() == "arm64" ? "win-arm64" : "win-x64";
        const auto name = "BitFly.Desktop-1.0.5-" + channel + "-full.nupkg";
        const QByteArray bytes = "inert package";
        const QJsonObject asset{
            {"PackageId", "BitFly.Desktop"},
            {"Version", "1.0.5"},
            {"Type", "Full"},
            {"FileName", name},
            {"Size", bytes.size()},
            {"SHA1", QString(40, 'a')},
            {"SHA256", QString::fromLatin1(
                           QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex())}};
        const auto releases = "releases." + channel + ".json";
        QVERIFY(write(releases, R"({"Assets":[]})"));
        VelopackUpdate updates(root.path(), "1.0.4");
        QVERIFY(updates.open(vpkc_new_source_file(path.constData()), &layout));
        updates.check();
        QVERIFY(updates.version.isEmpty());
        QVERIFY(!updates.ready);
        QVERIFY(updates.message.contains("No compatible stable release was found"));
        QVERIFY(write(name, bytes));
        QVERIFY(
            write(releases, QJsonDocument(QJsonObject{{"Assets", QJsonArray{asset}}}).toJson()));
        updates.check();
        QCOMPARE(updates.version, "1.0.5");
        QVERIFY(!updates.ready);
        QVERIFY(!QFile::exists(root.filePath("packages/" + name)));
        updates.download();
        QVERIFY2(updates.ready, qPrintable(updates.message));
        updates.check();
        QVERIFY(updates.ready);
        // The inert Update.exe cannot launch. Retrying must work with the feed offline.
        QVERIFY(QFile::remove(root.filePath(name)));
        for (int attempt = 0; attempt < 2; ++attempt) {
            QVERIFY(!updates.applyAndRestart());
            QVERIFY(updates.message.contains("Could not start the updater"));
            QVERIFY(updates.ready);
            QCOMPARE(updates.version, "1.0.5");
        }
        // A retry still verifies the cached package and allows recovery if it disappeared.
        QVERIFY(QFile::remove(root.filePath("packages/" + name)));
        QVERIFY(!updates.applyAndRestart());
        QVERIFY(!updates.ready);
        QVERIFY(updates.message.contains("Download it again"));
        QVERIFY(write(name, bytes));
        updates.download();
        QVERIFY2(updates.ready, qPrintable(updates.message));
        QVERIFY(write("packages/" + name, "broken bytes!"));
        QVERIFY(!updates.applyAndRestart());
        QVERIFY(!updates.ready);
        QVERIFY(updates.message.contains("blocked"));
        updates.download();
        QVERIFY2(updates.ready, qPrintable(updates.message));
        QVERIFY(write("Update.exe", "other updater"));
        QVERIFY(!updates.applyAndRestart());
        QVERIFY(updates.message.contains("blocked"));
        updates.check();
        QVERIFY(!updates.ready);
        // Retrying a download must not silently trust a changed Update.exe or
        // discard the verified package. Restoring the original permits reuse.
        updates.download();
        QVERIFY(!updates.ready);
        QVERIFY(updates.message.contains("blocked"));
        QVERIFY(QFile::exists(root.filePath("packages/" + name)));
        QVERIFY(write("Update.exe", "inert updater"));
        updates.check();
        QVERIFY(updates.ready);
        layout.IsPortable = true;
        VelopackUpdate portable(root.path(), "1.0.4");
        QVERIFY(!portable.open(vpkc_new_source_file(path.constData()), &layout));
    }
#endif
    void parsesTorznabAndRejectsExternalDownloadLinks() {
        QString error;
        const QUrl endpoint("http://127.0.0.1:9117/torznab");
        const auto results = SearchService::parseFeed(feed(), endpoint, &error);
        QVERIFY(error.isEmpty());
        QCOMPARE(results.size(), 1);
        const auto item = results[0].toMap();
        QCOMPARE(item["title"].toString(), "Example video");
        QCOMPARE(item["magnet"].toString(), magnet);
        QCOMPARE(item["size"].toLongLong(), 12345);
        QCOMPARE(item["seeders"].toInt(), 17);
        QVERIFY(SearchService::parseFeed(feed("<link>https://evil.example/download</link>"),
                                         endpoint, &error)
                    .isEmpty());
        QVERIFY(error.isEmpty());
        const auto local = SearchService::parseFeed(
            feed("<enclosure url=\"/download/1?apikey=fake\" length=\"44\"/>"), endpoint, &error);
        QCOMPARE(local.size(), 1);
        QCOMPARE(local[0].toMap()["downloadUrl"].toUrl().host(), endpoint.host());
        QVERIFY(
            SearchService::parseFeed("<!DOCTYPE rss [<!ENTITY foo 'bar'>]><rss/>", endpoint, &error)
                .isEmpty());
        QVERIFY(!error.isEmpty());
        QVERIFY(SearchService::parseFeed("<rss><channel>", endpoint, &error).isEmpty());
        QVERIFY(!error.isEmpty());
        QVERIFY(SearchService::parseFeed(QByteArray(2 * 1024 * 1024 + 1, 'x'), endpoint, &error)
                    .isEmpty());
        QVERIFY(!error.isEmpty());
    }
    void endpointAndMagnetValidation() {
        QVERIFY(SearchService::safeEndpoint(QUrl("http://127.0.0.1:9117/torznab")));
        QVERIFY(SearchService::safeEndpoint(QUrl("http://[::1]:9117/torznab")));
        QVERIFY(SearchService::safeEndpoint(QUrl("https://indexer.example/feed")));
        QVERIFY(!SearchService::safeEndpoint(QUrl("http://indexer.example/feed")));
        QVERIFY(!SearchService::safeEndpoint(QUrl("https://user:pass@indexer.example/feed")));
        QVERIFY(!SearchService::sameOrigin(QUrl("http://127.0.0.1:9117"),
                                           QUrl("http://127.0.0.1:9118")));
        QVERIFY(SearchService::validMagnet(magnet));
        QVERIFY(!SearchService::validMagnet("magnet:?xt=urn:btih:garbage"));
        QVERIFY(!SearchService::validMagnet(
            "https://example.com/?xt=urn:btih:0123456789012345678901234567890123456789"));
    }
    void searchesLocalFeedAndOpensMagnetWithoutDownloading() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QByteArray request;
        connect(&server, &QTcpServer::newConnection, this, [&] {
            auto* socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
                request += socket->readAll();
                if (!request.contains("\r\n\r\n"))
                    return;
                const auto body = feed();
                socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/rss+xml\r\nConnection: "
                              "close\r\nContent-Length: " +
                              QByteArray::number(body.size()) + "\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        });
        SearchService service;
        QVERIFY(service.configure(
            QUrl("http://127.0.0.1:" + QString::number(server.serverPort()) + "/torznab"),
            "fake-key"));
        QVERIFY(service.message().isEmpty());
        QSignalSpy opened(&service, &SearchService::inputReady);
        service.search("a & b");
        QTRY_VERIFY_WITH_TIMEOUT(!service.busy(), 5000);
        QCOMPARE(service.results().size(), 1);
        QCOMPARE(service.message(), QString("1 result"));
        const auto requestUrl = QUrl::fromEncoded(request.split(' ').value(1));
        const QUrlQuery parameters(requestUrl);
        QCOMPARE(parameters.queryItemValue("q"), "a & b");
        QCOMPARE(parameters.queryItemValue("apikey"), "fake-key");
        service.openResult(0);
        QCOMPARE(opened.size(), 1);
        QCOMPARE(opened.at(0).at(0).toString(), magnet);
        service.clearConnection();
        QVERIFY(service.results().isEmpty());
        QVERIFY(service.message().isEmpty());
        service.openResult(0);
        QCOMPARE(opened.size(), 1);
        service.search("after reset");
        QVERIFY(!service.busy());
        QVERIFY(service.message().contains("Connect"));
    }
    void followsNoExternalProviderRedirectsAndCancels() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, this, [&] {
            auto* socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [socket] {
                socket->readAll();
                socket->write(
                    "HTTP/1.1 302 Found\r\nLocation: https://evil.example/feed\r\nContent-Length: "
                    "0\r\nConnection: close\r\n\r\n");
                socket->disconnectFromHost();
            });
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        });
        SearchService service;
        QVERIFY(service.configure(
            QUrl("http://127.0.0.1:" + QString::number(server.serverPort()) + "/feed"),
            "fake-key"));
        service.search("example");
        QTRY_VERIFY_WITH_TIMEOUT(!service.busy(), 5000);
        QVERIFY(service.message().contains("redirected"));
        QVERIFY(service.results().isEmpty());
        service.search("cancelled");
        QVERIFY(service.busy());
        service.cancel();
        QVERIFY(!service.busy());
        QCOMPARE(service.message(), QString("Cancelled."));
    }
    void downloadsMetadataOnlyFromConfiguredOrigin() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        const QByteArray torrent =
            QByteArray("d4:infod6:lengthi1e4:name4:test12:piece lengthi16384e6:pieces20:") +
            QByteArray(20, 'x') + "ee";
        bool authenticatedDownload = false;
        connect(&server, &QTcpServer::newConnection, this, [&] {
            auto* socket = server.nextPendingConnection();
            auto request = std::make_shared<QByteArray>();
            connect(socket, &QTcpSocket::readyRead, socket, [&, socket, request] {
                *request += socket->readAll();
                if (!request->contains("\r\n\r\n"))
                    return;
                const auto url = QUrl::fromEncoded(request->split(' ').value(1));
                const bool downloading = url.path() == "/download/1";
                if (downloading)
                    authenticatedDownload = QUrlQuery(url).queryItemValue("apikey") == "fake-key";
                const auto body = downloading ? torrent : feed("<link>/download/1</link>");
                socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " +
                              QByteArray::number(body.size()) + "\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        });
        QString path;
        {
            SearchService service;
            QVERIFY(
                service.configure(QUrl("http://127.0.0.1:" + QString::number(server.serverPort()) +
                                       "/feed?apikey=fake-key"),
                                  {}));
            QSignalSpy opened(&service, &SearchService::torrentReady);
            service.search("example");
            QTRY_VERIFY_WITH_TIMEOUT(!service.busy(), 5000);
            QCOMPARE(service.results().size(), 1);
            service.openResult(0);
            QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 5000);
            QVERIFY(authenticatedDownload);
            path = opened.at(0).at(0).toUrl().toLocalFile();
            QFile file(path);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QCOMPARE(file.readAll(), torrent);
        }
        QVERIFY(!QFile::exists(path));
    }
    void networkModesAreAnAllowlist() {
        QVERIFY(NetworkAssistant::supportedMode("doh"));
        QVERIFY(NetworkAssistant::supportedMode("warp+doh"));
        QVERIFY(!NetworkAssistant::supportedMode("--accept-tos"));
        QVERIFY(!NetworkAssistant::supportedMode("doh; disconnect"));
    }
};
QTEST_GUILESS_MAIN(ServicesTests)
#include "services_tests.moc"
