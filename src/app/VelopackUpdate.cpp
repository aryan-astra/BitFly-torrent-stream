#include "VelopackUpdate.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace bitfly {
namespace {
#if defined(Q_PROCESSOR_ARM_64)
constexpr auto channel = "win-arm64";
#else
constexpr auto channel = "win-x64";
#endif
UpdatePackage package(const vpkc_asset_t* asset) {
    if (!asset)
        return {};
    return {QString::fromUtf8(asset->PackageId), QString::fromUtf8(asset->Version),
            QString::fromUtf8(asset->Type),      QString::fromUtf8(asset->FileName),
            QByteArray(asset->SHA256),           asset->Size};
}
QByteArray updaterDigest(const QString& root) {
    QFile file(root + "/Update.exe");
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (QFileInfo(file).isSymLink() || !file.open(QIODevice::ReadOnly) || file.size() <= 0 ||
        file.size() > 32 * 1024 * 1024 || !hash.addData(&file))
        return {};
    return hash.result();
}
} // namespace

std::shared_ptr<VelopackUpdate> VelopackUpdate::installed(const QString& currentVersion) {
    QDir app(QCoreApplication::applicationDirPath());
    if (app.dirName() != "current" || !app.exists("sq.version") || !app.cdUp() ||
        !app.exists("Update.exe") || app.exists(".portable"))
        return {};
    auto updates = std::make_shared<VelopackUpdate>(app.absolutePath(), currentVersion);
    auto* source = vpkc_new_source_github("https://github.com/aryan-astra/BitFly-torrent-stream",
                                          nullptr, false);
    return updates->open(source) ? updates : nullptr;
}

VelopackUpdate::VelopackUpdate(QString root, QString currentVersion)
    : m_root(std::move(root)), m_currentVersion(std::move(currentVersion)) {}

bool VelopackUpdate::open(vpkc_update_source_t* source, vpkc_locator_config_t* locator) {
    if (!source)
        return false;
    QByteArray explicitChannel(channel);
    vpkc_update_options_t options{false, explicitChannel.data(), 10};
    vpkc_update_manager_t* manager = nullptr;
    const bool opened = vpkc_new_update_manager_with_source(source, &options, locator, &manager);
    vpkc_free_source(source);
    m_manager.reset(manager);
    if (!opened || !manager || vpkc_is_portable(manager))
        return false;
    char id[128]{}, versionText[128]{};
    vpkc_get_app_id(manager, id, sizeof(id) - 1);
    vpkc_get_current_version(manager, versionText, sizeof(versionText) - 1);
    return QByteArray(id) == "BitFly.Desktop" && QString::fromUtf8(versionText) == m_currentVersion;
}

bool VelopackUpdate::validDeltaChain() const {
    if (!m_update->DeltasToTargetCount || m_update->DeltasToTargetCount > 10)
        return false;
    // Only use the installed base, never a pending package from another channel.
    const auto base = package(m_update->BaseRelease);
    const QString prefix = m_package.id + "-" + m_currentVersion;
    if (base.id != m_package.id || base.version != m_currentVersion ||
        (base.fileName != prefix + "-full.nupkg" &&
         base.fileName != prefix + "-" + channel + "-full.nupkg"))
        return false;
    // Validate every remote filename before the SDK joins it to the packages directory.
    QString previous = m_currentVersion;
    for (size_t i = 0; i < m_update->DeltasToTargetCount; ++i) {
        const auto delta = package(m_update->DeltasToTarget[i]);
        if (!delta.validFor(previous, channel, true))
            return false;
        previous = delta.version;
    }
    return previous == m_package.version;
}

QString VelopackUpdate::packagePath() const {
    return m_root + "/packages/" + m_package.fileName;
}

bool VelopackUpdate::recordReconstruction() {
    // The native patcher recompresses the archive, so a verified delta chain
    // need not produce the same ZIP bytes as the separately published full asset.
    vpkc_asset_t* pending = nullptr;
    if (!vpkc_update_pending_restart(m_manager.get(), &pending))
        return false;
    auto rebuilt = package(pending);
    vpkc_free_asset(pending);
    if (rebuilt.id != m_package.id || rebuilt.version != m_package.version ||
        rebuilt.fileName != m_package.fileName || !rebuilt.size || rebuilt.size > 256 * 1024 * 1024)
        return false;

    QFile file(packagePath());
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (QFileInfo(file).isSymLink() || !file.open(QIODevice::ReadOnly) ||
        quint64(file.size()) != rebuilt.size || !hash.addData(&file))
        return false;
    rebuilt.sha256 = hash.result().toHex();
    m_rebuiltFrom = m_package.sha256;
    m_package = m_rebuilt = rebuilt;
    return true;
}

void VelopackUpdate::check() {
    ready = false;
    version.clear();
    m_update.reset();
    vpkc_update_info_t* update = nullptr;
    const auto result = vpkc_check_for_updates(m_manager.get(), &update);
    m_update.reset(update);
    if (result == NO_UPDATE_AVAILABLE) {
        message = "You’re using the latest stable version.";
    } else if (result == REMOTE_IS_EMPTY) {
        message = "No compatible stable release was found. Try checking again later.";
    } else if (result != UPDATE_AVAILABLE || !m_update) {
        message = "Could not check GitHub for updates. Try again later.";
    } else {
        m_package = package(m_update->TargetFullRelease);
        if (m_update->IsDowngrade || !m_package.validFor(m_currentVersion, channel, false)) {
            m_update.reset();
            message = "The release does not match this installation or lacks a valid checksum.";
            return;
        }
        version = m_package.version;
        message = "BitFly " + version + " is available.";
        // Reuse a reconstructed archive only within the process that verified
        // the chain. A new process accepts only an exact published full hash.
        if (m_rebuilt.fileName == m_package.fileName && m_rebuiltFrom == m_package.sha256)
            m_package = m_rebuilt;
        if (m_updaterDigest.isEmpty())
            m_updaterDigest = updaterDigest(m_root);
        ready = !m_updaterDigest.isEmpty() && m_package.verified(packagePath()) &&
                m_updaterDigest == updaterDigest(m_root);
        if (ready)
            message = "BitFly " + version + " is ready to install.";
    }
}

void VelopackUpdate::download() {
    if (!m_update || ready)
        return;
    // A full download can succeed without replacing Update.exe. Don't let a
    // retry adopt a changed updater or discard an otherwise verified package.
    if (m_updaterDigest.isEmpty() || m_updaterDigest != updaterDigest(m_root)) {
        message =
            "Update.exe changed or is missing. Download blocked. Repair BitFly with the installer.";
        return;
    }
    const auto report = [](void* context, size_t value) {
        static_cast<VelopackUpdate*>(context)->percent = int(qMin<size_t>(value, 100));
    };
    // Velopack returns success without validating a pre-existing target.
    // Discard only the exact stale cache entry on an explicit retry, then
    // request the full package instead of using the suspect file as a base.
    auto plan = *m_update;
    const auto path = packagePath();
    const QFileInfo cached(path);
    const bool stale = cached.exists() || cached.isSymLink();
    if (stale && (cached.isSymLink() || !cached.isFile() || !QFile::remove(path))) {
        message = "Could not replace the cached update. Close other BitFly copies and retry.";
        return;
    }
    if (stale || !validDeltaChain()) {
        plan.BaseRelease = nullptr;
        plan.DeltasToTarget = nullptr;
        plan.DeltasToTargetCount = 0;
    }
    m_package = package(plan.TargetFullRelease);
    m_rebuilt = {};
    // DownloadUpdates can refresh Update.exe. Only run after explicit user consent.
    if (!vpkc_download_updates(m_manager.get(), &plan, report, this)) {
        message = "The update download failed. Check your connection and retry.";
        return;
    }
    if (!m_package.verified(path) && !(plan.DeltasToTargetCount && recordReconstruction())) {
        message = "The update checksum did not match. Installation was blocked.";
        return;
    }
    m_updaterDigest = updaterDigest(m_root);
    ready = !m_updaterDigest.isEmpty();
    message =
        ready ? "BitFly " + version + " is ready to install." : "Could not verify Update.exe.";
}

bool VelopackUpdate::applyAndRestart() {
    if (!ready || !m_update)
        return false;
    if (!m_package.verified(packagePath())) {
        ready = false;
        message =
            "The saved update is missing or changed. Installation was blocked. Download it again.";
        return false;
    }
    if (m_updaterDigest != updaterDigest(m_root)) {
        ready = false;
        message = "Update.exe changed or is missing. Installation was blocked. Repair BitFly with "
                  "the installer.";
        return false;
    }
    if (!vpkc_wait_exit_then_apply_updates(m_manager.get(), m_update->TargetFullRelease, false,
                                           true, nullptr, 0)) {
        // Keep the verified download available. A retry repeats both checks above.
        message = "Could not start the updater. Close other BitFly copies and try again.";
        return false;
    }
    ready = false;
    return true;
}
} // namespace bitfly
