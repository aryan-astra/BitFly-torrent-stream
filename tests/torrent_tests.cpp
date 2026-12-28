#include "../src/torrent/StorageBudget.h"
#include "../src/torrent/StreamingRules.h"
#include <QtTest>
#include <algorithm>
#include <limits>

class TorrentTests final : public QObject {
    Q_OBJECT
  private slots:
    void rejectsUnsafeTorrentPaths() {
        QVERIFY(bitfly::isSafeTorrentPath("Season 1/Episode 01.mkv"));
        QVERIFY(!bitfly::isSafeTorrentPath("../outside.mkv"));
        QVERIFY(!bitfly::isSafeTorrentPath("C:/outside.mkv"));
        QVERIFY(!bitfly::isSafeTorrentPath("folder\\..\\outside.mkv"));
        QVERIFY(!bitfly::isSafeTorrentPath("folder/CON.txt"));
        QVERIFY(!bitfly::isSafeTorrentPath("folder/name. "));
        QVERIFY(!bitfly::isSafeTorrentPath("folder//file.mkv"));
    }

    void matchesOnlyTheExpectedManagedPath() {
        QVERIFY(bitfly::sameManagedPath("cache/session/data", "cache/session/./data"));
        QVERIFY(!bitfly::sameManagedPath("cache/session-a/data", "cache/session-b/data"));
        QVERIFY(!bitfly::sameManagedPath(QString(), "cache/session/data"));
    }

    void schedulesRequestedPiecesFirstAndBoundsLookAhead() {
        QCOMPARE(bitfly::scheduledPieces(0, 1000, 130, 200, 100, 10), QList<int>({1, 2, 3}));
        QCOMPARE(bitfly::scheduledPieces(950, 100, 20, 10, 100, 11), QList<int>({9}));
        QCOMPARE(bitfly::scheduledPieces(0, 1000, 0, 1000, 100, 10, 4), QList<int>({0, 1, 2, 3}));
        QCOMPARE(bitfly::scheduledPieces(0, 1000, 0, 1000, 100, 10, 1), QList<int>({0}));
        const auto afterPlayhead = bitfly::scheduledPieces(0, 10000, 350, 1000, 100, 100, 20);
        QCOMPARE(afterPlayhead.first(), 3);
        QVERIFY(std::all_of(afterPlayhead.begin(), afterPlayhead.end(),
                            [](int piece) { return piece >= 3; }));
        QVERIFY(bitfly::scheduledPieces(0, 0, 0, 10, 100, 10).isEmpty());
        QVERIFY(bitfly::scheduledPieces(0, 100, 101, 10, 100, 10).isEmpty());
        QVERIFY(bitfly::scheduledPieces(std::numeric_limits<qint64>::max() - 2, 10, 3, 1, 100, 10)
                    .isEmpty());
        QVERIFY(bitfly::scheduledPieces(std::numeric_limits<qint64>::max() - 4, 10, 0, 10, 100, 10)
                    .isEmpty());
        const auto bounded = bitfly::scheduledPieces(0, 10000, 0, 10000, 1, 10000, 10000);
        QCOMPARE(bounded.size(), 4096);
        QCOMPARE(bounded.first(), 0);
        QCOMPARE(bounded.last(), 4095);
    }

    void advancesStartupBufferAcrossBoundedSchedulingWindows() {
        constexpr qint64 pieceSize = 16 * 1024;
        constexpr qint64 startupBytes = 2 * 1024 * 1024;
        constexpr int lookAhead = 24;
        constexpr int pieceCount = int(startupBytes / pieceSize);
        qint64 offset = 0;
        int windows = 0;
        while (offset < startupBytes) {
            const auto pieces =
                bitfly::scheduledPieces(0, startupBytes, offset, startupBytes - offset,
                                        int(pieceSize), pieceCount, lookAhead);
            QVERIFY(!pieces.isEmpty());
            QCOMPARE(pieces.first(), int(offset / pieceSize));
            QVERIFY(pieces.size() <= lookAhead);
            offset += qint64(pieces.size()) * pieceSize;
            ++windows;
        }
        QCOMPARE(offset, startupBytes);
        QCOMPARE(windows, 6);
    }

    void prioritizesSeekOverOverduePiecesAndKeepsSequentialDeadlines() {
        constexpr int piece = 16 * 1024;
        constexpr qint64 mib = 1024 * 1024;
        auto plan = [](const bitfly::StreamWindow& old, qint64 now, qint64 offset) {
            return bitfly::planStreamWindow(old, now, 0, 64 * mib, offset, mib, piece, 4096,
                                            32 * mib, mib);
        };
        const auto start = plan({}, 10, 0);
        QCOMPARE(start.first, 0);
        QCOMPARE(start.requestedLast, 63);
        QCOMPARE(start.due.first(), 10);
        QVERIFY(start.due.at(63) <= 210);
        const auto retry = plan(start, 300, 0);
        QCOMPARE(retry.due, start.due);
        const auto quick = plan(start, 11, mib / 2);
        QCOMPARE(quick.due.first(), 11);
        QCOMPARE(quick.due.at(1), start.due.at(33));
        // The HTTP server refreshes halfway through its 1 MiB demand.
        const auto slide = plan(retry, 310, mib / 2);
        QCOMPARE(slide.first, 32);
        QVERIFY(!slide.seeksFrom(retry));
        for (int index = slide.first; index <= retry.last(); ++index)
            QVERIFY(slide.due.at(index - slide.first) <= retry.due.at(index));
        for (int i = 1; i < slide.due.size(); ++i)
            QVERIFY(slide.due.at(i) > slide.due.at(i - 1));
        // A jump into the speculative tail must drop overdue work, even
        // though the new position overlaps the old prefetch window.
        const auto jump = plan(slide, 5000, 3 * mib);
        QVERIFY(slide.contains(jump.first));
        QVERIFY(jump.seeksFrom(slide));
        QCOMPARE(jump.first, 192);
        QCOMPARE(jump.due.first(), 5000);
        const auto back = plan(jump, 5010, mib);
        QVERIFY(back.seeksFrom(jump));
        QCOMPARE(back.first, 64);
        QCOMPARE(back.due.first(), 5010);
    }

    void adaptsReadAheadWithinBytePieceAndFileLimits() {
        constexpr int mib = 1024 * 1024;
        auto plan = [](int rate, qint64 limit) {
            return bitfly::planStreamWindow({}, 0, 0, 1024LL * mib, 0, mib, mib / 4, 4096, limit,
                                            rate);
        };
        const auto slow = plan(mib / 8, 256 * mib);
        const auto fast = plan(4 * mib, 256 * mib);
        QVERIFY(slow.last() < fast.last());
        QVERIFY(slow.due.at(4) > fast.due.at(4));
        QCOMPARE(plan(4 * mib, 8 * mib).due.size(), 32);
        QCOMPARE(plan(std::numeric_limits<int>::max(), 8192LL * mib).due.size(), 256);
        // A short unaligned probe needs both boundary pieces, no extra tail.
        const auto probe =
            bitfly::planStreamWindow({}, 40, 50, 8 * mib, mib - 60, 20, mib, 9, 8 * mib, mib);
        QCOMPARE(probe.first, 0);
        QCOMPARE(probe.last(), 1);
        QCOMPARE(probe.requestedLast, 1);
        const auto tail = bitfly::planStreamWindow(probe, 50, 50, 3 * mib, 3 * mib - 20, mib, mib,
                                                   9, 8 * mib, mib);
        QCOMPARE(tail.first, 3);
        QCOMPARE(tail.last(), 3);
        QVERIFY(bitfly::planStreamWindow({}, 0, 0, mib, mib, mib, mib, 1, mib, 0).due.isEmpty());
        QVERIFY(bitfly::planStreamWindow({}, 0, 0, mib, 0, mib, 0, 1, mib, 0).due.isEmpty());
    }

    void reservesSpaceOnlyOnTheDestinationVolume() {
        constexpr qint64 gib = 1024LL * 1024 * 1024;
        bitfly::StorageBudget oldDrive{"old", gib - 1, 20 * gib};
        bitfly::StorageBudget destination{"new", 4 * gib, 20 * gib};
        QVERIFY(oldDrive.underPressure());
        QVERIFY(!destination.underPressure());
        QVERIFY(!oldDrive.reserve("old", 1));

        // Existing work elsewhere cannot consume the destination's headroom.
        QVERIFY(destination.reserve("old", 8 * gib));
        // Two download folders on this drive must share its 1 GiB reserve.
        QVERIFY(destination.reserve("new", 2 * gib));
        QVERIFY(destination.reserve("new", gib));
        QVERIFY(!destination.reserve("new", 1));
        QVERIFY(!destination.underPressure());
        QCOMPARE(destination.available, gib);
    }

    void cacheQuotaIsSharedAcrossVolumes() {
        constexpr qint64 gib = 1024LL * 1024 * 1024;
        bitfly::StorageBudget destination{"new", 10 * gib, 3 * gib};
        QVERIFY(destination.reserve("old", 2 * gib));
        QVERIFY(!destination.reserve("new", gib + 1));
        QVERIFY(destination.reserve("new", gib));
        QVERIFY(destination.underPressure());
        QCOMPARE(destination.available, 9 * gib);
        QVERIFY(!destination.reserve("old", 1));
    }

    void storageBudgetCountsDistinctIssuedPiecesBeforeReceivingData() {
        const QSet<int> issued{1, 2, 3, 31};
        QVERIFY(!bitfly::needsStorageReset(issued, {1, 2, 31}, 4));
        QVERIFY(!bitfly::needsStorageReset(issued, {3, 4, 5}, 6));
        QVERIFY(bitfly::needsStorageReset(issued, {3, 4, 5}, 5));
        QVERIFY(bitfly::needsStorageReset(issued, {0}, 4));
        QVERIFY(!bitfly::needsStorageReset({}, {0, 31}, 2));
    }

    void concurrentReadsStayBoundedAndKeepTheNewestPlayheadFirst() {
        auto reads = bitfly::prioritizeReads({1, 2, 3}, {2, 3, 4}, false);
        QCOMPARE(reads, QList<int>({2, 3, 4, 1}));
        reads = bitfly::prioritizeReads(reads, {90, 91}, false);
        QCOMPARE(reads.first(), 90);
        reads = bitfly::prioritizeReads(reads, {1, 5}, true);
        QCOMPARE(reads.first(), 90);
        QCOMPARE(reads.at(1), 91);
        QCOMPARE(reads.at(2), 1);
        QCOMPARE(reads.count(1), 1);
        QVERIFY(reads.contains(5));
        for (int piece = 100; piece < 500; ++piece)
            reads = bitfly::prioritizeReads(reads, {piece}, false);
        QCOMPARE(reads.size(), 128);
        QCOMPARE(reads.first(), 499);
        const auto probe = bitfly::prioritizeReads(reads, {0}, true);
        QCOMPARE(probe.first(), 499);
        QVERIFY(probe.contains(0));
        QCOMPARE(probe.size(), 128);
    }
};

QTEST_APPLESS_MAIN(TorrentTests)
#include "torrent_tests.moc"
