#include "TorrentEngine.h"
#include "StreamingDisk.h"

#include <QCollator>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStorageInfo>
#include <QUuid>
#include <algorithm>
#include <cstdint>
#include <exception>
#include <limits>
#include <utility>

#include <libtorrent/add_torrent_params.hpp>
#include <libtorrent/alert_types.hpp>
#include <libtorrent/error_code.hpp>
#include <libtorrent/load_torrent.hpp>
#include <libtorrent/magnet_uri.hpp>
#include <libtorrent/read_resume_data.hpp>
#include <libtorrent/session.hpp>
#include <libtorrent/settings_pack.hpp>
#include <libtorrent/torrent_info.hpp>
#include <libtorrent/torrent_status.hpp>
#include <libtorrent/write_resume_data.hpp>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace bitfly {
namespace lt = libtorrent;
namespace {
constexpr qint64 MaxTorrentBytes = 32 * 1024 * 1024;
constexpr qint64 LowDiskFreeBytes = 1024LL * 1024 * 1024;
constexpr qint64 StartupBytes = 2 * 1024 * 1024;
constexpr int CachePieceLookAhead = 24;
constexpr int CacheConcurrentReads = 2;
constexpr int MaxTorrentFiles = 10000;
constexpr int MaxTorrentPieces = 2000000;
constexpr int MaxPieceBytes = 16 * 1024 * 1024;
constexpr int MaxSessions = 256;
constexpr int MaxStreamWindowPieces = 4096;
constexpr int SaverLookAhead = 16 * 1024 * 1024;

void forgetPayload(lt::add_torrent_params& params) {
    params.have_pieces.clear();
    params.verified_pieces.clear();
    params.unfinished_pieces.clear();
    params.flags &= ~lt::torrent_flags::seed_mode;
}

lt::settings_pack tunedSettings(int connections, int uploadKiB, int downloadKiB, bool dht, bool lsd,
                                bool portMapping) {
    lt::settings_pack settings;
    // Only the categories poll() actually consumes. read_piece and resume-data alerts are
    // "storage"; metadata and torrent updates are "status"; piece_finished is
    // "piece_progress"; peer_blocked is "ip_block". file_progress is not consumed.
    const lt::alert_category_t alerts =
        lt::alert_category::error | lt::alert_category::storage | lt::alert_category::status |
        lt::alert_category::peer | lt::alert_category::piece_progress |
        lt::alert_category::tracker | lt::alert_category::connect | lt::alert_category::ip_block;
    settings.set_int(lt::settings_pack::alert_mask,
                     static_cast<int>(static_cast<std::uint32_t>(alerts)));
    settings.set_int(lt::settings_pack::connections_limit, std::clamp(connections, 20, 1000));
    settings.set_int(lt::settings_pack::upload_rate_limit, std::clamp(uploadKiB, 0, 102400) * 1024);
    settings.set_int(lt::settings_pack::download_rate_limit,
                     std::clamp(downloadKiB, 0, 102400) * 1024);
    settings.set_bool(lt::settings_pack::enable_dht, dht);
    settings.set_bool(lt::settings_pack::enable_lsd, lsd);
    settings.set_bool(lt::settings_pack::enable_upnp, portMapping);
    settings.set_bool(lt::settings_pack::enable_natpmp, portMapping);
    return settings;
}

bool playable(const QString& name) {
    static const QStringList extensions = {
        ".avi",  ".mkv", ".mov", ".mp4", ".m4v",  ".mpeg", ".mpg", ".webm", ".wmv", ".ts",
        ".m2ts", ".mp3", ".m4a", ".aac", ".flac", ".wav",  ".ogg", ".opus", ".wma"};
    return extensions.contains(QFileInfo(name).suffix().prepend('.').toLower());
}

bool isUuid(const QString& id) {
    static const QRegularExpression re(
        "^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$",
        QRegularExpression::CaseInsensitiveOption);
    return re.match(id).hasMatch();
}

bool isLinkOrReparsePoint(const QFileInfo& info);

bool hasOwnershipMarker(const QString& dir, const QString& id) {
    const QString path = QDir(dir).filePath(".bitfly-session");
    const QFileInfo info(path);
    if (!info.isFile() || isLinkOrReparsePoint(info) || info.size() > 64)
        return false;
    QFile marker(path);
    return marker.open(QIODevice::ReadOnly) && QString::fromUtf8(marker.readAll()).trimmed() == id;
}

QString cacheKey(const QString& id, int piece) {
    return id + QLatin1Char(':') + QString::number(piece);
}

QString statusName(lt::torrent_status::state_t state) {
    switch (state) {
    case lt::torrent_status::checking_files:
        return "checking";
    case lt::torrent_status::checking_resume_data:
        return "checking";
    case lt::torrent_status::downloading_metadata:
        return "metadata";
    case lt::torrent_status::downloading:
        return "downloading";
    case lt::torrent_status::finished:
        return "finished";
    case lt::torrent_status::seeding:
        return "seeding";
    default:
        return "paused";
    }
}

qint64 allocatedSize(const QFileInfo& info) {
#ifdef Q_OS_WIN
    DWORD high = 0;
    SetLastError(NO_ERROR);
    const DWORD low =
        GetCompressedFileSizeW(reinterpret_cast<LPCWSTR>(info.absoluteFilePath().utf16()), &high);
    if (low != INVALID_FILE_SIZE || GetLastError() == NO_ERROR)
        return (qint64(high) << 32) | qint64(low);
#endif
    return info.size();
}

bool isLinkOrReparsePoint(const QFileInfo& info) {
#ifdef Q_OS_WIN
    const DWORD attributes =
        GetFileAttributesW(reinterpret_cast<LPCWSTR>(info.absoluteFilePath().utf16()));
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
#else
    return info.isSymLink();
#endif
}

bool retainedMarkerMatches(const QString& dir, const QString& id) {
    const QString path = QDir(dir).filePath(".retained");
    const QFileInfo info(path);
    if (!info.isFile() || isLinkOrReparsePoint(info) || info.size() > 64)
        return false;
    QFile marker(path);
    return marker.open(QIODevice::ReadOnly) && QString::fromUtf8(marker.readAll()).trimmed() == id;
}

bool hasSafeContents(const QString& dir) {
    // Walk one directory at a time so even junctions that Qt treats as ordinary
    // directories are rejected before descending into them.
    QStringList pending{dir};
    int remaining = 100000;
    while (!pending.isEmpty()) {
        QDirIterator entries(pending.takeLast(),
                             QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
        while (entries.hasNext()) {
            const QFileInfo entry(entries.next());
            if (--remaining < 0 || isLinkOrReparsePoint(entry))
                return false;
            if (entry.isDir())
                pending.append(entry.absoluteFilePath());
        }
    }
    return true;
}

// Resolves a user-selected base folder to a canonical app-owned `torrents` folder.
// Rejecting links and reparse points keeps a redirected folder from silently moving
// managed data outside the quota and cleanup boundary.
QString canonicalManagedRoot(const QString& cacheRoot, QString* error) {
    if (cacheRoot.trimmed().isEmpty()) {
        if (error)
            *error = "Choose a download folder.";
        return {};
    }
    const QString rootPath = QDir(cacheRoot).filePath("torrents");
    if (!QDir().mkpath(rootPath)) {
        if (error)
            *error = "BitFly could not create the download folder.";
        return {};
    }
    const QFileInfo rootInfo(rootPath);
    const QString canonicalRoot = rootInfo.canonicalFilePath();
    const QString absoluteRoot = QDir::cleanPath(rootInfo.absoluteFilePath());
    const bool pathChanged = QString::compare(absoluteRoot, QDir::cleanPath(canonicalRoot),
#ifdef Q_OS_WIN
                                              Qt::CaseInsensitive
#else
                                              Qt::CaseSensitive
#endif
                                              ) != 0;
    if (isLinkOrReparsePoint(rootInfo) || canonicalRoot.isEmpty() || pathChanged) {
        if (error)
            *error = "The download folder is unavailable or is a symbolic link.";
        return {};
    }
    return canonicalRoot;
}

bool nestedManagedRoots(QString first, QString second) {
    first = QDir::cleanPath(first);
    second = QDir::cleanPath(second);
#ifdef Q_OS_WIN
    first = first.toCaseFolded();
    second = second.toCaseFolded();
#endif
    return first != second && (first.startsWith(second + '/') || second.startsWith(first + '/'));
}
} // namespace

struct TorrentEngine::Torrent {
    QString id, dir, input, name, error;
    // The magnet link handed to the UI is stable once metadata is known. Caching
    // it keeps publish() from rebuilding a multi-kilobyte string on every tick.
    QString magnet;
    lt::torrent_handle handle;
    QVariantList files;
    StreamFile stream;
    qint64 fileOffset = 0, totalSize = 0;
    int pieceSize = 0, pieceCount = 0;
    StreamWindow window;
    int payloadRate = 0;
    qint64 demandLength = 0;
    int selected = -1, requestedFile = -1;
    QSet<int> playableFiles;
    bool needsSelection = false, prioritiesPending = false;
    int applyingFile = -1;
    bool storageSaver = false;
    int storageRollovers = 0;
    QSet<int> issuedPieces;

    QString dataPath() const {
        return QDir(dir).filePath(storageSaver ? VolatileDirectory : "data");
    }

    std::vector<lt::download_priority_t> priorities(int index) const {
        std::vector<lt::download_priority_t> result(size_t(files.size()), lt::dont_download);
        if (index >= 0 && index < files.size())
            result[size_t(index)] = lt::default_priority;
        return result;
    }

    void applyPriorities() {
        // File priorities take a round trip to the disk thread. Serialize rapid
        // switches and keep payload requests blocked until the latest one wins.
        if (prioritiesPending)
            return;
        prioritiesPending = true;
        applyingFile = selected;
        handle.set_flags(lt::torrent_flags::upload_mode);
        // In saver mode only explicit piece deadlines may request payload.
        handle.prioritize_files(priorities(storageSaver ? -1 : applyingFile));
    }
    qint64 lastDemandMs = -1, metadataStartedMs = -1, lastWindowOffset = 0;
    bool metadataChecked = false, userPaused = false, streamReadyEmitted = false;
    bool reusedRetained = false;
    bool addPending = true, deleteDataOnRemove = false, awaitingFileDeletion = false;
    QList<int> readWanted;
    QSet<int> readPending, unavailable, bootstrapPieces, backgroundDeadlines;
};

TorrentEngine::TorrentEngine(QString cacheRoot, QObject* parent) : QObject(parent) {
    QString rootError;
    m_root = canonicalManagedRoot(cacheRoot, &rootError);
    if (m_root.isEmpty()) {
        QTimer::singleShot(0, this, [this, rootError] { emit error(rootError); });
        return;
    }
    lt::session_params parameters(tunedSettings(m_connectionsLimit, m_uploadLimitKiB,
                                                m_downloadLimitKiB, m_dhtEnabled, m_lsdEnabled,
                                                m_portMappingEnabled));
    parameters.disk_io_constructor = makeStreamingDisk;
    m_session = std::make_unique<lt::session>(std::move(parameters));
    m_uptime.start();
    m_lastDiskScan.invalidate();
    // libtorrent notifies on the transition from an empty alert queue. Only wake
    // the Qt worker here, since the callback can run on a libtorrent thread.
    m_session->set_alert_notify(
        [this] { QMetaObject::invokeMethod(this, &TorrentEngine::poll, Qt::QueuedConnection); });
    // Drain alerts that arrived before callback installation and keep a slow fallback.
    QTimer::singleShot(0, this, &TorrentEngine::poll);
    m_pollTimer.setInterval(1000);
    connect(&m_pollTimer, &QTimer::timeout, this, &TorrentEngine::poll);
    m_publishTimer.setInterval(500);
    connect(&m_publishTimer, &QTimer::timeout, this, &TorrentEngine::publish);
    connect(&m_shutdownTimer, &QTimer::timeout, this, &TorrentEngine::finishStop);
    m_pollTimer.start();
    m_publishTimer.start();
}

TorrentEngine::~TorrentEngine() {
    if (m_session)
        m_session->abort();
    qDeleteAll(m_torrents);
    qDeleteAll(m_removing);
}

QString TorrentEngine::torrentDir(const QString& id) const {
    return QDir(m_root).filePath(id);
}

QStringList TorrentEngine::managedRoots() const {
    QStringList roots;
    if (!m_root.isEmpty())
        roots.append(m_root);
    for (const QString& extra : m_extraRoots)
        if (!extra.isEmpty() && !roots.contains(extra))
            roots.append(extra);
    return roots;
}

QString TorrentEngine::managedRootFor(const QString& dir) const {
    const QFileInfo info(dir);
    if (!info.isDir() || isLinkOrReparsePoint(info))
        return {};
    const QString canonical = info.canonicalFilePath();
    if (canonical.isEmpty())
        return {};
    for (const QString& root : managedRoots()) {
        const QFileInfo rootInfo(root);
        if (!rootInfo.isDir() || isLinkOrReparsePoint(rootInfo) ||
            !sameManagedPath(root, rootInfo.canonicalFilePath()))
            continue;
        const QString canonicalRoot = rootInfo.canonicalFilePath();
#ifdef Q_OS_WIN
        const bool matches =
            QString::compare(QDir::cleanPath(QFileInfo(canonical).absolutePath()),
                             QDir::cleanPath(canonicalRoot), Qt::CaseInsensitive) == 0;
#else
        const bool matches =
            QDir::cleanPath(QFileInfo(canonical).absolutePath()) == QDir::cleanPath(canonicalRoot);
#endif
        if (matches)
            return canonicalRoot;
    }
    return {};
}

qint64 TorrentEngine::managedFreeBytes() const {
    qint64 free = std::numeric_limits<qint64>::max();
    bool found = false;
    QSet<QString> activeRoots{m_root};
    for (const auto* t : m_torrents)
        activeRoots.insert(managedRootFor(t->dir));
    // Retained files on an old drive count toward the quota, but cannot consume
    // free space reserved for a new download on another drive.
    for (const QString& root : activeRoots) {
        if (root.isEmpty())
            continue;
        QStorageInfo storage(root);
        storage.refresh();
        if (!storage.isValid() || !storage.isReady())
            continue;
        found = true;
        free = std::min(free, storage.bytesAvailable());
    }
    if (!found) {
        QStorageInfo storage(m_root);
        storage.refresh();
        return storage.isValid() ? storage.bytesAvailable() : 0;
    }
    return std::max<qint64>(0, free);
}

void TorrentEngine::add(QString input) {
    if (m_stopping || !m_session)
        return;
    if (m_root.isEmpty()) {
        emit error("The managed torrent cache directory is unavailable.");
        return;
    }
    if (m_torrents.size() >= MaxSessions) {
        emit error("The maximum number of active torrent sessions has been reached.");
        return;
    }
    input = input.trimmed();
    if (input.isEmpty() || input.size() > 16384) {
        emit error("Input must be a magnet link or a local .torrent file.");
        return;
    }
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    addTorrent(id, input);
}

void TorrentEngine::reopen(QString sessionId, QString input, QString originalPath) {
    input = input.trimmed();
    if (m_stopping || !m_session || !isUuid(sessionId) || input.isEmpty() || input.size() > 16384) {
        emit error("This library entry cannot be reopened right now.");
        return;
    }
    if (m_torrents.contains(sessionId)) {
        emit error("This torrent is already active.");
        return;
    }
    if (m_removing.contains(sessionId)) {
        emit error("This torrent is still being removed. Try Stream again after cleanup finishes.");
        return;
    }
    if (m_torrents.size() >= MaxSessions) {
        emit error("The maximum number of active torrent sessions has been reached.");
        return;
    }
    QString retainedDir;
    for (const QString& root : managedRoots()) {
        const QString candidate = QDir(root).filePath(sessionId);
        const QFileInfo info(candidate);
        if (info.isDir() && !isLinkOrReparsePoint(info) && info.fileName() == sessionId &&
            retainedMarkerMatches(candidate, sessionId) && !managedRootFor(candidate).isEmpty()) {
            retainedDir = candidate;
            break;
        }
    }
    addTorrent(sessionId, input, !retainedDir.isEmpty(), retainedDir, true, originalPath);
}

void TorrentEngine::addTorrent(const QString& id, const QString& input, bool restoring,
                               const QString& existingDir, bool notifyAdded,
                               const QString& originalPath) {
    if (!isUuid(id) || input.isEmpty() || m_torrents.contains(id) ||
        m_torrents.size() >= MaxSessions)
        return;
    lt::add_torrent_params params;
    const QString dir = existingDir.isEmpty() ? torrentDir(id) : QDir::cleanPath(existingDir);
    const bool retained = !existingDir.isEmpty() && retainedMarkerMatches(dir, id);
    if (!existingDir.isEmpty() &&
        (managedRootFor(dir).isEmpty() || (!retained && !hasOwnershipMarker(dir, id)))) {
        emit error("The retained torrent folder is no longer safe to reopen.");
        return;
    }
    if (restoring && !retained && !hasOwnershipMarker(dir, id))
        return;

    // Parse new inputs before claiming a storage ID. A failed reopen must leave it reusable.
    const bool magnetInput = input.startsWith("magnet:", Qt::CaseInsensitive);
    params.storage_mode = lt::storage_mode_sparse;
    if (!restoring && magnetInput) {
        lt::error_code ec;
        lt::parse_magnet_uri(input.toStdString(), params, ec);
        if (ec) {
            emit error(QString::fromStdString(ec.message()));
            return;
        }
        // Private swarms can lack metadata exchange. After a cache purge, reuse
        // the original file only for the saved torrent. Keep the magnet's
        // tracker list even if someone has replaced the file on disk.
        if (!originalPath.isEmpty() && QDir::isAbsolutePath(originalPath)) {
            QFile file(originalPath);
            const QFileInfo info(file);
            if (info.isFile() && !isLinkOrReparsePoint(info) && info.size() > 0 &&
                info.size() <= MaxTorrentBytes && file.open(QIODevice::ReadOnly)) {
                const auto bytes = file.read(MaxTorrentBytes + 1);
                if (bytes.size() == info.size()) {
                    try {
                        auto local = lt::load_torrent_buffer({bytes.constData(), bytes.size()});
                        if (local.info_hashes == params.info_hashes) {
                            params.ti = std::move(local.ti);
                            params.merkle_trees = std::move(local.merkle_trees);
                            params.merkle_tree_mask = std::move(local.merkle_tree_mask);
                        }
                    } catch (const lt::system_error&) {
                        // A moved or malformed original still has a saved magnet.
                    }
                }
            }
        }
    } else if (!restoring) {
        const QFileInfo info(input);
        if (!info.isFile() || info.size() <= 0 || info.size() > MaxTorrentBytes) {
            emit error("Torrent file must be between 1 byte and 32 MiB.");
            return;
        }
        try {
            params = lt::load_torrent_file(info.absoluteFilePath().toStdString());
        } catch (const lt::system_error& e) {
            emit error(QString::fromStdString(e.what()));
            return;
        }
    }

    if (!restoring && !retained && QFileInfo::exists(dir)) {
        emit error("Generated torrent storage ID already exists; refusing to reuse it.");
        return;
    }
    if (!retained && !QDir().mkpath(dir)) {
        emit error("Could not create managed torrent storage.");
        return;
    }
    if (!restoring && !retained)
        writeAtomic(QDir(dir).filePath(".bitfly-session"), id.toUtf8());
    if (!hasOwnershipMarker(dir, id) && !retainedMarkerMatches(dir, id)) {
        emit error("Could not mark managed torrent storage as app-owned.");
        return;
    }
    // A session keeps the storage backend it was created with. In particular
    // switching this preference must never convert or purge retained payloads.
    const QString volatileDir = QDir(dir).filePath(VolatileDirectory);
    const bool storageSaver = restoring ? QFileInfo(volatileDir).isDir() : m_storageSaver;
    const QString dataDir = storageSaver ? volatileDir : QDir(dir).filePath("data");
    QDir().mkpath(dataDir);
    const QString canonicalRoot = managedRootFor(dir);
    const QString canonicalData = QFileInfo(dataDir).canonicalFilePath();
    const QString relativeData = QDir(canonicalRoot).relativeFilePath(canonicalData);
    if (isLinkOrReparsePoint(QFileInfo(dir)) || isLinkOrReparsePoint(QFileInfo(dataDir)) ||
        canonicalData.isEmpty() || QDir::isAbsolutePath(relativeData) || relativeData == ".." ||
        relativeData.startsWith("../") || relativeData.startsWith("..\\")) {
        emit error("The managed torrent storage path is unsafe.");
        return;
    }
    params.save_path = QDir::toNativeSeparators(dataDir).toStdString();
    bool hadResume = false;
    if (magnetInput && !restoring) {
        writeAtomic(QDir(dir).filePath(".magnet"), input.toUtf8());
    } else if (restoring) {
        bool resumeLoaded = false;
        QFile resume(QDir(dir).filePath(".fastresume"));
        if (resume.size() > 0 && resume.size() <= MaxTorrentBytes &&
            resume.open(QIODevice::ReadOnly)) {
            const QByteArray bytes = resume.read(MaxTorrentBytes + 1);
            if (bytes.size() <= MaxTorrentBytes) {
                lt::error_code ec;
                auto restored = lt::read_resume_data({bytes.constData(), bytes.size()}, ec);
                // BitFly never remaps payload files. A saved mapping may point outside
                // the managed session, including during libtorrent's delete_files.
                if (!ec && restored.renamed_files.empty()) {
                    params = std::move(restored);
                    params.save_path = QDir::toNativeSeparators(dataDir).toStdString();
                    resumeLoaded = true;
                    hadResume = true;
                } else if (!ec) {
                    emit diagnostic("Restore: refusing remapped torrent paths.");
                } else {
                    emit diagnostic(QStringLiteral("Restore: resume rejected: %1")
                                        .arg(QString::fromStdString(ec.message())));
                }
            }
        }
        if (!resumeLoaded) {
            emit diagnostic(QStringLiteral("Restore: resume data unavailable, falling back to "
                                           "stored torrent metadata."));
            const QString torrentFile = QDir(dir).filePath(".torrent");
            QFile file(torrentFile);
            if (file.open(QIODevice::ReadOnly) && file.size() > 0 &&
                file.size() <= MaxTorrentBytes) {
                try {
                    params = lt::load_torrent_file(torrentFile.toStdString());
                } catch (const lt::system_error&) {
                    return;
                }
            } else {
                QFile magnetFile(QDir(dir).filePath(".magnet"));
                QString magnet;
                if (magnetFile.open(QIODevice::ReadOnly) && magnetFile.size() > 0 &&
                    magnetFile.size() <= 16384)
                    magnet = QString::fromUtf8(magnetFile.readAll()).trimmed();
                else if (input.startsWith("magnet:", Qt::CaseInsensitive))
                    magnet = input;
                if (!magnet.startsWith("magnet:", Qt::CaseInsensitive))
                    return;
                lt::error_code ec;
                lt::parse_magnet_uri(magnet.toStdString(), params, ec);
                if (ec)
                    return;
            }
            params.save_path = QDir::toNativeSeparators(dataDir).toStdString();
        }
    } else {
        QFile source(input);
        if (source.open(QIODevice::ReadOnly))
            writeAtomic(QDir(dir).filePath(".torrent"), source.read(MaxTorrentBytes + 1));
    }

    const bool resumeWasPaused =
        restoring && hadResume && static_cast<bool>(params.flags & lt::torrent_flags::paused);
    // A saved BitFly choice has exactly one wanted file. Priorities from
    // magnet parameters or a blanket default are not a user selection.
    int savedFile = -1;
    if (hadResume) {
        for (int i = 0; i < int(params.file_priorities.size()); ++i) {
            if (params.file_priorities[size_t(i)] == lt::dont_download)
                continue;
            if (savedFile >= 0) {
                savedFile = -1;
                break;
            }
            savedFile = i;
        }
    }
    params.file_priorities.clear();
    params.piece_priorities.clear();
    if (storageSaver)
        forgetPayload(params);
    params.flags &= ~lt::torrent_flags::auto_managed;
    params.flags |= lt::torrent_flags::duplicate_is_error | lt::torrent_flags::upload_mode;
    if (!params.ti) {
        // Fetch metadata without requesting pieces, even before the Qt worker
        // receives metadata_received_alert. Keep metadata peers eligible.
        params.flags &= ~lt::torrent_flags::default_dont_download;
        if (!resumeWasPaused || notifyAdded)
            params.flags &= ~lt::torrent_flags::paused;
    } else {
        params.flags |= lt::torrent_flags::default_dont_download | lt::torrent_flags::paused;
    }
    auto* t = new Torrent;
    t->id = id;
    t->storageSaver = storageSaver;
    t->dir = dir;
    t->input = input;
    t->reusedRetained = retained;
    t->userPaused = resumeWasPaused && !notifyAdded;
    t->requestedFile = savedFile;
    params.userdata = t;
    m_torrents.insert(id, t);
    updateSaverConnections();
    m_session->async_add_torrent(std::move(params));
    if (!restoring || notifyAdded)
        emit sessionAdded(id, input);
    publish();
}

void TorrentEngine::restore() {
    if (!m_session)
        return;
    for (const QString& root : managedRoots()) {
        if (!QFileInfo(root).isDir())
            continue;
        QDirIterator it(root, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::NoIteratorFlags);
        while (it.hasNext()) {
            const QString path = it.next();
            const QFileInfo info(path);
            const QString id = info.fileName();
            if (isLinkOrReparsePoint(info) || !isUuid(id) || m_torrents.contains(id) ||
                QFileInfo(QDir(path).filePath(".retained")).exists() ||
                !hasOwnershipMarker(path, id))
                continue;
            addTorrent(id, "restore", true, path);
        }
    }
}

bool TorrentEngine::validateMetadata(Torrent& t) {
    if (t.metadataChecked)
        return true;
    const auto ti = t.handle.torrent_file();
    if (!ti)
        return false;
    const auto& files = ti->files();
    QSet<QString> foldedPaths;
    if (files.num_files() <= 0 || files.num_files() > MaxTorrentFiles || ti->num_pieces() <= 0 ||
        ti->num_pieces() > MaxTorrentPieces || ti->piece_length() <= 0 ||
        ti->piece_length() > MaxPieceBytes) {
        t.error = "Torrent metadata exceeds supported file, piece, or memory limits.";
        t.handle.pause();
        m_session->remove_torrent(t.handle);
        emit error(t.error);
        return false;
    }
    for (auto i : files.file_range()) {
        const QString path = QString::fromStdString(files.file_path(i));
        QString folded = path;
        folded.replace('\\', '/');
        folded = folded.toCaseFolded();
        // Hybrid torrents can repeat a virtual .pad/<length> name between files.
        if (!isSafeTorrentPath(path) || !files.symlink(i).empty() ||
            (!files.pad_file_at(i) && foldedPaths.contains(folded))) {
            t.error = "Torrent contains an unsafe path or symbolic link.";
            t.handle.pause();
            m_session->remove_torrent(t.handle);
            emit error(t.error);
            return false;
        }
        if (!files.pad_file_at(i))
            foldedPaths.insert(folded);
    }
    t.name = QString::fromStdString(ti->name());
    t.totalSize = ti->total_size();
    t.pieceSize = ti->piece_length();
    t.pieceCount = ti->num_pieces();
    // File metadata and episode order are immutable for the lifetime of a torrent.
    for (auto i : files.file_range()) {
        const QString name = QString::fromStdString(files.file_path(i));
        const bool media = !files.pad_file_at(i) && files.file_size(i) > 0 && playable(name);
        if (media)
            t.playableFiles.insert(int(i));
        t.files.append(QVariantMap{{"index", int(i)},
                                   {"name", name},
                                   {"size", qint64(files.file_size(i))},
                                   {"playable", media}});
    }
    QCollator episodeOrder;
    episodeOrder.setNumericMode(true);
    std::stable_sort(t.files.begin(), t.files.end(),
                     [&episodeOrder](const QVariant& left, const QVariant& right) {
                         return episodeOrder.compare(left.toMap().value("name").toString(),
                                                     right.toMap().value("name").toString()) < 0;
                     });
    if (t.input.startsWith("magnet:", Qt::CaseInsensitive)) {
        t.magnet = t.input;
    } else {
        try {
            t.magnet = QString::fromStdString(lt::make_magnet_uri(t.handle));
        } catch (const std::exception&) {
            t.magnet.clear();
        }
    }
    if (!t.magnet.isEmpty())
        writeAtomic(QDir(t.dir).filePath(".magnet"), t.magnet.toUtf8());
    if (t.reusedRetained && writeAtomic(QDir(t.dir).filePath(".bitfly-session"), t.id.toUtf8())) {
        if (QFile::remove(QDir(t.dir).filePath(".retained")))
            t.reusedRetained = false;
        else
            QFile::remove(QDir(t.dir).filePath(".bitfly-session"));
    }
    t.metadataChecked = true;
    if (t.playableFiles.contains(t.requestedFile))
        t.selected = t.requestedFile;
    else if (t.requestedFile >= 0) {
        emit selectionRejected(t.id, t.requestedFile);
        emit error("The requested file is not a playable file in this torrent.");
    } else if (t.playableFiles.size() == 1)
        t.selected = *t.playableFiles.cbegin();
    configureFiles(t);
    try {
        t.handle.save_resume_data(lt::torrent_handle::save_info_dict);
        ++m_resumePending;
    } catch (const lt::system_error&) {
    }
    return true;
}

void TorrentEngine::configureFiles(Torrent& t) {
    if (!t.metadataChecked)
        return;
    const auto ti = t.handle.torrent_file();
    if (!ti)
        return;
    t.needsSelection = t.selected < 0 && !t.playableFiles.isEmpty();
    if (t.selected < 0) {
        t.handle.pause();
        t.applyPriorities();
        if (!t.needsSelection) {
            t.error = "This torrent has no playable media.";
            emit error(t.error);
        }
        return;
    }
    if (!t.storageSaver && ti->files().file_size(lt::file_index_t(t.selected)) > m_diskQuotaLimit) {
        t.error = "Selected media is larger than the configured cache quota.";
        t.handle.pause();
        emit selectionRejected(t.id, t.selected);
        return;
    }
    if (!selectedFilesFit(t, t.selected)) {
        t.error = "Selected media does not fit within the remaining cache quota or disk space.";
        t.handle.pause();
        emit selectionRejected(t.id, t.selected);
        return;
    }
    t.error.clear();
    t.bootstrapPieces.clear();
    const auto selected = lt::file_index_t(t.selected);
    const auto name = QString::fromStdString(ti->files().file_path(selected));
    t.stream = {t.id + "/" + QString::number(t.selected), name, ti->files().file_size(selected),
                QMimeDatabase().mimeTypeForFile(name, QMimeDatabase::MatchExtension).name()};
    t.fileOffset = ti->files().file_offset(selected);
    const auto suffix = QFileInfo(name).suffix().toLower();
    if (suffix == "mp4" || suffix == "m4v" || suffix == "mov") {
        const auto size = ti->files().file_size(selected);
        const auto footer = scheduledPieces(
            ti->files().file_offset(selected), size, std::max<qint64>(0, size - 1024 * 1024),
            1024 * 1024, ti->piece_length(), ti->num_pieces(), MaxStreamWindowPieces);
        t.bootstrapPieces = QSet<int>(footer.begin(), footer.end());
    }
    t.applyPriorities();
}

bool TorrentEngine::selectedFilesFit(const Torrent& changed, int changedIndex) const {
    if (changed.storageSaver)
        return true;
    qint64 remaining = 0;
    for (const auto* t : m_torrents) {
        // A rejected selection keeps its index for retries but reserves no future bytes.
        // Always check the candidate itself, even when retrying a previous failure.
        if (t->storageSaver || (t != &changed && !t->error.isEmpty()))
            continue;
        const auto ti = t->handle.is_valid() ? t->handle.torrent_file() : nullptr;
        if (!ti)
            continue;
        const int index = t == &changed ? changedIndex : t->selected;
        if (index < 0 || index >= ti->files().num_files())
            continue;
        const qint64 size = ti->files().file_size(lt::file_index_t(index));
        if (size > m_diskQuotaLimit)
            return false;
        // Bytes from a previously streamed episode cannot satisfy this file.
        // Only query verified per-file progress during storage admission.
        const auto progress = t->handle.file_progress(lt::torrent_handle::piece_granularity);
        const qint64 done =
            index < int(progress.size()) ? std::clamp<qint64>(progress[size_t(index)], 0, size) : 0;
        if (remaining > m_diskQuotaLimit - (size - done))
            return false;
        remaining += size - done;
    }
    const qint64 quotaFree = std::max<qint64>(0, m_diskQuotaLimit - m_diskUsage);
    const qint64 diskFree = std::max<qint64>(0, managedFreeBytes() - LowDiskFreeBytes);
    return remaining <= std::min(quotaFree, diskFree);
}

void TorrentEngine::select(QString sessionId, int fileIndex) {
    auto* t = m_torrents.value(sessionId, nullptr);
    if (!t || fileIndex < 0) {
        emit selectionRejected(sessionId, fileIndex);
        return;
    }
    if (!t->metadataChecked) {
        t->requestedFile = fileIndex;
        t->userPaused = false;
        updateSaverConnections();
        if (t->handle.is_valid() && !t->handle.torrent_file() &&
            (t->storageSaver || !m_storagePressure))
            t->handle.resume();
        return;
    }
    const auto ti = t->handle.torrent_file();
    if (!ti || !t->playableFiles.contains(fileIndex)) {
        emit selectionRejected(sessionId, fileIndex);
        return;
    }
    if (!t->storageSaver && ti->files().file_size(lt::file_index_t(fileIndex)) > m_diskQuotaLimit) {
        emit selectionRejected(sessionId, fileIndex);
        emit error("Selected media is larger than the configured cache quota.");
        return;
    }
    if (!selectedFilesFit(*t, fileIndex)) {
        emit selectionRejected(sessionId, fileIndex);
        emit error("Selected media does not fit within the remaining cache quota or disk space.");
        return;
    }
    resetStreamWindow(*t);
    t->streamReadyEmitted = false;
    t->userPaused = false;
    updateSaverConnections();
    if (t->selected == fileIndex && !t->stream.id.isEmpty() && t->error.isEmpty()) {
        // Play can arrive while the automatic selection is already buffering.
        // Keep its peers and pending reads instead of interrupting the transfer.
        if (!t->prioritiesPending && (t->storageSaver || !m_storagePressure)) {
            t->handle.resume();
            maybeStreamReady(*t);
        }
    } else {
        t->selected = fileIndex;
        configureFiles(*t);
    }
    try {
        t->handle.save_resume_data(lt::torrent_handle::save_info_dict);
        ++m_resumePending;
    } catch (const lt::system_error&) {
    }
    publish();
}

void TorrentEngine::pause(QString sessionId, bool paused) {
    if (auto* t = m_torrents.value(sessionId, nullptr)) {
        t->userPaused = paused;
        updateSaverConnections();
        if (!t->handle.is_valid())
            return;
        if (paused) {
            resetStreamWindow(*t);
            t->handle.pause();
        } else if ((m_storagePressure && !t->storageSaver) || !t->error.isEmpty() ||
                   t->needsSelection || t->prioritiesPending)
            t->handle.pause();
        else {
            if (!t->metadataChecked)
                t->metadataStartedMs = m_uptime.elapsed();
            t->handle.resume();
            maybeStreamReady(*t);
        }
    }
}

bool TorrentEngine::ownsDirectory(const QString& dir, const QString& id) const {
    return isUuid(id) && QFileInfo(dir).fileName() == id && !managedRootFor(dir).isEmpty() &&
           (hasOwnershipMarker(dir, id) || retainedMarkerMatches(dir, id));
}

bool TorrentEngine::removeOwnedDirectory(const QString& dir, const QString& id) const {
    if (!ownsDirectory(dir, id) || !hasSafeContents(dir))
        return false;
    // Delete the payload first. If a player still holds a file open, retain
    // the ownership marker so a later purge can safely retry.
    const QString data = QDir(dir).filePath("data");
    if (QFileInfo::exists(data) && !QDir(data).removeRecursively())
        return false;
    return QDir(dir).removeRecursively();
}

void TorrentEngine::detachTorrent(Torrent& t) {
    // A magnet without metadata has no storage yet. It only needs the removed
    // alert. Recheck ownership here because async_add may have been in flight.
    t.awaitingFileDeletion = t.deleteDataOnRemove && t.metadataChecked &&
                             ownsDirectory(t.dir, t.id) && hasSafeContents(t.dir);
    m_session->remove_torrent(t.handle, t.awaitingFileDeletion ? lt::session::delete_files
                                                               : lt::remove_flags_t{});
}

void TorrentEngine::remove(QString sessionId, bool deleteData) {
    auto* t = m_torrents.value(sessionId);
    if (!t || !ownsDirectory(t->dir, sessionId) || !hasSafeContents(t->dir)) {
        emit error("Cannot safely remove this torrent. Check its download folder.");
        emit removalFinished(sessionId, deleteData, false);
        return;
    }
    if (!writeAtomic(QDir(t->dir).filePath(".retained"), sessionId.toUtf8())) {
        emit removalFinished(sessionId, deleteData, false);
        return;
    }
    QFile::remove(QDir(t->dir).filePath(".bitfly-session"));
    m_torrents.remove(sessionId);
    updateSaverConnections();
    resetStreamWindow(*t);
    const bool hasHandle = m_session && t->handle.is_valid();
    t->deleteDataOnRemove = deleteData;
    m_removing.insert(sessionId, t);
    for (auto it = m_cache.begin(); it != m_cache.end();) {
        if (it.key().startsWith(sessionId + ':')) {
            m_cacheBytes -= it->bytes.size();
            m_lru.erase(it->lru);
            it = m_cache.erase(it);
        } else
            ++it;
    }
    if (hasHandle)
        detachTorrent(*t);
    else if (!t->addPending || !m_session)
        finishRemoval(t, true);
    m_lastDiskScan.invalidate();
    scanManagedStorage();
    publish();
}

void TorrentEngine::finishRemoval(Torrent* t, bool success) {
    if (!t || m_removing.value(t->id) != t)
        return;
    if (success && t->deleteDataOnRemove && QFileInfo::exists(t->dir))
        success = removeOwnedDirectory(t->dir, t->id);
    const QString id = t->id;
    const bool deletedData = t->deleteDataOnRemove;
    m_removing.remove(id);
    delete t;
    if (!success)
        emit error(
            "Could not remove all torrent data. Close apps using those files and retry cleanup.");
    m_lastDiskScan.invalidate();
    scanManagedStorage();
    emit removalFinished(id, deletedData, success);
}

TorrentEngine::Torrent* TorrentEngine::streamTorrent(const QString& id) const {
    const int slash = id.lastIndexOf('/');
    if (slash <= 0)
        return nullptr;
    auto* t = m_torrents.value(id.left(slash), nullptr);
    return t && t->stream.id == id && t->handle.is_valid() ? t : nullptr;
}

std::optional<StreamFile> TorrentEngine::describe(const QString& id) const {
    if (const auto* t = streamTorrent(id))
        return t->stream;
    return std::nullopt;
}

void TorrentEngine::demand(const QString& id, qint64 offset, qint64 length) {
    if (auto* t = streamTorrent(id))
        schedule(*t, offset, length);
}

void TorrentEngine::demandBackground(const QString& id, qint64 offset, qint64 length) {
    if (auto* t = streamTorrent(id))
        schedule(*t, offset, std::min<qint64>(length, 64 * 1024), true);
}

void TorrentEngine::schedule(Torrent& t, qint64 offset, qint64 length, bool background) {
    if (m_stopping || (m_storagePressure && !t.storageSaver) || t.userPaused ||
        t.prioritiesPending || !t.error.isEmpty())
        return;
    auto reads =
        scheduledPieces(t.fileOffset, t.stream.size, offset, std::min(length, StartupBytes),
                        t.pieceSize, t.pieceCount, CachePieceLookAhead);
    if (reads.isEmpty())
        return;
    t.lastDemandMs = m_uptime.elapsed();
    if (!background) {
        t.lastWindowOffset = offset;
        t.demandLength = std::min(length, StartupBytes);
        applyStreamWindow(t, offset);
        if (t.storageSaver && t.streamReadyEmitted && length > 64 * 1024) {
            // Keep verified look-ahead in the shared LRU. These copies stay
            // readable when libtorrent releases its backing blocks.
            for (int piece = t.window.first;
                 piece >= 0 && piece <= t.window.last() && reads.size() < CachePieceLookAhead;
                 ++piece)
                reads.append(piece);
        }
    }
    reads.removeIf([&](int piece) { return m_cache.contains(cacheKey(t.id, piece)); });
    if (reads.isEmpty())
        return;
    const int head = reads.first();
    // Let an older connection or a container probe advance one piece at a
    // time without pulling the playback window back to its own position.
    if (background && t.backgroundDeadlines.size() < 2 && !t.window.contains(head) &&
        !t.backgroundDeadlines.contains(head) && !t.readPending.contains(head) &&
        (!t.storageSaver ||
         !needsStorageReset(t.issuedPieces, {head}, StreamStorageBytes / t.pieceSize))) {
        if (t.storageSaver)
            t.issuedPieces.insert(head);
        t.backgroundDeadlines.insert(head);
        t.handle.set_piece_deadline(lt::piece_index_t(head), 1000, {});
    }
    t.readWanted = prioritizeReads(t.readWanted, reads, background);
    // Rapid scrubbing across large pieces must not queue more disk data
    // than can fit in the verified cache.
    const qsizetype capacity = m_ramCacheLimit / t.pieceSize;
    if (t.readWanted.size() > capacity)
        t.readWanted.resize(capacity);
    t.unavailable.intersect(QSet<int>(t.readWanted.begin(), t.readWanted.end()));
    // Always probe a fresh demand's head, including a re-read after eviction.
    t.unavailable.remove(head);
    requestPieceReads(t);
}

void TorrentEngine::applyStreamWindow(Torrent& t, qint64 offset) {
    if (!t.handle.is_valid() || t.prioritiesPending || !t.error.isEmpty() || t.demandLength <= 0)
        return;
    const qint64 end = (t.streamReadyEmitted || offset >= StartupBytes)
                           ? t.stream.size
                           : std::min(StartupBytes, t.stream.size);
    const qint64 now = m_uptime.elapsed();
    const auto& old = t.window;
    const auto ahead =
        t.storageSaver ? std::min<qint64>(SaverLookAhead, m_streamAheadBytes) : m_streamAheadBytes;
    if (t.storageSaver && t.streamReadyEmitted) {
        // Skip the verified prefix after a reset, so peers can download beyond
        // it while the player is still consuming the prefetched bytes.
        const auto buffered = cachedBytes(t, offset, ahead, nullptr);
        if (buffered >= t.demandLength && t.demandLength <= 64 * 1024)
            return;
        offset += buffered;
    }
    auto next = planStreamWindow(old, now, t.fileOffset, end, offset, t.demandLength, t.pieceSize,
                                 t.pieceCount, ahead, t.payloadRate);
    if (next.first < 0 || (next.first == old.first && next.requestedLast == old.requestedLast &&
                           next.last() == old.last()))
        return;
    bool seek = next.seeksFrom(old);
    if (t.storageSaver) {
        QSet<int> requested;
        for (int piece = next.first; piece <= next.last(); ++piece)
            requested.insert(piece);
        if (!t.streamReadyEmitted)
            requested.unite(t.bootstrapPieces);
        if (needsStorageReset(t.issuedPieces, requested, StreamStorageBytes / t.pieceSize)) {
            // libtorrent 2.0 cannot retract a single HAVE. Reset the picker
            // before the disk backend releases any blocks. The separate
            // verified LRU still serves recent player reads across this reset.
            t.handle.clear_piece_deadlines();
            std::vector<std::pair<lt::piece_index_t, lt::download_priority_t>> unwanted;
            for (int piece : std::as_const(t.issuedPieces))
                unwanted.emplace_back(lt::piece_index_t(piece), lt::dont_download);
            t.handle.prioritize_pieces(unwanted);
            t.handle.force_recheck();
            t.issuedPieces.clear();
            t.unavailable.clear();
            ++t.storageRollovers;
            seek = true;
        }
        t.issuedPieces.unite(requested);
    }
    if (seek) {
        // Empty the time-critical queue before posting the new head. This
        // also lets libtorrent cancel outstanding non-critical requests.
        t.handle.clear_piece_deadlines();
        t.backgroundDeadlines.clear();
    } else {
        for (int piece = old.first; piece >= 0 && piece <= old.last(); ++piece)
            if (!next.contains(piece) &&
                (t.streamReadyEmitted || !t.bootstrapPieces.contains(piece)))
                t.handle.reset_piece_deadline(lt::piece_index_t(piece));
    }
    for (int piece = next.first; piece <= next.last(); ++piece) {
        const qint64 due = next.due.at(piece - next.first);
        if (!seek && old.contains(piece) && old.due.at(piece - old.first) == due)
            continue;
        t.backgroundDeadlines.remove(piece);
        t.handle.set_piece_deadline(lt::piece_index_t(piece), int(std::max<qint64>(0, due - now)),
                                    {});
    }
    if (!t.streamReadyEmitted && (old.first < 0 || seek))
        for (int piece : std::as_const(t.bootstrapPieces))
            if (!next.contains(piece))
                t.handle.set_piece_deadline(lt::piece_index_t(piece), 100, {});
    t.window = std::move(next);
}

void TorrentEngine::resetStreamWindow(Torrent& t) {
    if (t.handle.is_valid() && (t.window.first >= 0 || !t.backgroundDeadlines.isEmpty()))
        t.handle.clear_piece_deadlines();
    t.window = {};
    t.demandLength = 0;
    t.backgroundDeadlines.clear();
    t.unavailable.clear();
    t.readWanted.clear();
}

void TorrentEngine::requestPieceReads(Torrent& t) {
    if (!t.handle.is_valid() || t.prioritiesPending || t.userPaused || m_stopping ||
        (m_storagePressure && !t.storageSaver) || !t.error.isEmpty() ||
        t.readPending.size() >= CacheConcurrentReads)
        return;
    for (int piece : std::as_const(t.readWanted)) {
        if (t.readPending.size() >= CacheConcurrentReads)
            break;
        if (t.readPending.contains(piece) || t.unavailable.contains(piece) ||
            m_cache.contains(cacheKey(t.id, piece)))
            continue;
        const auto pi = lt::piece_index_t(piece);
        // have_piece is synchronous. Remember misses until the verification
        // alert or a new demand, but never reuse a positive verification.
        if (!t.handle.have_piece(pi)) {
            t.unavailable.insert(piece);
            continue;
        }
        t.readPending.insert(piece);
        t.handle.read_piece(pi);
    }
}

QByteArray TorrentEngine::readVerified(const QString& id, qint64 offset, qint64 maxBytes) {
    QByteArray result;
    if (auto* t = streamTorrent(id))
        cachedBytes(*t, offset, maxBytes, &result);
    return result;
}

qint64 TorrentEngine::cachedBytes(const Torrent& t, qint64 offset, qint64 maxBytes,
                                  QByteArray* output) {
    if (offset < 0 || maxBytes <= 0 || offset >= t.stream.size)
        return 0;
    const qint64 start = t.fileOffset + offset;
    const qint64 end = start + std::min(maxBytes, t.stream.size - offset);
    qint64 cursor = start;
    while (cursor < end) {
        const int piece = int(cursor / t.pieceSize);
        const QString key = cacheKey(t.id, piece);
        auto it = m_cache.find(key);
        if (it == m_cache.end())
            break;
        const qint64 within = cursor % t.pieceSize;
        const qint64 take = std::min(qint64(it->bytes.size()) - within, end - cursor);
        if (take <= 0)
            break;
        if (output) {
            m_lru.splice(m_lru.begin(), m_lru, it->lru);
            output->append(it->bytes.constData() + within, int(take));
        }
        cursor += take;
    }
    return cursor - start;
}

void TorrentEngine::cachePiece(const QString& key, QByteArray bytes) {
    if (bytes.isEmpty() || bytes.size() > m_ramCacheLimit)
        return;
    if (auto old = m_cache.find(key); old != m_cache.end()) {
        CacheEntry& entry = old.value();
        m_cacheBytes -= entry.bytes.size();
        m_lru.erase(entry.lru);
        m_cache.erase(old);
    }
    m_lru.push_front(key);
    m_cache.insert(key, CacheEntry{std::move(bytes), m_lru.begin()});
    m_cacheBytes += m_cache.value(key).bytes.size();
    evictCache();
}

void TorrentEngine::maybeStreamReady(Torrent& t) {
    if (t.streamReadyEmitted || t.stream.size <= 0 || t.userPaused || t.prioritiesPending ||
        (m_storagePressure && !t.storageSaver) || !t.error.isEmpty() || m_stopping)
        return;
    const qint64 target = std::min(StartupBytes, t.stream.size);
    const qint64 buffered = cachedBytes(t, 0, target, nullptr);
    if (buffered >= target) {
        for (int piece : t.bootstrapPieces)
            if (!t.handle.have_piece(lt::piece_index_t(piece))) {
                // A reselected file can have a warm header and no active
                // window. Reinstate its footer deadlines in that case.
                if (t.window.first < 0)
                    schedule(t, 0, target);
                return;
            }
        t.streamReadyEmitted = true;
        // Consumers resolve the playable file from the last published snapshot when
        // streamReady arrives. Publish the snapshot that contains the selection first so
        // the signal contract does not depend on the periodic publish timer's phase.
        publish();
        emit streamReady(t.id, t.stream.id);
        return;
    }
    schedule(t, buffered, target - buffered);
}

void TorrentEngine::evictCache() {
    while (m_cacheBytes > m_ramCacheLimit && !m_lru.empty()) {
        const QString key = m_lru.back();
        m_lru.pop_back();
        auto it = m_cache.find(key);
        if (it != m_cache.end()) {
            m_cacheBytes -= it->bytes.size();
            m_cache.erase(it);
        }
    }
}

qint64 TorrentEngine::cacheBytes() const {
    return m_diskUsage;
}
void TorrentEngine::setCacheLimitBytes(qint64 bytes) {
    if (!m_session || m_root.isEmpty())
        return;
    m_diskQuotaLimit = std::max<qint64>(0, bytes);
    for (auto* t : m_torrents) {
        const auto ti = t->handle.is_valid() ? t->handle.torrent_file() : nullptr;
        if (!ti || t->selected < 0 || t->storageSaver)
            continue;
        if (!selectedFilesFit(*t, t->selected)) {
            t->error =
                "Selected media does not fit within the remaining cache quota or disk space.";
            t->handle.pause();
        } else
            configureFiles(*t);
    }
    m_lastDiskScan.invalidate();
    scanManagedStorage();
    publish();
}

void TorrentEngine::setNetworkLimits(int connections, int uploadKiB, int downloadKiB) {
    m_connectionsLimit = std::clamp(connections, 20, 1000);
    m_uploadLimitKiB = std::clamp(uploadKiB, 0, 102400);
    m_downloadLimitKiB = std::clamp(downloadKiB, 0, 102400);
    if (!m_session)
        return;
    lt::settings_pack settings;
    settings.set_int(lt::settings_pack::connections_limit, m_connectionsLimit);
    settings.set_int(lt::settings_pack::upload_rate_limit, m_uploadLimitKiB * 1024);
    settings.set_int(lt::settings_pack::download_rate_limit, m_downloadLimitKiB * 1024);
    m_session->apply_settings(settings);
}

void TorrentEngine::setDiscovery(bool dht, bool lsd, bool portMapping) {
    m_dhtEnabled = dht;
    m_lsdEnabled = lsd;
    m_portMappingEnabled = portMapping;
    if (!m_session)
        return;
    lt::settings_pack settings;
    settings.set_bool(lt::settings_pack::enable_dht, dht);
    settings.set_bool(lt::settings_pack::enable_lsd, lsd);
    settings.set_bool(lt::settings_pack::enable_upnp, portMapping);
    settings.set_bool(lt::settings_pack::enable_natpmp, portMapping);
    m_session->apply_settings(settings);
}

void TorrentEngine::setStorageSaver(bool enabled) {
    m_storageSaver = enabled;
}

void TorrentEngine::updateSaverConnections() {
    const bool needed = std::any_of(m_torrents.cbegin(), m_torrents.cend(), [](const Torrent* t) {
        return t->storageSaver && !t->userPaused;
    });
    if (!m_session || needed == (m_peerDelaySeconds >= 0))
        return;
    // Each completed window looks finished to libtorrent. Keep its seeders
    // between windows and allow prompt reconnection after force_recheck.
    // These settings are session-wide. Restore them when saver playback stops.
    lt::settings_pack settings;
    if (needed) {
        const auto previous = m_session->get_settings();
        m_closeRedundantPeers = previous.get_bool(lt::settings_pack::close_redundant_connections);
        m_peerDelaySeconds = previous.get_int(lt::settings_pack::min_reconnect_time);
    }
    settings.set_bool(lt::settings_pack::close_redundant_connections,
                      !needed && m_closeRedundantPeers);
    settings.set_int(lt::settings_pack::min_reconnect_time, needed ? 1 : m_peerDelaySeconds);
    m_session->apply_settings(settings);
    if (!needed)
        m_peerDelaySeconds = -1;
}

void TorrentEngine::setStreamAheadBytes(qint64 bytes) {
    m_streamAheadBytes = std::clamp<qint64>(bytes, 8LL * 1024 * 1024, 8LL * 1024 * 1024 * 1024);
    for (auto* t : m_torrents)
        if (t->metadataChecked && t->selected >= 0 && !t->userPaused &&
            (t->storageSaver || !m_storagePressure))
            applyStreamWindow(*t, t->lastWindowOffset);
}

void TorrentEngine::setStorageRoot(QString path) {
    QString errorMessage;
    const QString root = canonicalManagedRoot(path, &errorMessage);
    if (root.isEmpty()) {
        emit error(errorMessage);
        return;
    }
    if (root == m_root)
        return;
    for (const QString& known : managedRoots())
        if (nestedManagedRoots(root, known)) {
            emit error("Choose a download folder outside existing BitFly torrent folders.");
            return;
        }
    if (!m_root.isEmpty())
        m_extraRoots.insert(m_root);
    m_root = root;
    m_lastDiskScan.invalidate();
    scanManagedStorage();
    publish();
}

void TorrentEngine::adoptStorageRoots(QStringList roots) {
    for (const QString& path : roots) {
        QString errorMessage;
        const QString root = canonicalManagedRoot(path, &errorMessage);
        if (root.isEmpty() || root == m_root)
            continue;
        bool nested = false;
        for (const QString& known : managedRoots())
            nested |= nestedManagedRoots(root, known);
        if (nested)
            continue;
        m_extraRoots.insert(root);
    }
    m_lastDiskScan.invalidate();
    scanManagedStorage();
}

void TorrentEngine::purge(QString sessionId) {
    if (!isUuid(sessionId) || m_torrents.contains(sessionId) || m_removing.contains(sessionId)) {
        emit removalFinished(sessionId, true, false);
        return;
    }
    for (const QString& root : managedRoots()) {
        const QString dir = QDir(root).filePath(sessionId);
        const QFileInfo info(dir);
        if (!info.exists() && !isLinkOrReparsePoint(info))
            continue;
        const bool removed = removeOwnedDirectory(dir, sessionId);
        if (removed) {
            m_lastDiskScan.invalidate();
            scanManagedStorage();
            publish();
        } else
            emit error("Could not delete retained torrent data. Close any app using those files.");
        emit removalFinished(sessionId, true, removed);
        return;
    }
    emit removalFinished(sessionId, true, true);
}

void TorrentEngine::scanManagedStorage() {
    if (managedRoots().isEmpty())
        return;
    if (m_lastDiskScan.isValid() && m_lastDiskScan.elapsed() < 5000)
        return;
    m_lastDiskScan.restart();
    qint64 total = 0;
    int scanned = 0;
    bool capped = false;
    for (const QString& root : managedRoots()) {
        if (capped || !QFileInfo(root).isDir())
            continue;
        QDirIterator dirs(root, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::NoIteratorFlags);
        while (dirs.hasNext()) {
            if (++scanned > 100000) {
                capped = true;
                break;
            }
            const QFileInfo dirInfo(dirs.next());
            if (isLinkOrReparsePoint(dirInfo) || !isUuid(dirInfo.fileName()))
                continue;
            QDirIterator files(dirInfo.absoluteFilePath(), QDir::Files | QDir::NoDotAndDotDot,
                               QDirIterator::Subdirectories);
            while (files.hasNext()) {
                if (++scanned > 100000) {
                    capped = true;
                    break;
                }
                const QFileInfo info(files.next());
                if (!isLinkOrReparsePoint(info) && info.isFile()) {
                    const qint64 size = allocatedSize(info);
                    total = size > std::numeric_limits<qint64>::max() - total
                                ? std::numeric_limits<qint64>::max()
                                : total + size;
                }
            }
            if (capped)
                break;
        }
    }
    // Treat a truncated scan as full so unbounded trees cannot bypass admission.
    if (capped)
        total = std::max(total, m_diskQuotaLimit);
    if (m_diskUsage != total) {
        m_diskUsage = total;
        emit cacheBytesChanged(total);
    }
    const qint64 available = managedFreeBytes();
    m_storagePressure = m_diskUsage >= m_diskQuotaLimit || available < LowDiskFreeBytes;
    const bool atQuota = m_diskUsage >= m_diskQuotaLimit;
    for (auto* t : m_torrents)
        if (t->handle.is_valid()) {
            const bool active =
                t->lastDemandMs >= 0 && m_uptime.elapsed() - t->lastDemandMs < 120000;
            if (!t->storageSaver && m_storagePressure &&
                (!active || atQuota || available < LowDiskFreeBytes))
                t->handle.pause();
            else if ((t->storageSaver || !m_storagePressure) && !t->userPaused &&
                     t->error.isEmpty() && !t->prioritiesPending &&
                     (!t->metadataChecked || t->selected >= 0))
                t->handle.resume();
        }
}

bool TorrentEngine::writeAtomic(const QString& path, const QByteArray& bytes) {
    if (bytes.size() > MaxTorrentBytes) {
        emit error("Session state exceeds the supported size and could not be saved.");
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        emit error(
            "Could not save torrent state. Check the cache folder and available disk space.");
        return false;
    }
    if (!file.commit()) {
        emit error(
            "Could not commit torrent state. Check the cache folder and available disk space.");
        return false;
    }
    return true;
}

void TorrentEngine::save() {
    if (!m_session || m_stopping)
        return;
    for (auto* t : m_torrents)
        if (t->handle.is_valid()) {
            try {
                t->handle.save_resume_data(lt::torrent_handle::save_info_dict);
                ++m_resumePending;
            } catch (const lt::system_error&) {
            }
        }
}

void TorrentEngine::stop() {
    if (m_stopping)
        return;
    m_stopping = true;
    m_publishTimer.stop();
    if (m_session)
        for (auto* t : m_torrents)
            if (t->handle.is_valid()) {
                try {
                    t->handle.save_resume_data(lt::torrent_handle::save_info_dict);
                    ++m_resumePending;
                } catch (const lt::system_error&) {
                }
            }
    if (m_resumePending == 0)
        finishStop();
    else
        m_shutdownTimer.start(1500);
}

void TorrentEngine::finishStop() {
    m_shutdownTimer.stop();
    m_pollTimer.stop();
    if (m_session) {
        m_session->abort();
        m_session.reset();
    }
    m_resumePending = 0;
    emit stopped();
}

void TorrentEngine::poll() {
    if (!m_session)
        return;
    bool finishStopAfterAlerts = false;
    std::vector<lt::alert*> alerts;
    m_session->pop_alerts(&alerts);
    for (const lt::alert* alert : alerts) {
        if (auto* added = lt::alert_cast<lt::add_torrent_alert>(alert)) {
            const auto* cookie = added->params.userdata.get<Torrent>();
            Torrent* t = nullptr;
            for (auto* candidate : m_torrents)
                if (candidate == cookie &&
                    sameManagedPath(candidate->dataPath(),
                                    QString::fromStdString(added->params.save_path))) {
                    t = candidate;
                    break;
                }
            Torrent* removing = nullptr;
            for (auto* candidate : m_removing)
                if (candidate == cookie &&
                    sameManagedPath(candidate->dataPath(),
                                    QString::fromStdString(added->params.save_path))) {
                    removing = candidate;
                    break;
                }
            if (t)
                t->addPending = false;
            if (removing) {
                removing->addPending = false;
                if (!added->error && added->handle.is_valid()) {
                    removing->handle = added->handle;
                    detachTorrent(*removing);
                } else
                    finishRemoval(removing, true);
            } else if (t && !added->error && added->handle.is_valid()) {
                t->handle = added->handle;
                t->metadataStartedMs = m_uptime.elapsed();
                if (t->handle.torrent_file())
                    validateMetadata(*t);
                else if (t->userPaused || (m_storagePressure && !t->storageSaver))
                    t->handle.pause();
                else
                    t->handle.resume();
            } else if (added->handle.is_valid()) {
                // The caller removed this session while async_add_torrent was in flight.
                // The userdata cookie is intentionally treated as an opaque identity here.
                bool alreadyOwned = false;
                for (const auto* candidate : m_torrents)
                    if (candidate->handle == added->handle) {
                        alreadyOwned = true;
                        break;
                    }
                if (!alreadyOwned)
                    m_session->remove_torrent(added->handle);
            }
            if (added->error) {
                if (t)
                    t->error = QString::fromStdString(added->error.message());
                emit error(QString::fromStdString(added->error.message()));
            }
        } else if (auto* deleted = lt::alert_cast<lt::torrent_deleted_alert>(alert)) {
            for (auto* t : m_removing)
                if (t->deleteDataOnRemove && t->handle == deleted->handle) {
                    finishRemoval(t, true);
                    break;
                }
        } else if (auto* failed = lt::alert_cast<lt::torrent_delete_failed_alert>(alert)) {
            for (auto* t : m_removing)
                if (t->deleteDataOnRemove && t->handle == failed->handle) {
                    finishRemoval(t, false);
                    break;
                }
        } else if (auto* removed = lt::alert_cast<lt::torrent_removed_alert>(alert)) {
            for (auto* t : m_removing)
                if (!t->awaitingFileDeletion && t->handle == removed->handle) {
                    finishRemoval(t, true);
                    break;
                }
        } else if (auto* metadata = lt::alert_cast<lt::metadata_received_alert>(alert)) {
            for (auto* t : m_torrents)
                if (t->handle == metadata->handle)
                    validateMetadata(*t);
        } else if (auto* checked = lt::alert_cast<lt::torrent_checked_alert>(alert)) {
            // Restored pieces can become readable as a batch without individual
            // piece_finished alerts. Recheck the startup range after verification.
            for (auto* t : m_torrents)
                if (t->handle == checked->handle) {
                    t->unavailable.clear();
                    maybeStreamReady(*t);
                    requestPieceReads(*t);
                    break;
                }
        } else if (auto* piece = lt::alert_cast<lt::read_piece_alert>(alert)) {
            for (auto* t : m_torrents)
                if (t->handle == piece->handle) {
                    const int index = int(piece->piece);
                    t->readPending.remove(index);
                    t->backgroundDeadlines.remove(index);
                    const bool wanted = t->readWanted.removeOne(index);
                    if (!piece->error && piece->buffer && piece->size > 0) {
                        cachePiece(cacheKey(t->id, index),
                                   QByteArray(piece->buffer.get(), piece->size));
                        if (wanted && t->streamReadyEmitted)
                            emit verifiedDataAvailable(t->stream.id);
                        maybeStreamReady(*t);
                    }
                    requestPieceReads(*t);
                    break;
                }
        } else if (auto* done = lt::alert_cast<lt::save_resume_data_alert>(alert)) {
            for (auto* t : m_torrents)
                if (t->handle == done->handle) {
                    auto params = done->params;
                    if (t->storageSaver)
                        forgetPayload(params);
                    // A save may race the disk thread's priority update. Record
                    // the user's choice, including an all-zero pending selection.
                    if (t->metadataChecked) {
                        params.file_priorities = t->priorities(t->selected);
                        params.piece_priorities.clear();
                    }
                    if (t->userPaused)
                        params.flags |= lt::torrent_flags::paused;
                    else
                        params.flags &= ~lt::torrent_flags::paused;
                    try {
                        const auto bytes = lt::write_resume_data_buf(params);
                        writeAtomic(QDir(t->dir).filePath(".fastresume"),
                                    QByteArray(bytes.data(), int(bytes.size())));
                    } catch (const std::exception& e) {
                        emit error("Could not preserve resume data: " +
                                   QString::fromUtf8(e.what()));
                    }
                    break;
                }
            if (--m_resumePending <= 0 && m_stopping)
                finishStopAfterAlerts = true;
        } else if (lt::alert_cast<lt::save_resume_data_failed_alert>(alert)) {
            if (--m_resumePending <= 0 && m_stopping)
                finishStopAfterAlerts = true;
        } else if (auto* finished = lt::alert_cast<lt::piece_finished_alert>(alert)) {
            for (auto* t : m_torrents)
                if (t->handle == finished->handle) {
                    t->unavailable.remove(int(finished->piece_index));
                    t->backgroundDeadlines.remove(int(finished->piece_index));
                    if (t->readWanted.contains(int(finished->piece_index)))
                        requestPieceReads(*t);
                    if (t->bootstrapPieces.contains(int(finished->piece_index)))
                        maybeStreamReady(*t);
                    break;
                }
        } else if (auto* errorAlert = lt::alert_cast<lt::torrent_error_alert>(alert)) {
            const auto message = QString::fromStdString(errorAlert->message());
            for (auto* t : m_torrents)
                if (t->handle == errorAlert->handle) {
                    t->error = message;
                    t->prioritiesPending = false;
                    break;
                }
            emit error(message);
        } else if (auto* trackerError = lt::alert_cast<lt::tracker_error_alert>(alert)) {
            emit diagnostic(QString::fromStdString(trackerError->message()));
        } else if (auto* trackerReply = lt::alert_cast<lt::tracker_reply_alert>(alert)) {
            emit diagnostic(QString::fromStdString(trackerReply->message()));
        } else if (auto* connectAlert = lt::alert_cast<lt::peer_connect_alert>(alert)) {
            emit diagnostic(QString::fromStdString(connectAlert->message()));
        } else if (auto* disconnectAlert = lt::alert_cast<lt::peer_disconnected_alert>(alert)) {
            emit diagnostic(QString::fromStdString(disconnectAlert->message()));
        } else if (auto* peerError = lt::alert_cast<lt::peer_error_alert>(alert)) {
            emit diagnostic(QString::fromStdString(peerError->message()));
        } else if (auto* blocked = lt::alert_cast<lt::peer_blocked_alert>(alert)) {
            emit diagnostic(QString::fromStdString(blocked->message()));
        }
        if (!m_session)
            break;
    }
    // A piece_finished alert can precede a readable piece. Before the
    // player opens the URL there is no HTTP retry, so use the existing
    // fallback timer to recheck the startup head and container footer.
    if (!m_stopping && m_session && sender() == &m_pollTimer)
        for (auto* t : m_torrents)
            if (!t->streamReadyEmitted && t->window.first >= 0 && t->handle.is_valid())
                maybeStreamReady(*t);
    // file_prio_alert wakes poll(). The timer also covers dropped alerts.
    // Check the actual vector, since an earlier change can finish after a
    // different episode was requested. Never enable payloads for that old file.
    if (!m_stopping && m_session) {
        for (auto* t : m_torrents) {
            if (!t->prioritiesPending || !t->handle.is_valid() ||
                t->handle.get_file_priorities() !=
                    t->priorities(t->storageSaver ? -1 : t->applyingFile))
                continue;
            t->prioritiesPending = false;
            if (t->applyingFile != t->selected) {
                t->applyPriorities();
                continue;
            }
            if (t->selected < 0 || !t->error.isEmpty())
                continue;
            t->handle.unset_flags(lt::torrent_flags::upload_mode);
            if (!t->userPaused && (t->storageSaver || !m_storagePressure)) {
                t->handle.resume();
                maybeStreamReady(*t);
            }
        }
    }
    if (finishStopAfterAlerts)
        finishStop();
}

QVariantMap TorrentEngine::snapshot(Torrent& t) {
    QVariantMap out{{"id", t.id},
                    {"name", t.name},
                    {"state", "metadata"},
                    {"progress", 0.0},
                    {"rate", 0},
                    {"peers", 0},
                    {"downloaded", 0},
                    {"total", 0},
                    {"buffer", 0.0},
                    {"error", t.error},
                    {"selected", t.selected},
                    {"needsSelection", t.needsSelection},
                    {"input", t.input},
                    {"storageSaver", t.storageSaver},
                    {"storageRollovers", t.storageRollovers},
                    {"savePath", QDir::toNativeSeparators(t.dataPath())}};
    if (t.metadataChecked && t.handle.is_valid()) {
        const auto s = t.handle.status({});
        if (t.needsSelection && t.error.isEmpty())
            out["state"] = "Choose a file";
        else if (t.userPaused || (m_storagePressure && !t.storageSaver) || !t.error.isEmpty())
            out["state"] = "paused";
        else
            out["state"] = t.prioritiesPending ? "preparing" : statusName(s.state);
        if (t.selected >= 0 && !t.prioritiesPending)
            out["progress"] = double(s.progress_ppm) / 1000000.0;
        t.payloadRate = s.download_payload_rate;
        out["rate"] = s.download_payload_rate;
        out["uploaded"] = s.total_upload;
        out["uploadRate"] = s.upload_payload_rate;
        out["uploadLimitKiB"] = m_uploadLimitKiB;
        out["downloadLimitKiB"] = m_downloadLimitKiB;
        out["connectionsLimit"] = m_connectionsLimit;
        out["peers"] = s.num_peers;
        out["downloaded"] = s.total_done;
        out["total"] = t.totalSize;
        if (!t.magnet.isEmpty())
            out["magnet"] = t.magnet;
        if (!t.stream.id.isEmpty()) {
            out["selectedName"] = t.stream.name;
            out["selectedSize"] = t.stream.size;
        }
        const qint64 startupTarget = std::min(StartupBytes, t.stream.size);
        const qint64 buffered = cachedBytes(t, 0, startupTarget, nullptr);
        double bootstrap = 1.0;
        if (!t.streamReadyEmitted && !t.bootstrapPieces.isEmpty()) {
            int present = 0;
            for (int piece : t.bootstrapPieces)
                if (t.handle.have_piece(lt::piece_index_t(piece)))
                    ++present;
            bootstrap = double(present) / t.bootstrapPieces.size();
        }
        out["buffer"] = std::min(startupTarget ? double(buffered) / startupTarget : 0.0, bootstrap);
    } else if (t.userPaused || (m_storagePressure && !t.storageSaver) || !t.error.isEmpty()) {
        out["state"] = "paused";
    } else if (t.metadataStartedMs >= 0 && m_uptime.elapsed() - t.metadataStartedMs >= 30000) {
        // A slow magnet can still resolve. Do not turn a wait into a permanent error.
        out["error"] = "Still waiting for torrent metadata. Check peer connectivity or try "
                       "another magnet link.";
    }
    if (!out.contains("magnet") && t.input.startsWith("magnet:", Qt::CaseInsensitive))
        out["magnet"] = t.input;
    out["files"] = t.files;
    return out;
}

void TorrentEngine::publish() {
    scanManagedStorage();
    QVariantList list;
    for (auto* t : m_torrents)
        list.append(snapshot(*t));
    emit sessionsChanged(list);
}
} // namespace bitfly
