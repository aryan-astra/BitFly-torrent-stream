#include "SubtitleTracks.h"
#include "Platform.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QTextStream>

namespace bitfly {
namespace {
bool localRegularFile(const QFileInfo& info) {
    return localFilePath(info.filePath()) && info.isFile() && !info.isSymLink() &&
           info.canonicalFilePath().compare(info.absoluteFilePath(), Qt::CaseInsensitive) == 0;
}

// Only accept a filename suffix that describes a subtitle. E.g. Show.S01E01
// must not pick up Show.S01E01.Part2 or Show.S01E010 in a multi-file torrent.
int languageRank(QString suffix, QLocale::Language preferred) {
    if (suffix.isEmpty())
        return 2;
    static const QRegularExpression tag(
        R"(^[. _-]([a-z]+)(?:[-_][a-z]{2})?(?:[. _-](?:forced|sdh|cc|hi))?$)");
    const auto match = tag.match(suffix.toLower());
    if (!match.hasMatch())
        return 0;
    const auto label = match.captured(1);
    if (label == "forced" || label == "sdh" || label == "cc")
        return 2;
    const auto language = QLocale::codeToLanguage(label);
    if (preferred != QLocale::AnyLanguage &&
        (preferred == language || label == QLocale::languageToString(preferred).toLower()))
        return 3;
    return language != QLocale::AnyLanguage ? 1 : 0;
}

bool hasSubtitleHandler(const QByteArray& data) {
    // ISO BMFF hdlr box: name, version/flags, pre-defined, handler type.
    for (qsizetype pos = data.indexOf("hdlr"); pos >= 0; pos = data.indexOf("hdlr", pos + 4)) {
        const auto handler = data.mid(pos + 12, 4);
        if (handler == "subt" || handler == "sbtl" || handler == "text" || handler == "clcp")
            return true;
    }
    return false;
}
} // namespace

bool validSubtitleFile(const QString& filePath) {
    if (filePath.isEmpty())
        return false;
    const QFileInfo info(QDir::fromNativeSeparators(filePath));
    const auto ext = info.suffix().toLower();
    if ((ext != "srt" && ext != "vtt" && ext != "ass" && ext != "ssa") || !localRegularFile(info) ||
        info.size() <= 0 || info.size() > 8 * 1024 * 1024)
        return false;
    QFile file(info.filePath());
    if (!file.open(QIODevice::ReadOnly))
        return false;
    // Empty or sparse torrent files can have their full nominal size before download.
    QTextStream input(&file);
    const auto sample = input.read(64 * 1024);
    if (sample.contains(QChar::Null))
        return false;
    if (ext == "ass" || ext == "ssa")
        return sample.contains("[Events]", Qt::CaseInsensitive) &&
               sample.contains("Dialogue:", Qt::CaseInsensitive);
    static const QRegularExpression cue(
        R"((?:^|\n)[ \t]*(?:\d{1,3}:)?\d\d:\d\d[.,]\d{1,3}[ \t]*-->[ \t]*(?:\d{1,3}:)?\d\d:\d\d[.,]\d{1,3})");
    return cue.match(sample).hasMatch();
}

QString localSubtitlePath(const QString& videoPath, const QString& language) {
    const QFileInfo media(QDir::fromNativeSeparators(videoPath));
    const auto stem = media.completeBaseName();
    if (stem.isEmpty() || !localFilePath(media.filePath()))
        return {};
    const auto preferred = QLocale::codeToLanguage(language.section('-', 0, 0).toLower());
    int bestRank = 0;
    QString best;
    for (const auto& subdir : {"", "Subs", "Subtitles"}) {
        const QDir dir(media.dir().filePath(subdir));
        const QFileInfo folder(dir.absolutePath());
        if (!folder.isDir() ||
            folder.canonicalFilePath().compare(folder.absoluteFilePath(), Qt::CaseInsensitive))
            continue;
        const auto entries = dir.entryInfoList({"*.srt", "*.ass", "*.ssa", "*.vtt"},
                                               QDir::Files | QDir::NoSymLinks, QDir::Name);
        for (const auto& entry : entries) {
            const auto name = entry.completeBaseName();
            if (!name.startsWith(stem, Qt::CaseInsensitive))
                continue;
            const int rank = languageRank(name.mid(stem.size()), preferred);
            if (rank > bestRank && validSubtitleFile(entry.absoluteFilePath())) {
                best = entry.absoluteFilePath();
                if (rank == 3)
                    return best;
                bestRank = rank;
            }
        }
    }
    return best;
}

bool hasEmbeddedSubtitle(const QString& videoPath) {
    if (videoPath.isEmpty())
        return false;
    const QFileInfo media(QDir::fromNativeSeparators(videoPath));
    QFile file(media.filePath());
    if (!localRegularFile(media) || !file.open(QIODevice::ReadOnly))
        return false;
    // This is a bounded preflight on a possibly incomplete local cache. Do not
    // seek through the stream or request additional pieces just to check tracks.
    constexpr qint64 window = 256 * 1024;
    const auto header = file.read(window);
    if (header.startsWith("\x1a\x45\xdf\xa3")) {
        // Matroska/WebM CodecID (0x86), one-byte size, subtitle codec S_*.
        for (qsizetype pos = header.indexOf("S_", 2); pos >= 0;
             pos = header.indexOf("S_", pos + 2)) {
            if (quint8(header[pos - 2]) == 0x86 && (quint8(header[pos - 1]) & 0x80))
                return true;
        }
        return false;
    }
    if (header.mid(4, 4) != "ftyp")
        return false;
    // MP4's moov metadata may follow the video frames.
    return hasSubtitleHandler(header) || (file.size() > window && file.seek(file.size() - window) &&
                                          hasSubtitleHandler(file.read(window)));
}

bool hasSubtitleTrack(const QJsonObject& vlcStatus) {
    const auto categories = vlcStatus.value("information").toObject().value("category").toObject();
    for (auto it = categories.begin(); it != categories.end(); ++it) {
        if (it.key() == "meta")
            continue;
        const auto stream = it.value().toObject();
        const auto type = stream.value("Type").toString();
        if (type.compare("Subtitle", Qt::CaseInsensitive) == 0 ||
            type.compare("Subtitles", Qt::CaseInsensitive) == 0)
            return true;
    }
    return false;
}
} // namespace bitfly
