#include "UpdateService.h"
#include "Platform.h"
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QThread>

#ifdef Q_OS_WIN
#include <qt_windows.h>

#include <appmodel.h>
#endif
#ifdef BITFLY_VELOPACK
#include "VelopackUpdate.h"
#endif

namespace bitfly {
namespace {
bool storeManaged() {
#if defined(BITFLY_STORE)
    return true;
#elif defined(Q_OS_WIN)
    UINT32 length = 0;
    // Only an explicitly unpackaged process can opt into a direct updater.
    return GetCurrentPackageFullName(&length, nullptr) != APPMODEL_ERROR_NO_PACKAGE;
#else
    return false;
#endif
}
} // namespace

bool UpdatePackage::validFor(const QString& currentVersion, const QString& channel,
                             bool delta) const {
    const auto candidate = stableVersion(version), current = stableVersion(currentVersion);
    static const QRegularExpression sha256Pattern(R"(\A[0-9a-fA-F]{64}\z)");
    const QString kind = delta ? "Delta" : "Full";
    return id == "BitFly.Desktop" && (channel == "win-x64" || channel == "win-arm64") &&
           candidate && current && *candidate > *current && !version.startsWith('v') &&
           !version.contains('+') && type == kind &&
           fileName == id + "-" + version + "-" + channel + "-" + kind.toLower() + ".nupkg" &&
           size > 0 && size <= 256 * 1024 * 1024 &&
           sha256Pattern.match(QString::fromLatin1(sha256)).hasMatch();
}

bool UpdatePackage::verified(const QString& path) const {
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    return !QFileInfo(path).isSymLink() && file.open(QIODevice::ReadOnly) &&
           quint64(file.size()) == size && hash.addData(&file) &&
           hash.result().toHex() == sha256.toLower();
}

void UpdateService::initialize() {
#ifdef BITFLY_VELOPACK
    if (!storeManaged()) {
        // A downloaded update must never install just because the user reopened BitFly.
        vpkc_app_set_auto_apply_on_startup(false);
        vpkc_app_run(nullptr);
    }
#endif
}

UpdateService::UpdateService(QString currentVersion, QObject* parent, bool diagnostic)
    : QObject(parent) {
    if (storeManaged()) {
        m_mode = "store";
        m_message = "Microsoft Store manages updates.";
        return;
    }
    m_mode = "portable";
    m_message = "Replace the extracted folder to update this copy.";
    if (diagnostic) {
        m_message = "Update checks are off in diagnostics.";
        return;
    }
#ifdef BITFLY_VELOPACK
    m_updates = VelopackUpdate::installed(currentVersion);
    if (m_updates) {
        m_mode = "velopack";
        m_message = "Ready to check for stable updates.";
        connect(&m_progressTimer, &QTimer::timeout, this, &UpdateService::changed);
    }
#else
    Q_UNUSED(currentVersion)
#endif
}

double UpdateService::progress() const {
#ifdef BITFLY_VELOPACK
    if (m_updates && m_busy)
        return m_updates->percent.load() / 100.0;
#endif
    return m_ready ? 1.0 : 0.0;
}

void UpdateService::check() {
    start(false);
}
void UpdateService::download() {
    if (!m_version.isEmpty() && !m_ready)
        start(true);
}

void UpdateService::start(bool download) {
#ifdef BITFLY_VELOPACK
    if (!m_updates || m_busy)
        return;
    m_busy = true;
    m_ready = false;
    m_updates->percent = 0;
    if (download) {
        m_progressTimer.start(100);
        m_message = "Downloading and verifying the update…";
    } else {
        m_version.clear();
        m_message = "Checking stable releases…";
    }
    // The SDK is synchronous and has no cancellation API. The worker holds only
    // its own SDK state, so closing the window never blocks on GitHub.
    auto* worker = QThread::create([updates = m_updates, download] {
        if (download)
            updates->download();
        else
            updates->check();
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    connect(worker, &QThread::finished, this, [this] {
        m_progressTimer.stop();
        m_busy = false;
        m_ready = m_updates->ready;
        m_message = m_updates->message;
        m_version = m_updates->version;
        emit changed();
    });
    worker->start();
    emit changed();
#else
    Q_UNUSED(download)
#endif
}

bool UpdateService::applyAndRestart() {
#ifdef BITFLY_VELOPACK
    if (!m_updates || m_busy || !m_ready)
        return false;
    m_busy = m_updates->applyAndRestart();
    m_ready = m_updates->ready;
    if (m_busy)
        return true;
    m_message = m_updates->message;
    emit changed();
#endif
    return false;
}
} // namespace bitfly
