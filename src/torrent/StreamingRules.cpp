#include "StreamingRules.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <limits>

namespace bitfly {
namespace {
constexpr int MaxScheduledLookAhead = 4096;
// libtorrent scans its time-critical list for each deadline update. Keep
// that work small even with tiny pieces and the largest read-ahead setting.
constexpr int MaxActiveDeadlines = 256;
constexpr int MaxQueuedReads = 128;
constexpr qint64 ProbeBytes = 64 * 1024;
} // namespace

bool isSafeTorrentPath(const QString& path) {
    if (path.isEmpty() || path.startsWith('/') || path.startsWith('\\') || path.contains(':'))
        return false;
    const auto parts = QString(path).replace('\\', '/').split('/', Qt::KeepEmptyParts);
    static const QRegularExpression invalid("[<>:\"|?*\\x00-\\x1f]");
    static const QRegularExpression reserved(
        "^(con|prn|aux|nul|conin\\$|conout\\$|com[1-9¹²³]|lpt[1-9¹²³])(\\..*)?$",
        QRegularExpression::CaseInsensitiveOption);
    for (const QString& part : parts) {
        if (part.isEmpty() || part.size() > 255 || part == "." || part == ".." ||
            part.endsWith('.') || part.endsWith(' ') || invalid.match(part).hasMatch() ||
            reserved.match(part).hasMatch())
            return false;
    }
    return true;
}

bool sameManagedPath(const QString& expected, const QString& reported) {
    if (expected.isEmpty() || reported.isEmpty())
        return false;
    const QString lhs = QDir::cleanPath(QFileInfo(expected).absoluteFilePath());
    const QString rhs = QDir::cleanPath(QFileInfo(reported).absoluteFilePath());
#ifdef Q_OS_WIN
    return QString::compare(lhs, rhs, Qt::CaseInsensitive) == 0;
#else
    return lhs == rhs;
#endif
}

QList<int> scheduledPieces(qint64 fileOffset, qint64 fileSize, qint64 demandOffset,
                           qint64 demandLength, int pieceSize, int pieceCount, int lookAhead) {
    QList<int> out;
    if (fileOffset < 0 || fileSize <= 0 || demandOffset < 0 || demandLength <= 0 ||
        pieceSize <= 0 || pieceCount <= 0 || lookAhead <= 0 || demandOffset >= fileSize)
        return out;
    const int boundedLookAhead = std::min(lookAhead, MaxScheduledLookAhead);
    const qint64 max = std::numeric_limits<qint64>::max();
    if (demandOffset > max - fileOffset)
        return out;
    const qint64 start = fileOffset + demandOffset;
    const qint64 length = std::min(demandLength, fileSize - demandOffset);
    if (length <= 0 || length > max - start)
        return out;
    const qint64 end = start + length;
    const qint64 first = start / pieceSize;
    const qint64 last = (end - 1) / pieceSize;
    if (first > std::numeric_limits<int>::max() || last > std::numeric_limits<int>::max())
        return out;
    for (qint64 p = first; p <= last && p < pieceCount && out.size() < boundedLookAhead; ++p)
        out.append(int(p));
    return out;
}

bool StreamWindow::seeksFrom(const StreamWindow& previous) const {
    // A single HTTP refill can advance by dozens of small pieces.
    return first >= 0 && previous.first >= 0 &&
           (first < previous.first || first > previous.requestedLast + 1 ||
            first > previous.last());
}

StreamWindow planStreamWindow(const StreamWindow& previous, qint64 nowMs, qint64 fileOffset,
                              qint64 fileSize, qint64 offset, qint64 length, int pieceSize,
                              int pieceCount, qint64 aheadBytes, int payloadRate) {
    if (pieceSize <= 0 || length <= 0 || aheadBytes <= 0)
        return {};
    // Aim for eight seconds at the observed rate. Start with at least two
    // pieces or 2 MiB. A short range probe only needs the pieces it touches.
    const qint64 target = std::max({2LL * 1024 * 1024, 2LL * pieceSize, 8LL * payloadRate});
    const qint64 bytes = std::min(aheadBytes, length <= ProbeBytes ? length : target);
    const int cap = int(std::clamp<qint64>(aheadBytes / pieceSize, 1, MaxActiveDeadlines));
    const auto pieces =
        scheduledPieces(fileOffset, fileSize, offset, bytes, pieceSize, pieceCount, cap);
    if (pieces.isEmpty())
        return {};
    StreamWindow next;
    next.first = pieces.first();
    const qint64 requested = std::min({length, bytes, fileSize - offset});
    next.requestedLast =
        int(std::min<qint64>(pieces.last(), (fileOffset + offset + requested - 1) / pieceSize));
    if (next.first == previous.first && next.requestedLast == previous.requestedLast &&
        pieces.last() == previous.last())
        return previous;

    const bool seek = next.seeksFrom(previous);
    const int spacing =
        payloadRate > 0 ? int(std::clamp<qint64>(qint64(pieceSize) * 1000 / payloadRate, 1, 1200))
                        : 100;
    const int urgentCount = next.requestedLast - next.first + 1;
    // The head is due immediately. Keep the whole requested prefix inside
    // one scheduling tick, then space speculative pieces by transfer time.
    const int urgentStep = std::min(spacing, std::max(1, 200 / urgentCount));
    next.due.reserve(pieces.size());
    for (int piece : pieces) {
        qint64 due = nowMs + (std::min(piece, next.requestedLast) - next.first) * urgentStep +
                     std::max(0, piece - next.requestedLast) * spacing;
        if (!seek && previous.contains(piece)) {
            const qint64 old = previous.due.at(piece - previous.first);
            const bool promoted = piece == next.first ||
                                  (piece > previous.requestedLast && piece <= next.requestedLast);
            due = promoted ? std::min(old, due) : old;
        }
        if (!next.due.isEmpty())
            due = std::max(due, next.due.last() + 1);
        next.due.append(due);
    }
    return next;
}

bool needsStorageReset(const QSet<int>& issued, const QSet<int>& requested, int capacity) {
    auto remaining = capacity - issued.size();
    for (int piece : requested)
        if (!issued.contains(piece) && --remaining < 0)
            return true;
    return remaining < 0;
}

QList<int> prioritizeReads(const QList<int>& waiting, const QList<int>& requested,
                           bool background) {
    // Keep the foreground at the front, but retain outstanding ranges from
    // other clients. A new request must never flush the entire queue.
    QList<int> ordered;
    QSet<int> seen;
    auto append = [&](int piece) {
        if (ordered.size() < MaxQueuedReads && !seen.contains(piece)) {
            ordered.append(piece);
            seen.insert(piece);
        }
    };
    // Preserve both active disk slots, but put a probe before speculative
    // reads left behind by earlier requests.
    if (background)
        for (int i = 0; i < 2 && i < waiting.size(); ++i)
            append(waiting.at(i));
    for (int piece : requested)
        append(piece);
    for (int piece : waiting)
        append(piece);
    return ordered;
}

} // namespace bitfly
