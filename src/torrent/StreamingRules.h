#pragma once

#include <QList>
#include <QSet>
#include <QString>
#include <QtGlobal>

namespace bitfly {

// Pure, deterministic validation and scheduling helpers shared by the engine and tests.
bool isSafeTorrentPath(const QString& path);
bool sameManagedPath(const QString& expected, const QString& reported);
QList<int> scheduledPieces(qint64 fileOffset, qint64 fileSize, qint64 demandOffset,
                           qint64 demandLength, int pieceSize, int pieceCount, int lookAhead = 24);

// Absolute times on the engine's monotonic clock let a sliding window retain
// earlier deadlines even if the player retries a range or the peer rate changes.
struct StreamWindow {
    int first = -1;
    int requestedLast = -1;
    QList<qint64> due;

    int last() const {
        return due.isEmpty() ? -1 : first + int(due.size()) - 1;
    }
    bool contains(int piece) const {
        return first >= 0 && first <= piece && piece <= last();
    }
    bool seeksFrom(const StreamWindow& previous) const;
};

StreamWindow planStreamWindow(const StreamWindow& previous, qint64 nowMs, qint64 fileOffset,
                              qint64 fileSize, qint64 offset, qint64 length, int pieceSize,
                              int pieceCount, qint64 aheadBytes, int payloadRate);

QList<int> prioritizeReads(const QList<int>& waiting, const QList<int>& requested, bool background);

// Count issued pieces, including outstanding or cancelled peer requests.
bool needsStorageReset(const QSet<int>& issued, const QSet<int>& requested, int capacity);

} // namespace bitfly
