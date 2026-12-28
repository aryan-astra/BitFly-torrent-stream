#pragma once

#include <QStringList>
#include <QTest>
#include <libtorrent/alert_types.hpp>
#include <libtorrent/session.hpp>
#include <vector>

namespace bitfly::test {

// An ephemeral TCP port can be occupied for UDP. If libtorrent abandons that
// listener, polling listen_port() alone will never create a new one.
inline bool awaitSeedPort(libtorrent::session& seeder, QStringList& errors) {
    for (int attempt = 0; attempt < 5; ++attempt) {
        if (attempt)
            seeder.reopen_network_sockets({});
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
