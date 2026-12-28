#pragma once

#include <QByteArray>
#include <QtGlobal>

namespace bitfly {

// Start with the destination's available space and the shared cache headroom.
// Other volumes consume only the shared quota, even if they are already full.
struct StorageBudget {
    static constexpr qint64 Reserve = 1024LL * 1024 * 1024;
    QByteArray volume;
    qint64 available = 0;
    qint64 quotaFree = 0;

    bool underPressure() const {
        return quotaFree <= 0 || available < Reserve;
    }

    bool reserve(const QByteArray& fileVolume, qint64 remaining) {
        if (remaining < 0 || remaining > quotaFree)
            return false;
        if (fileVolume == volume && remaining > 0) {
            if (available < Reserve || remaining > available - Reserve)
                return false;
            available -= remaining;
        }
        quotaFree -= remaining;
        return true;
    }
};

} // namespace bitfly
