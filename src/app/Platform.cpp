#include "Platform.h"
#include "SubtitleTracks.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <shobjidl.h>
#include <wincrypt.h>
#endif
namespace bitfly {
bool prefersReducedMotion() {
#ifdef Q_OS_WIN
    BOOL enabled = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0))
        return !enabled;
#endif
    return false;
}
bool localFilePath(const QString& path) {
    if (path.contains(QChar::Null))
        return false;
#ifdef Q_OS_WIN
    // Reject UNC/device paths, alternate streams and mapped shares before probing the file.
    static const QRegularExpression drivePath(R"(^[A-Za-z]:/[^:"<>|?*]+$)");
    if (!drivePath.match(path).hasMatch())
        return false;
    const auto drive = GetDriveTypeW(QDir::toNativeSeparators(path.left(3)).toStdWString().c_str());
    if (drive != DRIVE_FIXED && drive != DRIVE_REMOVABLE && drive != DRIVE_RAMDISK &&
        drive != DRIVE_CDROM)
        return false;
#else
    if (!QDir::isAbsolutePath(path) || path.startsWith("//"))
        return false;
#endif
    return true;
}
static bool localPlayerPath(const QString& path) {
    if (!path.endsWith(".exe", Qt::CaseInsensitive) || !localFilePath(path))
        return false;
    static const QStringList nonPlayers = {"bitfly.exe",
                                           "cmd.exe",
                                           "powershell.exe",
                                           "powershell_ise.exe",
                                           "pwsh.exe",
                                           "wscript.exe",
                                           "cscript.exe",
                                           "mshta.exe",
                                           "rundll32.exe",
                                           "regsvr32.exe",
                                           "msiexec.exe",
                                           "explorer.exe",
                                           "wsl.exe",
                                           "bash.exe",
                                           "sh.exe",
                                           "wt.exe",
                                           "windowsterminal.exe",
                                           "python.exe",
                                           "pythonw.exe",
                                           "node.exe"};
    return !nonPlayers.contains(QFileInfo(path).fileName(), Qt::CaseInsensitive);
}
bool validPlayer(const QString& path) {
    const QString normalized = QDir::fromNativeSeparators(path);
    if (!localPlayerPath(normalized))
        return false;
    const QFileInfo file(normalized);
    if (!file.isFile())
        return false;
    const QString target = file.canonicalFilePath();
    if ((target != normalized && !localPlayerPath(target)) ||
        target.compare(QCoreApplication::applicationFilePath(), Qt::CaseInsensitive) == 0)
        return false;
#ifdef Q_OS_WIN
    // Some desktop players use the console subsystem, so accept both kinds of Windows EXE.
    DWORD type = 0;
    const auto native = QDir::toNativeSeparators(target).toStdWString();
    return GetBinaryTypeW(native.c_str(), &type) &&
           (type == SCS_32BIT_BINARY || type == SCS_64BIT_BINARY);
#else
    return file.isExecutable();
#endif
}
#ifdef Q_OS_WIN
static QStringList registeredVideoPlayers() {
    QStringList paths;
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IEnumAssocHandlers* handlers = nullptr;
    if (SUCCEEDED(SHAssocEnumHandlers(L".mp4", ASSOC_FILTER_RECOMMENDED, &handlers))) {
        IAssocHandler* handler = nullptr;
        ULONG fetched = 0;
        while (handlers->Next(1, &handler, &fetched) == S_OK) {
            PWSTR path = nullptr;
            if (SUCCEEDED(handler->GetName(&path))) {
                paths << QString::fromWCharArray(path);
                CoTaskMemFree(path);
            }
            handler->Release();
        }
        handlers->Release();
    }
    if (SUCCEEDED(initialized))
        CoUninitialize();
    return paths;
}
#endif
QStringList installedPlayerPaths(const QString& vlcPath) {
    QStringList candidates{vlcPath};
#ifdef Q_OS_WIN
    candidates << registeredVideoPlayers();
    // Supplement Windows' recommendations for players that don't register file associations.
    const QStringList locations = {"VideoLAN/VLC/vlc.exe",
                                   "mpv/mpv.exe",
                                   "mpv.net/mpvnet.exe",
                                   "MPC-HC/mpc-hc64.exe",
                                   "MPC-HC/mpc-hc.exe",
                                   "MPC-BE x64/mpc-be64.exe",
                                   "MPC-BE/mpc-be.exe",
                                   "DAUM/PotPlayer/PotPlayerMini64.exe",
                                   "DAUM/PotPlayer/PotPlayerMini.exe",
                                   "Windows Media Player/wmplayer.exe"};
    QStringList roots = {qEnvironmentVariable("ProgramFiles"),
                         qEnvironmentVariable("ProgramFiles(x86)"),
                         qEnvironmentVariable("ProgramW6432")};
    const auto local = qEnvironmentVariable("LOCALAPPDATA");
    if (!local.isEmpty())
        roots << local + "/Programs";
    roots.removeDuplicates();
    for (const auto& root : roots) {
        if (root.isEmpty())
            continue;
        for (const auto& location : locations)
            candidates << root + "/" + location;
    }
#endif
    QStringList players;
    QStringList names;
    for (const auto& candidate : candidates) {
        const auto path = QDir::fromNativeSeparators(candidate);
        // Prefer the selected or registered installation over a duplicate 32/64-bit build.
        const auto name = QFileInfo(path).fileName();
        if (!names.contains(name, Qt::CaseInsensitive) && validPlayer(path)) {
            players << path;
            names << name;
        }
    }
    return players;
}
static bool isMediaPlayerClassic(const QString& name) {
    return name == "mpc-hc.exe" || name == "mpc-hc64.exe" || name == "mpc-be.exe" ||
           name == "mpc-be64.exe";
}
bool playerSupportsSubtitles(const QString& path) {
    const auto name = QFileInfo(path).fileName().toLower();
    return name == "vlc.exe" || name == "mpv.exe" || isMediaPlayerClassic(name);
}
QStringList playerArguments(const QString& path, const QUrl& url, int resumeSeconds,
                            const QString& subtitlePath) {
    if (!url.isValid() || url.scheme() != "http" || url.host() != "127.0.0.1" ||
        !url.userInfo().isEmpty())
        return {};
    const auto stream = url.toString(QUrl::FullyEncoded);
    const auto name = QFileInfo(path).fileName().toLower();
    const auto subtitle =
        validSubtitleFile(subtitlePath) ? QDir::toNativeSeparators(subtitlePath) : QString();
    QStringList args;
    if (name == "vlc.exe") {
        args << "--no-one-instance" << "--play-and-exit"
             << "--start-time=" + QString::number(qMax(0, resumeSeconds));
        if (!subtitle.isEmpty())
            args << "--sub-file=" + subtitle;
    } else if (name == "mpv.exe") {
        args << "--force-window=yes" << "--keep-open=no";
        if (!subtitle.isEmpty())
            args << "--sub-file=" + subtitle;
        args << "--";
    } else if (isMediaPlayerClassic(name)) {
        args << "/new" << "/close";
        if (!subtitle.isEmpty())
            args << "/sub" << subtitle;
    }
    args << stream;
    return args;
}
QByteArray protectSecret(const QString& secret) {
    if (secret.isEmpty())
        return {};
#ifdef Q_OS_WIN
    auto bytes = secret.toUtf8();
    DATA_BLOB input{DWORD(bytes.size()), reinterpret_cast<BYTE*>(bytes.data())}, output{};
    if (!CryptProtectData(&input, L"BitFly indexer key", nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &output))
        return {};
    const QByteArray protectedBytes(reinterpret_cast<char*>(output.pbData), output.cbData);
    LocalFree(output.pbData);
    return protectedBytes;
#else
    return {};
#endif
}
QString unprotectSecret(const QByteArray& secret) {
#ifdef Q_OS_WIN
    DATA_BLOB input{DWORD(secret.size()),
                    reinterpret_cast<BYTE*>(const_cast<char*>(secret.constData()))},
        output{};
    if (secret.isEmpty() || !CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
                                                CRYPTPROTECT_UI_FORBIDDEN, &output))
        return {};
    const QString value = QString::fromUtf8(reinterpret_cast<char*>(output.pbData), output.cbData);
    SecureZeroMemory(output.pbData, output.cbData);
    LocalFree(output.pbData);
    return value;
#else
    return {};
#endif
}
bool validVlc(const QString& path) {
    return QFileInfo(path).fileName().compare("vlc.exe", Qt::CaseInsensitive) == 0 &&
           validPlayer(path);
}
QString findVlc(const QString& preferred) {
    if (validVlc(preferred))
        return QFileInfo(preferred).absoluteFilePath();
    QStringList candidates;
#ifdef Q_OS_WIN
    for (const auto& hive : {QString("HKEY_CURRENT_USER"), QString("HKEY_LOCAL_MACHINE")}) {
        for (const auto& view :
             {QSettings::NativeFormat, QSettings::Registry32Format, QSettings::Registry64Format}) {
            QSettings reg(hive + "\\Software\\VideoLAN\\VLC", view);
            candidates << reg.value("InstallDir").toString() + "/vlc.exe"
                       << reg.value(".").toString();
            QSettings app(
                hive + "\\Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\vlc.exe", view);
            candidates << app.value(".").toString();
        }
    }
#endif
    for (const auto& env : {"ProgramFiles", "ProgramFiles(x86)", "ProgramW6432"})
        if (!qEnvironmentVariable(env).isEmpty())
            candidates << qEnvironmentVariable(env) + "/VideoLAN/VLC/vlc.exe";
    for (const auto& path : candidates)
        if (validVlc(path))
            return QDir::cleanPath(path);
    return {};
}
std::optional<std::array<int, 3>> stableVersion(QString value) {
    static const QRegularExpression re("^v?(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)(?:"
                                       "\\+[0-9A-Za-z-]+(?:\\.[0-9A-Za-z-]+)*)?$");
    auto m = re.match(value);
    if (!m.hasMatch())
        return {};
    std::array<int, 3> result{};
    for (int i = 0; i < 3; ++i) {
        bool ok = false;
        result[i] = m.captured(i + 1).toInt(&ok);
        if (!ok)
            return {};
    }
    return result;
}
} // namespace bitfly
