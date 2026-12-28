#pragma once

#include <QRandomGenerator>
#include <QStringList>
#include <QTcpServer>
#include <QTest>
#include <QUdpSocket>
#include <libtorrent/alert_types.hpp>
#include <libtorrent/session.hpp>
#include <libtorrent/settings_pack.hpp>
#include <string>
#include <vector>

namespace bitfly::test {

// Windows can allocate consecutive TCP ports from a range reserved for UDP.
// libtorrent needs both sockets even for a TCP-only peer. After a bind failure,
// try unrelated dynamic ports on loopback and check both protocols first.
inline quint16 availableSeedPort() {
    for (int i = 0; i < 32; ++i) {
        const auto port = static_cast<quint16>(QRandomGenerator::global()->bounded(49152, 65536));
        QUdpSocket udp;
        QTcpServer tcp;
        if (udp.bind(QHostAddress::LocalHost, port, QAbstractSocket::DontShareAddress) &&
            tcp.listen(QHostAddress::LocalHost, port))
            return port;
    }
    return 0;
}

inline bool awaitSeedPort(libtorrent::session& seeder, QStringList& errors) {
    for (int attempt = 0; attempt < 5; ++attempt) {
        if (attempt) {
            const auto port = availableSeedPort();
            if (!port) {
                errors.append(QStringLiteral("No loopback port accepted both TCP and UDP."));
                break;
            }
            // Changing listen_interfaces reopens the sockets. Keep retrying if
            // another process claimed the port between the probe and the bind.
            libtorrent::settings_pack settings;
            settings.set_str(libtorrent::settings_pack::listen_interfaces,
                             "127.0.0.1:" + std::to_string(port));
            seeder.apply_settings(settings);
        }
        if (QTest::qWaitFor([&] { return seeder.listen_port() != 0; }, 2000))
            return true;
        std::vector<libtorrent::alert*> alerts;
        seeder.pop_alerts(&alerts);
        for (const auto* alert : alerts)
            if (libtorrent::alert_cast<libtorrent::listen_failed_alert>(alert))
                errors.append(QString::fromStdString(alert->message()));
    }
    errors.prepend(QStringLiteral("The loopback seeder could not open a listening socket."));
    return false;
}

} // namespace bitfly::test
