#include "SubtitleService.h"
#include "PosterService.h"
#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QUrlQuery>
#include <algorithm>

namespace bitfly {
namespace {
constexpr int MaxSubtitle = 2 * 1024 * 1024;
constexpr int MaxLookup = 256 * 1024;
const QString Api = "https://api.thesubtitledb.org";

struct Episode {
    int season = -1, number = -1;
    bool operator==(const Episode&) const = default;
};

Episode episode(QString name) {
    static const QRegularExpression marker(
        R"(\b(?:(?:s(?:eason)?\s*(\d{1,2})\s*e(?:p(?:isode)?)?\s*)|(\d{1,2})x)(\d{1,3})\b)",
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression separators("[._-]");
    const auto match = marker.match(name.replace(separators, " "));
    if (!match.hasMatch())
        return {};
    return {match.captured(match.capturedStart(1) >= 0 ? 1 : 2).toInt(), match.captured(3).toInt()};
}

QString key(QString text) {
    static const QRegularExpression punctuation(R"([^\p{L}\p{N}])");
    return text.normalized(QString::NormalizationForm_D).remove(punctuation).toCaseFolded();
}

// https://github.com/thesubtitledb/subtitledb-integrations (byTitle, fetchSubtitleText).
// TheSubtitleDB's by-title lookup returns one nearest title. Reject near misses and
// remakes before ranking the matching releases. Never send release tags to the service.
QVariantList matches(const QByteArray& data, const QString& media, const QString& language) {
    const auto info = posterQuery(media);
    const auto part = episode(media);
    const auto root = QJsonDocument::fromJson(data).object();
    const auto title = root["title"].toObject();
    const auto year = title["year"].toInt();
    const bool series = part.number >= 0;
    const auto titleKey = key(info.title);
    if (title["media_type"].toString() != (series ? "tv" : "movie") ||
        key(title["name"].toString()) != titleKey ||
        (info.year && (series ? year > info.year : year != info.year)))
        return {};
    const auto items = root["subtitles"].toObject()["items"].toArray();
    if (items.size() > 50)
        return {};
    const QString local = key(media);
    QList<std::pair<int, QVariantMap>> ranked;
    QSet<qint64> seen;
    for (const auto& item : items) {
        const auto row = item.toObject();
        const auto id = row["id"].toInteger();
        const int cues = row["cues"].toInt();
        if (id <= 0 || seen.contains(id) || row["language"].toString() != language ||
            row["format"].toString() != "srt" || row["bytes"].toInt() > MaxSubtitle || cues < 1 ||
            row["download_url"].toString() != Api + "/get/" + QString::number(id))
            continue;
        auto name = row["release_name"].toString().left(180).simplified();
        static const QRegularExpression unsafe(R"([<>\p{C}])");
        name.remove(unsafe);
        if (name.isEmpty())
            name = info.title + " #" + QString::number(id);
        const auto releasePart = episode(name);
        if (releasePart.number >= 0 && releasePart != part)
            continue;
        const bool ai = row["ai_transcribed"].toBool() || !row["ai"].toString().isEmpty();
        const bool hi = row["hearing_impaired"].toBool();
        const QString release = key(name);
        int score = (ai ? 0 : 4) + (hi ? 0 : 1);
        if (release.size() > titleKey.size() && local.startsWith(release))
            score += 20;
        for (const auto* tag : {"bluray", "webdl", "webrip", "hdtv", "dvdrip", "remux", "extended",
                                "directorscut", "2160p", "1080p", "720p"})
            if (local.contains(tag) && release.contains(tag))
                score += 3;
        seen.insert(id);
        ranked.append({score,
                       {{"id", id},
                        {"name", name},
                        {"language", language},
                        {"cues", cues},
                        {"hearingImpaired", hi},
                        {"ai", ai}}});
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) {
        return a.first != b.first ? a.first > b.first
                                  : a.second.value("cues").toInt() > b.second.value("cues").toInt();
    });
    QVariantList result;
    for (const auto& pair : ranked)
        result.append(pair.second);
    return result;
}

// Require text SRT, including an actual timed cue and payload. Neither archives nor
// provider-suggested filenames are passed to the player.
bool validSrt(const QByteArray& bytes) {
    if (bytes.isEmpty() || bytes.size() > MaxSubtitle || !bytes.isValidUtf8() ||
        bytes.contains('\0'))
        return false;
    static const QRegularExpression firstCue(
        R"(\A\s*(?:\d{1,8}[ \t]*\r?\n)?[ \t]*\d{1,2}:[0-5]\d:[0-5]\d[,.]\d{3}[ \t]*-->)"
        R"([ \t]*\d{1,2}:[0-5]\d:[0-5]\d[,.]\d{3}[ \t]*\r?\n[ \t]*\S)");
    return firstCue.match(QString::fromUtf8(bytes.first(qMin<qsizetype>(bytes.size(), 4096))))
        .hasMatch();
}

bool cacheFile(const QFileInfo& file) {
    static const QRegularExpression pattern(R"(\Atsdb-[0-9a-f]{64}-[1-9]\d{0,18}\.srt\z)");
    return !file.isSymLink() && pattern.match(file.fileName()).hasMatch();
}

bool cacheDirectory(const QString& path) {
    const QFileInfo folder(path);
    return !path.isEmpty() && folder.isDir() && !folder.isSymLink() &&
           folder.canonicalFilePath().compare(folder.absoluteFilePath(), Qt::CaseInsensitive) == 0;
}

void trimCache(const QDir& directory, const QString& keep) {
    auto files =
        directory.entryInfoList({"tsdb-*.srt"}, QDir::Files | QDir::NoSymLinks, QDir::Time);
    int entries = 1;
    qint64 size = QFileInfo(directory.filePath(keep)).size();
    for (const auto& file : files) {
        if (file.fileName() == keep || !cacheFile(file))
            continue;
        size += file.size();
        if (++entries > 64 || size > 32 * 1024 * 1024)
            QFile::remove(file.absoluteFilePath());
    }
}
} // namespace

SubtitleService::SubtitleService(QNetworkAccessManager& network, const QString& cacheDirectory,
                                 QObject* parent)
    : QObject(parent), m_network(network), m_directory(cacheDirectory) {
    m_deadline.setSingleShot(true);
    connect(&m_deadline, &QTimer::timeout, this, [this] {
        abort();
        finish("Subtitle request timed out. Try again.");
    });
}

SubtitleService::~SubtitleService() {
    abort();
}

bool SubtitleService::busy() const {
    return !m_reply.isNull();
}

void SubtitleService::abort() {
    m_deadline.stop();
    if (m_reply) {
        auto* reply = m_reply.data();
        m_reply.clear();
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
}

void SubtitleService::cancel() {
    abort();
    m_results.clear();
    m_media.clear();
    m_prefix.clear();
    finish({});
}

void SubtitleService::finish(QString message, const QString& path) {
    m_deadline.stop();
    m_message = std::move(message);
    if (!path.isEmpty())
        emit ready(path);
    emit changed();
}

void SubtitleService::search(QString mediaName, QString language, bool autoDownload) {
    abort();
    m_results.clear();
    m_selected = 0;
    m_automatic = autoDownload;
    m_media = std::move(mediaName);
    m_language = language.toLower();
    const auto info = posterQuery(m_media);
    static const QRegularExpression code(R"(\A[a-z]{2}\z)");
    if (info.title.isEmpty() || !code.match(m_language).hasMatch())
        return finish("Choose a video with a recognizable title and a subtitle language.");
    const auto part = episode(m_media);
    if (info.series && part.number < 0)
        return finish("Choose a single episode with a season and episode number.");

    const auto hash = QCryptographicHash::hash(m_media.toUtf8() + '\0' + m_language.toUtf8(),
                                               QCryptographicHash::Sha256);
    m_prefix = "tsdb-" + QString::fromLatin1(hash.toHex()) + "-";
    if (m_automatic && cached())
        return;
    QString path = "/v1/by-title";
    if (part.number >= 0)
        path += QString("/season/%1/episode/%2").arg(part.season).arg(part.number);
    QUrl url(Api + path);
    url.setQuery(QUrlQuery{{"q", info.title},
                           {"lang", m_language},
                           {"format", "srt"},
                           {"limit", "50"},
                           {"client", "BitFly"}});
    m_message = "Looking for subtitles…";
    m_deadline.start(20000);
    fetch(url);
    emit changed();
}

bool SubtitleService::cached() {
    if (!cacheDirectory(m_directory))
        return false;
    const auto pattern =
        m_prefix + (m_selected ? QString::number(m_selected) : QString("*")) + ".srt";
    const auto files =
        QDir(m_directory).entryInfoList({pattern}, QDir::Files | QDir::NoSymLinks, QDir::Time);
    if (files.isEmpty() || !cacheFile(files.first()))
        return false;
    QFile file(files.first().absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly) || !validSrt(file.read(MaxSubtitle + 1)))
        return false;
    finish("Using saved subtitles", file.fileName());
    return true;
}

void SubtitleService::download(int index) {
    if (busy() || index < 0 || index >= m_results.size())
        return;
    m_selected = m_results.at(index).toMap().value("id").toLongLong();
    if (cached())
        return;
    m_message = "Downloading subtitles…";
    if (!m_deadline.isActive())
        m_deadline.start(20000);
    fetch(QUrl(Api + "/get/" + QString::number(m_selected) + "?client=BitFly"));
    emit changed();
}

void SubtitleService::fetch(QUrl url, bool redirected) {
    const auto limit = m_selected ? MaxSubtitle : MaxLookup;
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    request.setRawHeader("Accept",
                         m_selected ? "application/x-subrip, text/plain" : "application/json");
    auto* reply = m_network.get(request);
    m_reply = reply;
    reply->setReadBufferSize(limit + 1);
    connect(reply, &QNetworkReply::readyRead, this, [this, reply, limit] {
        if (reply->bytesAvailable() > limit) {
            abort();
            finish("The subtitle response was too large.");
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, limit, redirected] {
        m_reply.clear();
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 404)
            return finish("No matching subtitles found.");
        if (status == 429)
            return finish("TheSubtitleDB is busy. Try again later.");
        if (reply->error() != QNetworkReply::NoError || reply->bytesAvailable() > limit)
            return finish("Couldn’t reach TheSubtitleDB. Try again.");
        if (m_selected && !redirected && status >= 300 && status < 400) {
            const auto target =
                reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
            static const QRegularExpression files(
                R"(\Ahttps://files\.thesubtitledb\.org/get/[A-Za-z0-9_-]{1,128}\z)");
            if (files.match(target.toString(QUrl::FullyEncoded)).hasMatch())
                return fetch(target, true);
            return finish("The subtitle download link was refused.");
        }
        if (status != 200)
            return finish("TheSubtitleDB is unavailable. Try again.");
        receive(reply->read(limit + 1));
    });
}

void SubtitleService::receive(const QByteArray& data) {
    if (!m_selected) {
        m_results = matches(data, m_media, m_language);
        if (m_results.isEmpty())
            return finish("No matching subtitles found.");
        if (m_automatic)
            return download(0);
        return finish(m_results.size() == 1 ? "1 subtitle found"
                                            : QString("%1 subtitles found").arg(m_results.size()));
    }
    if (!validSrt(data))
        return finish("Invalid SRT subtitle. Try a different match.");
    QDir directory(m_directory);
    const QString name = m_prefix + QString::number(m_selected) + ".srt";
    QSaveFile file(directory.absoluteFilePath(name));
    if (m_directory.isEmpty() || !directory.mkpath(".") || !cacheDirectory(m_directory) ||
        QFileInfo(file.fileName()).isSymLink() || !file.open(QIODevice::WriteOnly) ||
        file.write(data) != data.size() || !file.commit())
        return finish("Couldn’t save subtitles. Check disk space and permissions.");
    trimCache(directory, name);
    finish("Subtitles downloaded", file.fileName());
}
} // namespace bitfly
