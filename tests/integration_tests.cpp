#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>
#include <QSemaphore>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QUdpSocket>
#include <QtEndian>
#include <QtTest>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>

#include "../src/stream/HttpServer.h"
#include "../src/torrent/TorrentEngine.h"
#include "LoopbackSeeder.h"

#include <libtorrent/add_torrent_params.hpp>
#include <libtorrent/alert_types.hpp>
#include <libtorrent/bencode.hpp>
#include <libtorrent/create_torrent.hpp>
#include <libtorrent/file_storage.hpp>
#include <libtorrent/magnet_uri.hpp>
#include <libtorrent/read_resume_data.hpp>
#include <libtorrent/session.hpp>
#include <libtorrent/settings_pack.hpp>
#include <libtorrent/torrent_flags.hpp>
#include <libtorrent/torrent_handle.hpp>
#include <libtorrent/torrent_info.hpp>
#include <libtorrent/torrent_status.hpp>

namespace lt = libtorrent;

namespace {
constexpr qsizetype MediaSize = 8 * 1024 * 1024;

// Session shutdown joins libtorrent's worker on the test thread. The tracker
// needs its own event loop to answer the worker's final stopped announces.
class LocalTracker final : public QThread {
  public:
    ~LocalTracker() override {
        quit();
        wait();
    }
    bool open() {
        start();
        return m_ready.tryAcquire(1, 5000) && m_port != 0;
    }
    void setPeerPort(quint16 port) {
        m_peerPort = port;
    }
    int requestCount() const {
        return m_requestCount.load();
    }
    QUrl announceUrl() const {
        QUrl url;
        url.setScheme("http");
        url.setHost("127.0.0.1");
        url.setPort(m_port);
        url.setPath("/announce");
        return url;
    }

  private:
    void run() override {
        QTcpServer server;
        connect(&server, &QTcpServer::newConnection, &server, [this, &server] {
            while (server.hasPendingConnections()) {
                QTcpSocket* socket = server.nextPendingConnection();
                connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
                    if (socket->property("answered").toBool())
                        return;
                    QByteArray request = socket->property("requestBuffer").toByteArray();
                    request.append(socket->readAll());
                    socket->setProperty("requestBuffer", request);
                    if (!request.contains("\r\n\r\n"))
                        return;
                    ++m_requestCount;
                    socket->setProperty("answered", true);
                    // Never return the seeder to itself. The announce port is plain ASCII in
                    // the request target, even though info_hash and peer_id are percent-encoded.
                    const int portAt = request.indexOf("port=");
                    const int portEnd = portAt < 0 ? -1 : request.indexOf('&', portAt);
                    const quint16 peerPort = m_peerPort.load();
                    bool fromSeeder = false;
                    if (portAt >= 0) {
                        const QByteArray announcedPort = request.mid(
                            portAt + 5,
                            (portEnd < 0 ? request.indexOf(" ", portAt) : portEnd) - (portAt + 5));
                        fromSeeder = announcedPort.toUShort() == peerPort;
                    }
                    QByteArray compact;
                    if (!fromSeeder) {
                        compact.append("\x7f\0\0\1", 4);
                        compact.append(char((peerPort >> 8) & 0xff));
                        compact.append(char(peerPort & 0xff));
                    }
                    const QByteArray body = "d8:intervali1e8:completei1e10:incompletei0e5:peers" +
                                            QByteArray::number(compact.size()) + ':' + compact +
                                            'e';
                    socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nConnection: "
                                  "close\r\nContent-Length: " +
                                  QByteArray::number(body.size()) + "\r\n\r\n" + body);
                    socket->disconnectFromHost();
                });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
        if (server.listen(QHostAddress::LocalHost, 0))
            m_port = server.serverPort();
        m_ready.release();
        if (m_port != 0)
            exec();
    }

    QSemaphore m_ready;
    quint16 m_port = 0;
    std::atomic<quint16> m_peerPort{0};
    std::atomic<int> m_requestCount{0};
};

lt::settings_pack loopbackSeedSettings(int uploadLimit = 256 * 1024) {
    lt::settings_pack seedSettings;
    seedSettings.set_str(lt::settings_pack::listen_interfaces, "127.0.0.1:0");
    seedSettings.set_bool(lt::settings_pack::enable_dht, false);
    seedSettings.set_bool(lt::settings_pack::enable_lsd, false);
    seedSettings.set_bool(lt::settings_pack::enable_upnp, false);
    seedSettings.set_bool(lt::settings_pack::enable_natpmp, false);
    // Use TCP for the loopback fixture. A stalled uTP peer can otherwise
    // strand a cross-piece HTTP range until the peer times out on Windows.
    seedSettings.set_bool(lt::settings_pack::enable_incoming_utp, false);
    seedSettings.set_bool(lt::settings_pack::enable_outgoing_utp, false);
    // Multiple libtorrent sessions in this process otherwise share the default peer ID and
    // reject each other as self-connections, preventing a realistic local swarm test.
    seedSettings.set_str(lt::settings_pack::peer_fingerprint, "BFSEEDER-TEST-000001");
    seedSettings.set_int(lt::settings_pack::upload_rate_limit, uploadLimit);
    const lt::alert_category_t seedAlerts = lt::alert_category::error | lt::alert_category::peer |
                                            lt::alert_category::connect |
                                            lt::alert_category::status;
    seedSettings.set_int(lt::settings_pack::alert_mask,
                         static_cast<int>(static_cast<std::uint32_t>(seedAlerts)));
    return seedSettings;
}

QStringList peerDiagnostics(lt::session& session) {
    std::vector<lt::alert*> alerts;
    session.pop_alerts(&alerts);
    QStringList lines;
    for (const auto* alert : alerts) {
        if (lt::alert_cast<lt::peer_connect_alert>(alert) ||
            lt::alert_cast<lt::peer_disconnected_alert>(alert) ||
            lt::alert_cast<lt::peer_error_alert>(alert) ||
            lt::alert_cast<lt::peer_blocked_alert>(alert) ||
            lt::alert_cast<lt::incoming_connection_alert>(alert) ||
            lt::alert_cast<lt::listen_failed_alert>(alert))
            lines.append(QString::fromStdString(alert->message()));
    }
    return lines;
}

struct HttpResult {
    int status = 0;
    QByteArray body;
    QString error;
};

HttpResult getRange(const QUrl& url, qint64 first, qint64 last) {
    HttpResult result;
    QTcpSocket socket;
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&socket, &QTcpSocket::connected, &loop, [&] {
        const QByteArray target = url.path(QUrl::FullyEncoded).toUtf8();
        socket.write("GET " + target +
                     " HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(url.port()) +
                     "\r\nRange: bytes=" + QByteArray::number(first) + '-' +
                     QByteArray::number(last) + "\r\nConnection: close\r\n\r\n");
    });
    QObject::connect(&socket, &QTcpSocket::readyRead, &loop,
                     [&] { result.body.append(socket.readAll()); });
    QObject::connect(&socket, &QTcpSocket::disconnected, &loop, &QEventLoop::quit);
    QObject::connect(&socket, &QTcpSocket::errorOccurred, &loop, [&](QAbstractSocket::SocketError) {
        if (socket.state() == QAbstractSocket::UnconnectedState)
            loop.quit();
    });
    QObject::connect(&timeout, &QTimer::timeout, &loop, [&] {
        result.error = "Timed out waiting for the range response.";
        socket.abort();
        loop.quit();
    });
    timeout.start(45000);
    socket.connectToHost(url.host(), quint16(url.port()));
    loop.exec();
    if (!result.error.isEmpty())
        return result;
    const qsizetype separator = result.body.indexOf("\r\n\r\n");
    if (separator < 0) {
        result.error = "HTTP response ended before its headers.";
        return result;
    }
    const QByteArray statusLine = result.body.left(result.body.indexOf("\r\n"));
    const QList<QByteArray> parts = statusLine.split(' ');
    if (parts.size() < 2) {
        result.error = "Malformed HTTP status line.";
        return result;
    }
    bool ok = false;
    result.status = parts[1].toInt(&ok);
    if (!ok) {
        result.error = "Invalid HTTP status code.";
        return result;
    }
    result.body = result.body.mid(separator + 4);
    return result;
}

void putLe32(QByteArray& bytes, qsizetype offset, quint32 value) {
    qToLittleEndian(value, reinterpret_cast<uchar*>(bytes.data() + offset));
}

QByteArray makeMedia(qsizetype size) {
    QByteArray media(size, Qt::Uninitialized);
    std::memcpy(media.data(), "RIFF", 4);
    putLe32(media, 4, quint32(media.size() - 8));
    std::memcpy(media.data() + 8, "WAVEfmt ", 8);
    putLe32(media, 16, 16);
    qToLittleEndian<quint16>(1, reinterpret_cast<uchar*>(media.data() + 20));
    qToLittleEndian<quint16>(1, reinterpret_cast<uchar*>(media.data() + 22));
    putLe32(media, 24, 48000);
    putLe32(media, 28, 96000);
    qToLittleEndian<quint16>(2, reinterpret_cast<uchar*>(media.data() + 32));
    qToLittleEndian<quint16>(16, reinterpret_cast<uchar*>(media.data() + 34));
    std::memcpy(media.data() + 36, "data", 4);
    putLe32(media, 40, quint32(media.size() - 44));
    // Distinguish pieces even for MiB-aligned seeks after an eviction.
    char* samples = media.data();
    for (qsizetype i = 44; i < media.size(); ++i)
        samples[i] = char((quint64(i) * 31 + (quint64(i) >> 8) * 17 + (quint64(i) >> 20)) & 0xff);
    return media;
}

QVariantMap findSession(const QVariantList& sessions, const QString& id) {
    for (const QVariant& item : sessions) {
        const QVariantMap map = item.toMap();
        if (map.value("id").toString() == id)
            return map;
    }
    return {};
}

bool awaitStop(bitfly::TorrentEngine& engine, int timeoutMs = 5000) {
    QEventLoop loop;
    QTimer timeout;
    bool stopped = false;
    timeout.setSingleShot(true);
    QObject::connect(&engine, &bitfly::TorrentEngine::stopped, &loop, [&] {
        stopped = true;
        loop.quit();
    });
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    timeout.start(timeoutMs);
    engine.stop();
    if (!stopped)
        loop.exec();
    return stopped;
}
} // namespace

class IntegrationTests final : public QObject {
    Q_OBJECT
  private slots:
    void reopensRetainedDataWithTheSameIdAndCanRecreatePurgedId() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QString currentBase = temp.filePath("current");
        const QString formerBase = temp.filePath("former");
        QVERIFY(QDir().mkpath(currentBase));
        QVERIFY(QDir().mkpath(formerBase));
        const QString id = QStringLiteral("5a2d996a-f169-4d02-b7f1-9ea2dc5fa111");
        const QString magnet =
            QStringLiteral("magnet:?xt=urn:btih:1111111111111111111111111111111111111111");
        const QString retainedDir = QDir(formerBase).filePath("torrents/" + id);
        const QString dataDir = QDir(retainedDir).filePath("data");
        QVERIFY(QDir().mkpath(dataDir));
        QFile marker(QDir(retainedDir).filePath(".retained"));
        QVERIFY(marker.open(QIODevice::WriteOnly));
        QCOMPARE(marker.write(id.toUtf8()), qint64(id.size()));
        marker.close();
        QFile savedMagnet(QDir(retainedDir).filePath(".magnet"));
        QVERIFY(savedMagnet.open(QIODevice::WriteOnly));
        QCOMPARE(savedMagnet.write(magnet.toUtf8()), qint64(magnet.size()));
        savedMagnet.close();
        QFile payload(QDir(dataDir).filePath("cached.bin"));
        QVERIFY(payload.open(QIODevice::WriteOnly));
        QCOMPARE(payload.write("keep these bytes"), qint64(16));
        payload.close();

        bitfly::TorrentEngine engine(currentBase);
        engine.setDiscovery(false, false, false);
        engine.adoptStorageRoots({formerBase});
        QVariantList sessions;
        connect(&engine, &bitfly::TorrentEngine::sessionsChanged, this,
                [&](const QVariantList& value) { sessions = value; });
        QSignalSpy added(&engine, &bitfly::TorrentEngine::sessionAdded);
        QSignalSpy removed(&engine, &bitfly::TorrentEngine::removalFinished);
        QVERIFY(added.isValid());

        engine.reopen(id, magnet);
        QTRY_VERIFY_WITH_TIMEOUT(!findSession(sessions, id).isEmpty(), 5000);
        QCOMPARE(added.count(), 1);
        QCOMPARE(added.first().at(0).toString(), id);
        QCOMPARE(QDir::cleanPath(findSession(sessions, id).value("savePath").toString()),
                 QDir::cleanPath(dataDir));
        QVERIFY(QFileInfo::exists(payload.fileName()));

        engine.remove(id, false);
        QVERIFY(QFileInfo::exists(payload.fileName()));
        QVERIFY(QFileInfo::exists(QDir(retainedDir).filePath(".retained")));
        QTRY_COMPARE_WITH_TIMEOUT(removed.count(), 1, 5000);
        QVERIFY(removed.first().at(2).toBool());
        // Changing the default must never convert or discard an existing download.
        engine.setStorageSaver(true);
        engine.reopen(id, magnet);
        QTRY_VERIFY_WITH_TIMEOUT(!findSession(sessions, id).isEmpty(), 5000);
        QCOMPARE(added.count(), 2);
        QCOMPARE(QDir::cleanPath(findSession(sessions, id).value("savePath").toString()),
                 QDir::cleanPath(dataDir));
        QVERIFY(!findSession(sessions, id).value("storageSaver").toBool());
        QVERIFY(payload.open(QIODevice::ReadOnly));
        QCOMPARE(payload.readAll(), QByteArray("keep these bytes"));
        payload.close();

        engine.remove(id, false);
        QTRY_COMPARE_WITH_TIMEOUT(removed.count(), 2, 5000);
        engine.setStorageSaver(false);
        engine.purge(id);
        QVERIFY(!QFileInfo::exists(retainedDir));

        // A rejected input must leave the download root empty and the saved ID reusable.
        QFile malformed(temp.filePath("malformed.torrent"));
        QVERIFY(malformed.open(QIODevice::WriteOnly));
        QVERIFY(malformed.write("invalid metadata") > 0);
        malformed.close();
        QSignalSpy errors(&engine, &bitfly::TorrentEngine::error);
        engine.add("magnet:?xt=urn:btih:invalid");
        engine.add(temp.filePath("missing.torrent"));
        engine.reopen(id, malformed.fileName());
        QCOMPARE(errors.count(), 3);
        QCOMPARE(added.count(), 2);
        QDirIterator entries(engine.storageRoot(), QDir::AllEntries | QDir::NoDotAndDotDot);
        QVERIFY(!entries.hasNext());

        engine.reopen(id, magnet);
        QTRY_VERIFY_WITH_TIMEOUT(!findSession(sessions, id).isEmpty(), 5000);
        QCOMPARE(added.count(), 3);
        QCOMPARE(QDir::cleanPath(findSession(sessions, id).value("savePath").toString()),
                 QDir::cleanPath(QDir(currentBase).filePath("torrents/" + id + "/data")));
        // A pending magnet has no libtorrent payload yet. Removal still needs
        // exactly one completion, and must honor the ownership marker.
        const QString recreated = QDir(currentBase).filePath("torrents/" + id);
        QFile owner(QDir(recreated).filePath(".bitfly-session"));
        QVERIFY(owner.remove());
        engine.remove(id, true);
        QCOMPARE(removed.count(), 4);
        QVERIFY(!removed.last().at(2).toBool());
        QVERIFY(QFileInfo::exists(recreated));
        QVERIFY(owner.open(QIODevice::WriteOnly));
        QCOMPARE(owner.write(id.toUtf8()), qint64(id.size()));
        owner.close();
        engine.remove(id, true);
        QTRY_COMPARE_WITH_TIMEOUT(removed.count(), 5, 5000);
        QVERIFY(removed.last().at(2).toBool());
        QVERIFY(!QFileInfo::exists(recreated));
        QVERIFY(awaitStop(engine));
    }

    void restoresActiveSessionsFromTheirOriginalStorageRoot() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QString formerBase = temp.filePath("former");
        const QString currentBase = temp.filePath("current");
        const QString source = temp.filePath("source");
        QVERIFY(QDir().mkpath(source));
        QFile media(QDir(source).filePath("retained.wav"));
        QVERIFY(media.open(QIODevice::WriteOnly));
        QCOMPARE(media.write(QByteArray(4096, 'a')), qint64(4096));
        media.close();
        lt::file_storage files;
        files.add_file("retained.wav", 4096);
        lt::create_torrent creator(files, 16 * 1024, lt::create_torrent::v1_only);
        creator.set_priv(true);
        lt::set_piece_hashes(creator, QDir::toNativeSeparators(source).toStdString());
        std::vector<char> bytes;
        lt::bencode(std::back_inserter(bytes), creator.generate());
        QFile torrent(temp.filePath("retained.torrent"));
        QVERIFY(torrent.open(QIODevice::WriteOnly));
        QCOMPARE(torrent.write(bytes.data(), qint64(bytes.size())), qint64(bytes.size()));
        torrent.close();
        QString id;
        QString originalPath;
        {
            bitfly::TorrentEngine engine(formerBase);
            engine.setDiscovery(false, false, false);
            QVariantList sessions;
            connect(&engine, &bitfly::TorrentEngine::sessionsChanged, this,
                    [&](const QVariantList& value) { sessions = value; });
            engine.add(torrent.fileName());
            QTRY_VERIFY_WITH_TIMEOUT(
                !sessions.isEmpty() && !sessions.first().toMap().value("name").toString().isEmpty(),
                5000);
            id = sessions.first().toMap().value("id").toString();
            originalPath = sessions.first().toMap().value("savePath").toString();
            engine.setNetworkLimits(2, -3, 200000);
            QTRY_COMPARE_WITH_TIMEOUT(findSession(sessions, id).value("connectionsLimit").toInt(),
                                      20, 5000);
            QCOMPARE(findSession(sessions, id).value("uploadLimitKiB").toInt(), 0);
            QCOMPARE(findSession(sessions, id).value("downloadLimitKiB").toInt(), 102400);
            engine.pause(id, true);
            QVERIFY(awaitStop(engine));
        }
        bitfly::TorrentEngine restored(currentBase);
        restored.setDiscovery(false, false, false);
        restored.adoptStorageRoots({formerBase});
        QVariantList sessions;
        connect(&restored, &bitfly::TorrentEngine::sessionsChanged, this,
                [&](const QVariantList& value) { sessions = value; });
        restored.restore();
        QTRY_VERIFY_WITH_TIMEOUT(!findSession(sessions, id).value("name").toString().isEmpty(),
                                 5000);
        QCOMPARE(findSession(sessions, id).value("savePath").toString(), originalPath);
        QCOMPARE(findSession(sessions, id).value("state").toString(), QStringLiteral("paused"));
        QVERIFY(!QFileInfo::exists(QDir(currentBase).filePath("torrents/" + id)));
        QVERIFY(awaitStop(restored));
    }

    void storageRootChangesKeepOldRootsManagedForSafePurge() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QString oldBase = temp.filePath("old");
        const QString newBase = temp.filePath("new");
        QVERIFY(QDir().mkpath(oldBase));
        QVERIFY(QDir().mkpath(newBase));
        bitfly::TorrentEngine engine(oldBase);
        QSignalSpy errors(&engine, &bitfly::TorrentEngine::error);
        engine.setStorageRoot(QDir(oldBase).filePath("torrents/nested"));
        QCOMPARE(errors.count(), 1);
        const QString id = QStringLiteral("4a2d996a-f169-4d02-b7f1-9ea2dc5fa111");
        const QString oldDir = QDir(oldBase).filePath("torrents/" + id);
        QVERIFY(QDir().mkpath(oldDir));
        QFile oldMarker(QDir(oldDir).filePath(".retained"));
        QVERIFY(oldMarker.open(QIODevice::WriteOnly));
        QCOMPARE(oldMarker.write(id.toUtf8()), qint64(id.size()));
        oldMarker.close();

        engine.setStorageRoot(newBase);
        engine.purge(id);
        QVERIFY(!QFileInfo::exists(oldDir));

        const QString unownedId = QStringLiteral("4a2d996a-f169-4d02-b7f1-9ea2dc5fa112");
        const QString unownedDir = QDir(newBase).filePath("torrents/" + unownedId);
        QVERIFY(QDir().mkpath(unownedDir));
        QFile unrelated(QDir(unownedDir).filePath("keep.txt"));
        QVERIFY(unrelated.open(QIODevice::WriteOnly));
        QVERIFY(unrelated.write("keep") > 0);
        unrelated.close();
        engine.purge(unownedId);
        QVERIFY(QFileInfo::exists(QDir(unownedDir).filePath("keep.txt")));
        QVERIFY(awaitStop(engine));
    }

    void metadataBeforeSelection_data() {
        QTest::addColumn<QString>("scenario");
        for (const auto* name : {"torrent", "magnet", "preselected", "single", "unsupported"})
            QTest::newRow(name) << QString::fromLatin1(name);
    }

    void retriesFailedSeederBind_data() {
        QTest::addColumn<bool>("blockUdp");
        QTest::newRow("tcp") << false;
        QTest::newRow("udp") << true;
    }

    void retriesFailedSeederBind() {
        QFETCH(bool, blockUdp);
        QTcpServer tcp;
        QUdpSocket udp;
        if (blockUdp)
            QVERIFY(udp.bind(QHostAddress::LocalHost, 0, QAbstractSocket::DontShareAddress));
        else
            QVERIFY(tcp.listen(QHostAddress::LocalHost));
        const auto port = blockUdp ? udp.localPort() : tcp.serverPort();
        auto settings = loopbackSeedSettings();
        settings.set_str(lt::settings_pack::listen_interfaces, "127.0.0.1:" + std::to_string(port));
        settings.set_int(lt::settings_pack::max_retry_port_bind, 0);
        settings.set_bool(lt::settings_pack::listen_system_port_fallback, false);
        lt::session seeder(settings);
        // The original port remains unavailable for the entire test.
        QVERIFY(QTest::qWaitFor([&] { return !peerDiagnostics(seeder).isEmpty(); }, 5000));
        QCOMPARE(seeder.listen_port(), 0);
        QStringList errors;
        QVERIFY2(bitfly::test::awaitSeedPort(seeder, errors), qPrintable(errors.join('\n')));
        QVERIFY(seeder.listen_port() != 0);
        QVERIFY(seeder.listen_port() != port);
    }

    void metadataBeforeSelection() {
        QFETCH(QString, scenario);
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QString seedDir = temp.filePath("seed");
        const QString cacheDir = temp.filePath("cache");
        QVERIFY(QDir().mkpath(QDir(seedDir).filePath("Show")));
        LocalTracker tracker;
        QVERIFY(tracker.open());
        lt::session seeder(loopbackSeedSettings());
        QStringList bindErrors;
        QVERIFY2(bitfly::test::awaitSeedPort(seeder, bindErrors),
                 qPrintable(bindErrors.join('\n')));
        tracker.setPeerPort(seeder.listen_port());

        // Piece-aligned episodes make any bytes from a sibling unambiguous.
        constexpr int size = 256 * 1024;
        constexpr int pieceSize = 16 * 1024;
        QByteArray payload;
        lt::file_storage files;
        const QStringList names{
            scenario == "single" || scenario == "unsupported" ? "notes.txt" : "episode10.mkv",
            "empty.mp4", scenario == "unsupported" ? "cover.jpg" : "episode2.MKV", "info.nfo"};
        for (int i = 0; i < names.size(); ++i) {
            const QString path = "Show/" + names.at(i);
            QFile file(QDir(seedDir).filePath(path));
            QVERIFY(file.open(QIODevice::WriteOnly));
            const QByteArray content(i == 1 ? 0 : size, char('a' + i));
            QCOMPARE(file.write(content), content.size());
            payload.append(content);
            files.add_file(path.toStdString(), content.size());
        }
        lt::create_torrent creator(files, pieceSize, lt::create_torrent::v1_only);
        creator.set_priv(scenario != "magnet");
        creator.add_tracker(tracker.announceUrl().toString(QUrl::FullyEncoded).toStdString());
        // Hash the known bytes directly, without a second disk worker pool.
        for (int piece = 0; piece < files.num_pieces(); ++piece) {
            const auto hash = QCryptographicHash::hash(payload.mid(piece * pieceSize, pieceSize),
                                                       QCryptographicHash::Sha1);
            creator.set_hash(lt::piece_index_t(piece), lt::sha1_hash(hash.constData()));
        }
        std::vector<char> bytes;
        lt::bencode(std::back_inserter(bytes), creator.generate());
        QFile torrent(temp.filePath("show.torrent"));
        QVERIFY(torrent.open(QIODevice::WriteOnly));
        QCOMPARE(torrent.write(bytes.data(), qint64(bytes.size())), qint64(bytes.size()));
        torrent.close();
        lt::add_torrent_params seed;
        seed.ti = std::make_shared<lt::torrent_info>(torrent.fileName().toStdString());
        seed.save_path = QDir::toNativeSeparators(seedDir).toStdString();
        seed.flags |= lt::torrent_flags::seed_mode;
        seed.flags &= ~(lt::torrent_flags::paused | lt::torrent_flags::auto_managed);
        const auto handle = seeder.add_torrent(std::move(seed));
        QTRY_VERIFY_WITH_TIMEOUT(handle.status().is_seeding, 10000);
        QString input = torrent.fileName();
        if (scenario == "magnet")
            input = QString::fromStdString(lt::make_magnet_uri(handle)) +
                    "&so=0&x.pe=127.0.0.1:" + QString::number(seeder.listen_port());

        QVariantList sessions;
        QStringList ready, errors;
        auto createEngine = [&] {
            sessions.clear();
            ready.clear();
            auto engine = std::make_unique<bitfly::TorrentEngine>(cacheDir);
            engine->setDiscovery(false, false, false);
            connect(engine.get(), &bitfly::TorrentEngine::sessionsChanged, this,
                    [&](const QVariantList& value) { sessions = value; });
            connect(engine.get(), &bitfly::TorrentEngine::streamReady, this,
                    [&](const QString&, const QString& stream) { ready.append(stream); });
            connect(engine.get(), &bitfly::TorrentEngine::error, this,
                    [&](const QString& message) { errors.append(message); });
            return engine;
        };
        auto engine = createEngine();
        engine->add(input);
        QCOMPARE(sessions.size(), 1);
        const QString id = sessions.first().toMap().value("id").toString();
        const auto row = [&] { return findSession(sessions, id); };
        if (scenario == "preselected")
            engine->select(id, 2);
        if (scenario == "magnet")
            QTest::qSleep(750); // Let the peer supply metadata before Qt handles alerts.
        QTRY_VERIFY_WITH_TIMEOUT(!row().value("files").toList().isEmpty(), 20000);
        QList<int> playable;
        for (const auto& value : row().value("files").toList())
            if (value.toMap().value("playable").toBool())
                playable.append(value.toMap().value("index").toInt());
        if (scenario == "unsupported") {
            QVERIFY(playable.isEmpty());
            QVERIFY(!row().value("error").toString().isEmpty());
            QVERIFY(!row().value("needsSelection").toBool());
            QCOMPARE(handle.status().total_payload_upload, 0);
            QVERIFY(awaitStop(*engine));
            return;
        }
        if (scenario == "single" || scenario == "preselected") {
            QCOMPARE(playable.size(), scenario == "single" ? 1 : 2);
            QCOMPARE(row().value("selected").toInt(), 2);
            QVERIFY(!row().value("needsSelection").toBool());
            QTRY_VERIFY_WITH_TIMEOUT(ready.contains(id + "/2"), 20000);
            QVERIFY(awaitStop(*engine));
            return;
        }
        QCOMPARE(playable, QList<int>({2, 0}));
        QVERIFY(row().value("needsSelection").toBool());
        QCOMPARE(row().value("state").toString(), QStringLiteral("Choose a file"));
        QCOMPARE(row().value("selected").toInt(), -1);
        QVERIFY(!engine->describe(id + "/0"));
        engine->select(id, 1);
        engine->select(id, 3);
        engine->pause(id, true);
        engine->pause(id, false);
        QTest::qWait(750);
        QCOMPARE(row().value("selected").toInt(), -1);
        QCOMPARE(row().value("progress").toDouble(), 0.0);
        QCOMPARE(row().value("downloaded").toLongLong(), 0);
        QCOMPARE(handle.status().total_payload_upload, 0);
        QVERIFY(ready.isEmpty());
        if (scenario == "torrent") {
            QVERIFY(awaitStop(*engine));
            QFile resume(QDir(cacheDir).filePath("torrents/" + id + "/.fastresume"));
            QVERIFY(resume.open(QIODevice::ReadOnly));
            const QByteArray data = resume.readAll();
            resume.close();
            lt::error_code ec;
            const auto saved = lt::read_resume_data({data.constData(), data.size()}, ec);
            QVERIFY2(!ec, ec.message().c_str());
            QCOMPARE(saved.file_priorities.size(), size_t(4));
            for (auto priority : saved.file_priorities)
                QVERIFY(priority == lt::dont_download);
            engine = createEngine();
            engine->restore();
            QTRY_VERIFY_WITH_TIMEOUT(row().value("needsSelection").toBool(), 5000);
            QCOMPARE(row().value("selected").toInt(), -1);
        }

        engine->select(id, 2);
        QTRY_VERIFY_WITH_TIMEOUT(ready.contains(id + "/2"), 20000);
        QCOMPARE(engine->readVerified(id + "/2", 0, 4096), QByteArray(4096, 'c'));
        QCOMPARE(handle.status().total_payload_upload, size);
        QVERIFY(!row().value("needsSelection").toBool());
        engine->setCacheLimitBytes(size + 128 * 1024);
        const auto previousErrors = errors.size();
        engine->select(id, 0);
        QCOMPARE(errors.size(), previousErrors + 1);
        QCOMPARE(row().value("selected").toInt(), 2);
        engine->setCacheLimitBytes(8 * 1024 * 1024);
        engine->select(id, 0);
        // Completing episode 2 can disconnect the only seed. Libtorrent's
        // default reconnect interval is 60 seconds, even on loopback.
        QTRY_VERIFY_WITH_TIMEOUT(ready.contains(id + "/0"), 70000);
        QCOMPARE(engine->readVerified(id + "/0", 0, 4096), QByteArray(4096, 'a'));
        QVERIFY(!engine->describe(id + "/2"));
        engine->pause(id, true);
        QVERIFY(awaitStop(*engine));

        engine = createEngine();
        engine->restore();
        QTRY_VERIFY_WITH_TIMEOUT(!row().value("files").toList().isEmpty(), 5000);
        QCOMPARE(row().value("selected").toInt(), 0);
        QCOMPARE(row().value("state").toString(), QStringLiteral("paused"));
        QVERIFY(!row().value("needsSelection").toBool());
        QVERIFY(ready.isEmpty());
        engine->pause(id, false);
        QTRY_VERIFY_WITH_TIMEOUT(ready.contains(id + "/0"), 20000);
        QCOMPARE(engine->readVerified(id + "/0", 0, 4096), QByteArray(4096, 'a'));
        QVERIFY(awaitStop(*engine));
    }

    void realLibtorrentStreamsRangesAndRestores_data() {
        QTest::addColumn<QString>("mode");
        QTest::addColumn<QString>("fault");
        QTest::newRow("v1") << QStringLiteral("v1") << QString();
        QTest::newRow("v1magnet") << QStringLiteral("v1magnet") << QString();
        QTest::newRow("v2") << QStringLiteral("v2") << QString();
        QTest::newRow("hybrid") << QStringLiteral("hybrid") << QString();
        QTest::newRow("v1-corrupt-resume") << QStringLiteral("v1") << QStringLiteral("resume");
        QTest::newRow("v2-corrupt-resume") << QStringLiteral("v2") << QStringLiteral("resume");
        QTest::newRow("v1-quota") << QStringLiteral("v1") << QStringLiteral("quota");
        QTest::newRow("v1-saver") << QStringLiteral("v1") << QStringLiteral("saver");
        QTest::newRow("v2-saver") << QStringLiteral("v2") << QStringLiteral("saver");
    }

    void realLibtorrentStreamsRangesAndRestores() {
        QFETCH(QString, mode);
        QFETCH(QString, fault);
        const bool saver = fault == "saver";
        constexpr int MiB = 1024 * 1024;
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QString seedDir = temp.filePath("seed");
        const QString cacheDir = temp.filePath("cache");
        QVERIFY(QDir().mkpath(seedDir));
        QVERIFY(QDir().mkpath(cacheDir));
        const QByteArray expected = makeMedia(saver ? 128 * MiB : MediaSize);
        QFile sourceFile(QDir(seedDir).filePath("fixture.wav"));
        QVERIFY(sourceFile.open(QIODevice::WriteOnly));
        QCOMPARE(sourceFile.write(expected), qint64(expected.size()));
        sourceFile.close();

        LocalTracker tracker;
        QVERIFY(tracker.open());
        const int uploadLimit = saver ? 16 * MiB : 256 * 1024;
        lt::session seeder(loopbackSeedSettings(uploadLimit));
        QStringList bindErrors;
        QVERIFY2(bitfly::test::awaitSeedPort(seeder, bindErrors),
                 qPrintable(bindErrors.join('\n')));
        tracker.setPeerPort(seeder.listen_port());

        lt::file_storage files;
        files.add_file("fixture.wav", expected.size());
        lt::create_flags_t createFlags;
        if (mode == "v1" || mode == "v1magnet")
            createFlags = lt::create_torrent::v1_only;
        else if (mode == "v2")
            createFlags = lt::create_torrent::v2_only;
        const int pieceSize = (mode == "v1" || mode == "v1magnet") ? 16 * 1024 : 256 * 1024;
        lt::create_torrent creator(files, saver ? MiB : pieceSize, createFlags);
        // libtorrent deliberately omits the ut_metadata extension for private torrents, so a
        // private fixture can never resolve from a magnet link. Keep the .torrent rows private
        // to exercise that path and make the magnet rows public, as real magnet swarms are.
        const bool magnetMode = mode == "v1magnet" || mode == "v2";
        creator.set_priv(!magnetMode);
        creator.add_tracker(tracker.announceUrl().toString(QUrl::FullyEncoded).toStdString());
        lt::set_piece_hashes(creator, QDir::toNativeSeparators(seedDir).toStdString());
        const lt::entry torrentEntry = creator.generate();
        std::vector<char> torrentBytes;
        lt::bencode(std::back_inserter(torrentBytes), torrentEntry);
        const QString torrentPath = temp.filePath("fixture.torrent");
        QFile torrentFile(torrentPath);
        QVERIFY(torrentFile.open(QIODevice::WriteOnly));
        QCOMPARE(torrentFile.write(torrentBytes.data(), qint64(torrentBytes.size())),
                 qint64(torrentBytes.size()));
        torrentFile.close();
        lt::error_code seedError;
        lt::add_torrent_params seedParams;
        seedParams.ti = std::make_shared<lt::torrent_info>(torrentPath.toStdString());
        seedParams.save_path = QDir::toNativeSeparators(seedDir).toStdString();
        seedParams.flags |= lt::torrent_flags::seed_mode;
        seedParams.flags &= ~(lt::torrent_flags::paused | lt::torrent_flags::auto_managed);
        const lt::torrent_handle seedHandle = seeder.add_torrent(std::move(seedParams), seedError);
        QVERIFY2(!seedError, seedError.message().c_str());
        seedHandle.set_upload_limit(uploadLimit);
        QTRY_VERIFY_WITH_TIMEOUT(seedHandle.status().is_seeding, 10000);
        QStringList seedDiagnostics;
        QTimer seedAlertTimer;
        connect(&seedAlertTimer, &QTimer::timeout, this,
                [&] { seedDiagnostics.append(peerDiagnostics(seeder)); });
        seedAlertTimer.start(25);

        auto engine = std::make_unique<bitfly::TorrentEngine>(cacheDir);
        engine->setDiscovery(false, false, false);
        if (fault == "quota")
            engine->setCacheLimitBytes(0);
        if (saver) {
            engine->setStorageSaver(true);
            engine->setCacheLimitBytes(8 * MiB);
        }
        QVariantList latestSessions;
        connect(engine.get(), &bitfly::TorrentEngine::sessionsChanged, this,
                [&](const QVariantList& value) { latestSessions = value; });
        QSignalSpy ready(engine.get(), &bitfly::TorrentEngine::streamReady);
        QVERIFY(ready.isValid());
        QVariantMap stateAtReady;
        connect(engine.get(), &bitfly::TorrentEngine::streamReady, this,
                [&](const QString& sessionId, const QString&) {
                    stateAtReady = findSession(latestSessions, sessionId);
                });
        QSignalSpy engineErrors(engine.get(), &bitfly::TorrentEngine::error);
        QVERIFY(engineErrors.isValid());
        QSignalSpy engineDiagnostics(engine.get(), &bitfly::TorrentEngine::diagnostic);
        QVERIFY(engineDiagnostics.isValid());
        QString engineInput = torrentPath;
        QString inputKind = QStringLiteral("torrent-file");
        if (mode == "v2" || mode == "v1magnet") {
            engineInput = QString::fromStdString(lt::make_magnet_uri(seedHandle)) +
                          QStringLiteral("&x.pe=127.0.0.1:") +
                          QString::number(seeder.listen_port());
            inputKind = QStringLiteral("magnet");
        }
        qInfo().noquote() << QStringLiteral("INTEGRATION_INPUT mode=%1 kind=%2 input=%3")
                                 .arg(mode, inputKind, engineInput);
        QElapsedTimer startupTimer;
        startupTimer.start();
        engine->add(engineInput);
        QTRY_VERIFY2_WITH_TIMEOUT(
            !latestSessions.isEmpty() &&
                !latestSessions.first().toMap().value("name").toString().isEmpty(),
            qPrintable(
                QStringLiteral(
                    "Torrent metadata did not resolve. mode=%1 sessions=%2 trackerAnnounces=%3 "
                    "seederPeers=%4 engineErrors=%5 engineDiagnostics=%6 seedDiagnostics=%7")
                    .arg(
                        mode,
                        QString::fromUtf8(QJsonDocument::fromVariant(latestSessions)
                                              .toJson(QJsonDocument::Compact)),
                        QString::number(tracker.requestCount()),
                        QString::number(seedHandle.status().num_peers),
                        [&] {
                            QStringList values;
                            for (const auto& value : engineErrors)
                                values.append(value.value(0).toString());
                            return values.join(QStringLiteral(" | "));
                        }(),
                        [&] {
                            QStringList values;
                            for (const auto& value : engineDiagnostics)
                                values.append(value.value(0).toString());
                            return values.join(QStringLiteral(" | "));
                        }(),
                        seedDiagnostics.join(QStringLiteral(" | ")))),
            20000);
        const QString id = latestSessions.first().toMap().value("id").toString();
        QVERIFY(!id.isEmpty());
        const QString sessionDir = QDir(cacheDir).filePath("torrents/" + id);
        const auto onlyMetadataOnDisk = [&] {
            QDirIterator files(sessionDir, QDir::Files | QDir::Hidden | QDir::System,
                               QDirIterator::Subdirectories);
            while (files.hasNext()) {
                const QFileInfo file(files.next());
                if (file.absolutePath() != sessionDir || !file.fileName().startsWith('.'))
                    return false;
            }
            return true;
        };
        if (mode == "v1magnet" || mode == "v2")
            QVERIFY(QFileInfo::exists(QDir(sessionDir).filePath(".magnet")));
        else
            QVERIFY(QFileInfo::exists(QDir(sessionDir).filePath(".torrent")));
        if (fault == "quota") {
            QTRY_VERIFY_WITH_TIMEOUT(
                !findSession(latestSessions, id).value("error").toString().isEmpty(), 10000);
            QCOMPARE(findSession(latestSessions, id).value("downloaded").toLongLong(), 0);
            QCOMPARE(ready.count(), 0);
            QVERIFY(QFileInfo::exists(QDir(cacheDir).filePath("torrents/" + id + "/.torrent")));

            // The rejected 8 MiB selection must not reserve space needed by another torrent.
            engine->setCacheLimitBytes(MiB);
            lt::file_storage smallFiles;
            smallFiles.add_file("small.wav", pieceSize);
            lt::create_torrent small(smallFiles, pieceSize, lt::create_torrent::v1_only);
            small.set_priv(true);
            const auto hash =
                QCryptographicHash::hash(expected.left(pieceSize), QCryptographicHash::Sha1);
            small.set_hash(lt::piece_index_t(0), lt::sha1_hash(hash.constData()));
            std::vector<char> bytes;
            lt::bencode(std::back_inserter(bytes), small.generate());
            QFile file(temp.filePath("small.torrent"));
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(bytes.data(), qint64(bytes.size())), qint64(bytes.size()));
            file.close();
            QSignalSpy added(engine.get(), &bitfly::TorrentEngine::sessionAdded);
            QSignalSpy removed(engine.get(), &bitfly::TorrentEngine::removalFinished);
            engine->add(file.fileName());
            QCOMPARE(added.count(), 1);
            const auto smallId = added.first().at(0).toString();
            QTRY_VERIFY_WITH_TIMEOUT(engine->describe(smallId + "/0").has_value(), 5000);
            QVERIFY(!findSession(latestSessions, id).value("error").toString().isEmpty());
            engine->remove(smallId, true);
            QTRY_COMPARE_WITH_TIMEOUT(removed.count(), 1, 5000);
            QVERIFY(removed.first().at(2).toBool());

            engine->setCacheLimitBytes(64 * 1024 * 1024);
        }
        // The only playable file is auto-selected. If it finished buffering
        // during the metadata wait, selecting it again is a second Play request.
        if (ready.isEmpty())
            engine->select(id, 0);
        if (ready.isEmpty() && !ready.wait(60000)) {
            const QString snapshot =
                QString::fromUtf8(QJsonDocument::fromVariant(findSession(latestSessions, id))
                                      .toJson(QJsonDocument::Compact));
            QStringList errors;
            for (const auto& error : engineErrors)
                errors.append(error.value(0).toString());
            for (const auto& diagnostic : engineDiagnostics)
                errors.append(diagnostic.value(0).toString());
            const QString diagnostic =
                QStringLiteral("Timed out waiting for verified startup buffer. snapshot=%1 "
                               "engineErrors=%2 trackerAnnounces=%3 seederPeers=%4")
                    .arg(snapshot, errors.join(QStringLiteral(" | ")),
                         QString::number(tracker.requestCount()),
                         QString::number(seedHandle.status().num_peers));
            const auto seedStatus = seedHandle.status();
            const QString seederState =
                QStringLiteral(
                    "seeder_state=%1 paused=%2 seeding=%3 progress=%4 seedDiagnostics=%5")
                    .arg(int(seedStatus.state))
                    .arg(bool(seedStatus.flags & lt::torrent_flags::paused))
                    .arg(seedStatus.is_seeding)
                    .arg(seedStatus.progress_ppm)
                    .arg(seedDiagnostics.join(QStringLiteral(" | ")));
            QFAIL(qPrintable(diagnostic + QLatin1Char(' ') + seederState));
        }
        QCOMPARE(ready.count(), 1);
        QCOMPARE(ready.first().at(0).toString(), id);
        const qint64 startupMs = startupTimer.elapsed();
        QCOMPARE(stateAtReady.value("buffer").toDouble(), 1.0);
        QVERIFY(!engine->describe(id + "/invalid").has_value());
        QVERIFY(engine->readVerified(id + "/invalid", 0, 4096).isEmpty());
        QCOMPARE(engine->readVerified(id + "/0", 16377, 8192), expected.mid(16377, 8192));
        QCOMPARE(stateAtReady.value("selected").toInt(), 0);
        QCOMPARE(stateAtReady.value("storageSaver").toBool(), saver);
        QVERIFY(!stateAtReady.value("selectedName").toString().isEmpty());
        QVERIFY(!stateAtReady.value("savePath").toString().isEmpty());
        QCOMPARE(stateAtReady.value("uploadLimitKiB").toInt(), 64);
        QCOMPARE(stateAtReady.value("downloadLimitKiB").toInt(), 0);
        QVERIFY(stateAtReady.contains("uploaded"));
        QVERIFY(stateAtReady.contains("uploadRate"));
        if (mode == "v1" && fault.isEmpty()) {
            const QString activePath = stateAtReady.value("savePath").toString();
            const QString nextRoot = temp.filePath("next-cache");
            QVERIFY(QDir().mkpath(nextRoot));
            engine->setStorageRoot(nextRoot);
            QCOMPARE(findSession(latestSessions, id).value("savePath").toString(), activePath);
        }
        const QString streamId = ready.first().at(1).toString();
        QCOMPARE(streamId, id + "/0");
        const QVariantMap readyState = findSession(latestSessions, id);
        QVERIFY(!readyState.isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(findSession(latestSessions, id).value("downloaded").toLongLong() >=
                                     2 * 1024 * 1024,
                                 10000);
        const qint64 downloadedAtReady =
            findSession(latestSessions, id).value("downloaded").toLongLong();
        QVERIFY2(downloadedAtReady < expected.size(),
                 qPrintable(
                     QStringLiteral("Fixture completed before streamReady in %1 mode").arg(mode)));

        auto http = std::make_unique<bitfly::HttpServer>(engine.get());
        connect(engine.get(), &bitfly::TorrentEngine::verifiedDataAvailable, http.get(),
                &bitfly::HttpServer::notifyDataAvailable, Qt::QueuedConnection);
        QVERIFY(http->start());
        const QUrl streamUrl = http->url(streamId);
        QVERIFY(streamUrl.isValid());
        QElapsedTimer seekTimer;
        seekTimer.start();
        QList<QPair<qint64, qint64>> ranges;
        if (saver) {
            // Cross both the 96 MiB storage limit and the shared 64 MiB read cache.
            for (int offset = 0; offset < 104 * MiB; offset += 8 * MiB)
                ranges.append({offset, offset + 8 * MiB - 1});
        } else {
            ranges = {{0, 64 * 1024 - 1},
                      {4 * MiB + 37, 4 * MiB + 37 + 16383},
                      {MediaSize - 32768, MediaSize - 1}};
        }
        for (const auto& range : ranges) {
            const HttpResult response = getRange(streamUrl, range.first, range.second);
            QVERIFY2(
                response.error.isEmpty(),
                qPrintable(
                    QStringLiteral("%1 range=%2-%3 received=%4 snapshot=%5 "
                                   "seederPeers=%6 engineDiagnostics=%7 seedDiagnostics=%8")
                        .arg(
                            response.error, QString::number(range.first),
                            QString::number(range.second), QString::number(response.body.size()),
                            QString::fromUtf8(
                                QJsonDocument::fromVariant(findSession(latestSessions, id))
                                    .toJson(QJsonDocument::Compact)),
                            QString::number(seedHandle.status().num_peers),
                            [&] {
                                QStringList values;
                                for (const auto& value : engineDiagnostics)
                                    values.append(value.value(0).toString());
                                return values.mid(qMax<qsizetype>(0, values.size() - 20))
                                    .join(QStringLiteral(" | "));
                            }(),
                            seedDiagnostics.mid(qMax<qsizetype>(0, seedDiagnostics.size() - 20))
                                .join(QStringLiteral(" | ")))));
            QCOMPARE(response.status, 206);
            QCOMPARE(response.body, expected.mid(range.first, range.second - range.first + 1));
            if (saver) {
                QVERIFY2(onlyMetadataOnDisk(), "Storage saver wrote a payload file.");
                QVERIFY(findSession(latestSessions, id).value("downloaded").toLongLong() <=
                        96 * MiB);
            }
        }
        if (saver) {
            QTRY_VERIFY_WITH_TIMEOUT(
                findSession(latestSessions, id).value("storageRollovers").toInt() > 0, 5000);
            QCOMPARE(ready.count(), 1);
            constexpr qint64 rewindOffset = 4 * MiB + 37;
            QVERIFY(engine->readVerified(streamId, rewindOffset, 4096).isEmpty());
            const auto uploaded = seedHandle.status().total_payload_upload;
            const auto rewind = getRange(streamUrl, rewindOffset, rewindOffset + 4095);
            QVERIFY2(rewind.error.isEmpty(), qPrintable(rewind.error));
            QCOMPARE(rewind.status, 206);
            QCOMPARE(rewind.body, expected.mid(rewindOffset, 4096));
            QVERIFY(seedHandle.status().total_payload_upload > uploaded);
        }
        qInfo().noquote()
            << QStringLiteral(
                   "INTEGRATION_METRICS mode=%1 downloaded_at_stream_ready=%2 seek_ranges_ms=%3 "
                   "startup_ms=%4")
                   .arg(mode)
                   .arg(downloadedAtReady)
                   .arg(seekTimer.elapsed())
                   .arg(startupMs);

        const QString vlcPath = qEnvironmentVariable("BITFLY_TEST_VLC");
        if (!vlcPath.isEmpty()) {
            QVERIFY2(
                QFileInfo(vlcPath).isFile(),
                qPrintable(
                    QStringLiteral("BITFLY_TEST_VLC is not an executable file: %1").arg(vlcPath)));
            const QString decodedPath =
                temp.filePath(QStringLiteral("vlc-decoded-%1.wav").arg(mode));
            struct VlcResult {
                bool finished = false;
                bool timedOut = false;
                QProcess::ExitStatus exitStatus = QProcess::CrashExit;
                int exitCode = -1;
                QString output;
                QString log;
            };
            const auto runVlc = [&](const QString& input, const QString& outputPath,
                                    const QString& logPath) {
                VlcResult result;
                QFile::remove(outputPath);
                QFile::remove(logPath);
                const QString sout =
                    QStringLiteral("#transcode{acodec=s16l,channels=1,samplerate=48000}:"
                                   "std{access=file,mux=wav,dst=%1}")
                        .arg(QDir::toNativeSeparators(outputPath));
                QProcess vlc;
                vlc.setProcessChannelMode(QProcess::MergedChannels);
                QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
                env.remove("QT_PLUGIN_PATH");
                env.remove("QT_QPA_PLATFORM_PLUGIN_PATH");
                env.insert("PATH", QFileInfo(vlcPath).absolutePath() + QLatin1Char(';') +
                                       qEnvironmentVariable("SystemRoot") +
                                       QStringLiteral("\\System32;") +
                                       qEnvironmentVariable("SystemRoot"));
                vlc.setProcessEnvironment(env);
                QEventLoop vlcLoop;
                QTimer vlcTimeout;
                vlcTimeout.setSingleShot(true);
                QObject::connect(&vlc, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                                 &vlcLoop, [&](int, QProcess::ExitStatus) {
                                     result.finished = true;
                                     vlcLoop.quit();
                                 });
                QObject::connect(&vlc, &QProcess::errorOccurred, &vlcLoop,
                                 [&](QProcess::ProcessError) { vlcLoop.quit(); });
                QObject::connect(&vlcTimeout, &QTimer::timeout, &vlc, [&] {
                    result.timedOut = true;
                    vlc.kill();
                    vlcLoop.quit();
                });
                const QStringList vlcArgs{"--no-one-instance",    "--intf=dummy",   "--no-video",
                                          "--play-and-exit",      "--stop-time=1",  "--no-loop",
                                          "--no-repeat",          "--file-logging", "--verbose=2",
                                          "--logfile=" + logPath, "--sout=" + sout, input};
                vlc.start(vlcPath, vlcArgs);
                vlcTimeout.start(30000);
                if (!result.finished && vlc.state() != QProcess::NotRunning)
                    vlcLoop.exec();
                if (vlcTimeout.isActive())
                    vlcTimeout.stop();
                if (vlc.state() != QProcess::NotRunning) {
                    vlc.kill();
                    vlc.waitForFinished(3000);
                }
                result.exitStatus = vlc.exitStatus();
                result.exitCode = vlc.exitCode();
                result.output = QString::fromLocal8Bit(vlc.readAllStandardOutput());
                QFile log(logPath);
                if (log.open(QIODevice::ReadOnly))
                    result.log = QString::fromLocal8Bit(log.readAll());
                return result;
            };
            const QString localOutput = temp.filePath(QStringLiteral("vlc-local-%1.wav").arg(mode));
            const QString localLog = temp.filePath(QStringLiteral("vlc-local-%1.log").arg(mode));
            const VlcResult localResult =
                runVlc(QUrl::fromLocalFile(sourceFile.fileName()).toString(QUrl::FullyEncoded),
                       localOutput, localLog);
            if (localResult.timedOut || !localResult.finished ||
                localResult.exitStatus != QProcess::NormalExit || localResult.exitCode != 0) {
                temp.setAutoRemove(false);
                QFAIL(qPrintable(QStringLiteral("VLC local-file baseline failed: timed_out=%1 "
                                                "finished=%2 status=%3 code=%4 "
                                                "stdout=%5 log=%6 artifacts=%7")
                                     .arg(localResult.timedOut)
                                     .arg(localResult.finished)
                                     .arg(int(localResult.exitStatus))
                                     .arg(localResult.exitCode)
                                     .arg(localResult.output, localResult.log, temp.path())));
            }
            qInfo().noquote() << QStringLiteral("VLC_LOCAL_DECODE_OK mode=%1 bytes=%2")
                                     .arg(mode)
                                     .arg(QFileInfo(localOutput).size());

            const QString vlcLog = temp.filePath(QStringLiteral("vlc-stream-%1.log").arg(mode));
            const VlcResult vlcResult =
                runVlc(streamUrl.toString(QUrl::FullyEncoded), decodedPath, vlcLog);
            if (vlcResult.timedOut || !vlcResult.finished ||
                vlcResult.exitStatus != QProcess::NormalExit || vlcResult.exitCode != 0) {
                temp.setAutoRemove(false);
                QFAIL(qPrintable(
                    QStringLiteral(
                        "VLC HTTP decode failed: timed_out=%1 finished=%2 status=%3 code=%4 "
                        "stdout=%5 log=%6 artifacts=%7")
                        .arg(vlcResult.timedOut)
                        .arg(vlcResult.finished)
                        .arg(int(vlcResult.exitStatus))
                        .arg(vlcResult.exitCode)
                        .arg(vlcResult.output, vlcResult.log, temp.path())));
            }
            QFile decoded(decodedPath);
            QVERIFY2(decoded.open(QIODevice::ReadOnly),
                     qPrintable(QStringLiteral("VLC did not produce output: %1").arg(decodedPath)));
            const QByteArray wavHeader = decoded.read(44);
            QVERIFY(wavHeader.size() == 44);
            QCOMPARE(wavHeader.left(4), QByteArray("RIFF"));
            QCOMPARE(wavHeader.mid(8, 4), QByteArray("WAVE"));
            QVERIFY2(qFromLittleEndian<quint32>(
                         reinterpret_cast<const uchar*>(wavHeader.constData() + 40)) > 0,
                     "VLC produced a WAV container without decoded audio samples.");
            qInfo().noquote()
                << QStringLiteral("VLC_DECODE_OK mode=%1 bytes=%2").arg(mode).arg(decoded.size());
        }

        QVERIFY(awaitStop(*engine));
        http.reset();
        engine.reset();

        if (fault == "resume") {
            QFile resume(QDir(sessionDir).filePath(".fastresume"));
            QVERIFY(resume.size() > 0);
            QVERIFY(QFileInfo::exists(
                QDir(sessionDir).filePath(mode == "v2" ? ".magnet" : ".torrent")));
            QVERIFY(QFileInfo::exists(QDir(sessionDir).filePath("data/fixture.wav")));
            QVERIFY(resume.open(QIODevice::WriteOnly | QIODevice::Truncate));
            const QByteArray corrupt("not bencoded resume data");
            QCOMPARE(resume.write(corrupt), qint64(corrupt.size()));
            resume.close();
        }

        auto restored = std::make_unique<bitfly::TorrentEngine>(cacheDir);
        restored->setDiscovery(false, false, false);
        if (saver)
            restored->setCacheLimitBytes(8 * MiB);
        QVariantList restoredSessions;
        connect(restored.get(), &bitfly::TorrentEngine::sessionsChanged, this,
                [&](const QVariantList& value) { restoredSessions = value; });
        QSignalSpy restoredReady(restored.get(), &bitfly::TorrentEngine::streamReady);
        QVERIFY(restoredReady.isValid());
        QSignalSpy restoreDiagnostics(restored.get(), &bitfly::TorrentEngine::diagnostic);
        restored->restore();
        QTRY_VERIFY_WITH_TIMEOUT(!findSession(restoredSessions, id).isEmpty(), 20000);
        QTRY_VERIFY_WITH_TIMEOUT(restoredReady.count() > 0, 60000);
        const auto restoredMap = findSession(restoredSessions, id);
        QCOMPARE(restoredMap.value("selected").toInt(), 0);
        QCOMPARE(restoredMap.value("storageSaver").toBool(), saver);
        QVERIFY(restoredMap.value("magnet").toString().contains("&tr="));
        QTRY_VERIFY_WITH_TIMEOUT(
            findSession(restoredSessions, id).value("downloaded").toLongLong() > 0, 10000);
        auto restoredHttp = std::make_unique<bitfly::HttpServer>(restored.get());
        connect(restored.get(), &bitfly::TorrentEngine::verifiedDataAvailable, restoredHttp.get(),
                &bitfly::HttpServer::notifyDataAvailable, Qt::QueuedConnection);
        QVERIFY(restoredHttp->start());
        const HttpResult resumed = getRange(restoredHttp->url(id + "/0"), 0, 8191);
        QVERIFY2(resumed.error.isEmpty(), qPrintable(resumed.error));
        QCOMPARE(resumed.status, 206);
        QCOMPARE(resumed.body, expected.left(8192));
        if (saver)
            QVERIFY(onlyMetadataOnDisk());
        if (fault == "resume") {
            bool fallbackObserved = false;
            for (const auto& diagnostic : restoreDiagnostics)
                fallbackObserved |= diagnostic.first().toString().contains("falling back");
            QVERIFY2(fallbackObserved, "Corrupt resume must use stored metadata, not stale state.");
        }
        if (mode == "v1" && fault.isEmpty()) {
            const qint64 firstOffset = 3 * 1024 * 1024, secondOffset = 6 * 1024 * 1024;
            QVERIFY(restored->readVerified(id + "/0", firstOffset, 4096).isEmpty());
            QVERIFY(restored->readVerified(id + "/0", secondOffset, 4096).isEmpty());
            restored->demand(id + "/0", firstOffset, 64 * 1024);
            restored->demand(id + "/0", secondOffset, 64 * 1024);
            QTRY_VERIFY_WITH_TIMEOUT(
                !restored->readVerified(id + "/0", firstOffset, 4096).isEmpty() &&
                    !restored->readVerified(id + "/0", secondOffset, 4096).isEmpty(),
                60000);
            QCOMPARE(restored->readVerified(id + "/0", firstOffset, 4096),
                     expected.mid(firstOffset, 4096));
            QCOMPARE(restored->readVerified(id + "/0", secondOffset, 4096),
                     expected.mid(secondOffset, 4096));
            QSignalSpy removed(restored.get(), &bitfly::TorrentEngine::removalFinished);
            restored->remove(id, true);
            QTRY_COMPARE_WITH_TIMEOUT(removed.count(), 1, 10000);
            QVERIFY(removed.first().at(1).toBool());
            QVERIFY(removed.first().at(2).toBool());
            QVERIFY(!QFileInfo::exists(sessionDir));
            restored->reopen(id, engineInput);
            QTRY_VERIFY_WITH_TIMEOUT(
                !findSession(restoredSessions, id).value("name").toString().isEmpty(), 10000);
            QCOMPARE(
                QDir::cleanPath(findSession(restoredSessions, id).value("savePath").toString()),
                QDir::cleanPath(QDir(sessionDir).filePath("data")));
        }
        QVERIFY(awaitStop(*restored));
    }
};

QTEST_GUILESS_MAIN(IntegrationTests)
#include "integration_tests.moc"
