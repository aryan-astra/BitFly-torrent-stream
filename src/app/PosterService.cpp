#include "PosterService.h"
#include <QBuffer>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrlQuery>

namespace bitfly {
namespace {
QString words(QString title) {
    static const QRegularExpression punctuation(R"([^\p{L}\p{M}\p{N}]+)");
    return title.normalized(QString::NormalizationForm_C)
        .remove('\'')
        .remove(QChar(0x2019))
        .replace(punctuation, " ")
        .simplified();
}

QByteArray scaledPoster(QByteArray bytes) {
    QBuffer input(&bytes);
    input.open(QIODevice::ReadOnly);
    QImageReader reader(&input, "jpeg");
    reader.setAutoDetectImageFormat(false);
    const auto size = reader.size();
    if (size.width() < 160 || size.height() <= size.width() || size.height() > 8192 ||
        qint64(size.width()) * size.height() > 24000000)
        return {};
    if (size.width() > 720 || size.height() > 1080)
        reader.setScaledSize(size.scaled(720, 1080, Qt::KeepAspectRatio));
    const auto image = reader.read();
    QBuffer output;
    if (image.isNull() || !output.open(QIODevice::WriteOnly) || !image.save(&output, "JPEG", 90))
        return {};
    return output.data();
}
} // namespace

PosterQuery posterQuery(QString name) {
    using Re = QRegularExpression;
    // Refuse paths, URLs, identifiers, placeholders and non-video files, even if embedded
    // in an otherwise plausible media title. Never fall back to a magnet or a local path.
    static const Re unsafe(
        R"([/\\@%=#?|\p{C}]|[a-z0-9]{28,}|\b(?:magnet|btih|btmh|https?|www|urn|tracker)\b|)"
        R"(\.(?:com|net|org|io|xyz|torrent|zip|rar|exe|iso|pdf|mp3|flac)\b|fetching metadata|)"
        R"(\b(?:tt\d{7,10}|[a-f0-9]{8}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{12})\b)",
        Re::CaseInsensitiveOption);
    if (name.isEmpty() || name.size() > 512 || name.contains(unsafe))
        return {};
    static const Re group(R"(^(?:\s*\[[^\]]+\]\s*)+)");
    static const Re bracket(R"(\[[^\]]*\])");
    static const Re episode(
        R"(\b(?:s\d{1,2}(?:e\d{1,3})*|season\s*\d+|episode\s*\d+|\d{1,2}x\d{1,3}|complete series)\b)",
        Re::CaseInsensitiveOption);
    static const Re year(R"(\b(?:19|20)\d{2}\b)");
    static const Re release(
        R"(\b(?:(?:480|576|720|1080|1440|2160|4320)[pi]|[48]k|uhd|hdr10?|blu\s*ray|b[dr]rip|)"
        R"(web\s*(?:dl|rip)|dvd(?:rip)?|hdtv|remux|x26[45]|h\s*26[45]|hevc|av1|aac|dts|)"
        R"(mkv|avi|mp4|mov|webm|m4v|m2ts|wmv|mpg|mpeg|ts)\b)",
        Re::CaseInsensitiveOption);
    name = name.remove(group).trimmed();
    const auto title = words(name);
    const auto season = episode.match(title);
    const auto date = year.match(title, 1); // Keep numeric titles like "1917 (2019)".
    auto end = title.size();
    for (const auto& match : {season, date, release.match(title)})
        if (match.hasMatch())
            end = qMin(end, match.capturedStart());
    // Strip trailing bracketed release groups, preserving bracketed years as match hints.
    const auto suffix = bracket.match(name);
    if (suffix.hasMatch())
        end = qMin(end, words(name.left(suffix.capturedStart())).size());
    const auto clean = title.left(end).trimmed();
    if (clean.isEmpty() || clean.size() > 100)
        return {};
    return {clean, date.captured().toInt(), season.hasMatch()};
}

QUrl matchPoster(const PosterQuery& query, const QByteArray& json) {
    // https://freeapi.pro/movies — only accept the image CDN's narrow poster path.
    // Ignore all provider playback URLs, redirects and other metadata.
    static const QRegularExpression image(
        R"(\Ahttps://m\.media-amazon\.com/images/M/[A-Za-z0-9_@.-]{1,512}\.jpg\z)");
    const auto doc = QJsonDocument::fromJson(json).object();
    if (query.title.isEmpty() || !doc.value("success").toBool())
        return {};
    const auto results = doc.value("results").toArray();
    for (const auto& item : results) {
        const auto row = item.toObject();
        const auto type = row.value("type").toString();
        const bool series =
            type == "TV Series" || type == "Mini Series" || type == "TV Mini Series";
        if ((!series && (query.series || type != "Movie")) ||
            (query.year && row.value("year").toVariant().toInt() != query.year) ||
            words(row.value("title").toString()).compare(query.title, Qt::CaseInsensitive) != 0)
            continue;
        const auto poster = row.value("poster").toString();
        if (image.match(poster).hasMatch())
            return QUrl(poster, QUrl::StrictMode);
    }
    return {};
}

PosterService::PosterService(QNetworkAccessManager& network, QObject* parent)
    : QObject(parent), m_network(network) {
    m_delay.setSingleShot(true);
    connect(&m_delay, &QTimer::timeout, this, &PosterService::next);
}

PosterService::~PosterService() {
    clear();
    m_decoder.waitForDone();
}

void PosterService::enqueue(const QString& id, const PosterQuery& query) {
    if (id.isEmpty() || query.title.isEmpty())
        return;
    if (m_active.query == query && !m_active.ids.isEmpty()) {
        m_active.ids.insert(id);
        return;
    }
    for (auto& job : m_pending) {
        if (job.query == query) {
            job.ids.insert(id);
            return;
        }
    }
    if (m_pending.size() < 512)
        m_pending.append(Job{query, {id}});
    next();
}

void PosterService::next() {
    if (m_reply || m_decoding || m_delay.isActive() || m_pending.isEmpty())
        return;
    m_active = m_pending.takeFirst();
    QUrl url("https://freeapi.pro/api/msearch");
    url.setQuery(QUrlQuery{{"q", m_active.query.title}});
    fetch(url, false);
}

void PosterService::fetch(const QUrl& url, bool image) {
    const int limit = image ? 8 * 1024 * 1024 : 256 * 1024;
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    request.setRawHeader("Accept", image ? "image/jpeg" : "application/json");
    auto* reply = m_reply = m_network.get(request);
    reply->setReadBufferSize(limit + 1);
    QTimer::singleShot(15000, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::readyRead, this, [reply, limit] {
        if (reply->bytesAvailable() > limit)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, limit, image] {
        m_reply = nullptr;
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 429)
            m_delay.start(60000);
        if (status != 200 || reply->error() != QNetworkReply::NoError ||
            reply->bytesAvailable() > limit) {
            finish();
            return;
        }
        auto data = reply->readAll();
        if (!image) {
            const auto poster = matchPoster(m_active.query, data);
            if (poster.isEmpty())
                finish();
            else
                fetch(poster, true);
            return;
        }
        m_decoding = true;
        m_decoder.start([this, data = std::move(data)] {
            const auto jpeg = scaledPoster(data);
            QMetaObject::invokeMethod(this, [this, jpeg] {
                m_decoding = false;
                finish(jpeg);
            });
        });
    });
}

void PosterService::finish(const QByteArray& jpeg) {
    if (!m_delay.isActive())
        m_delay.start(800);
    const auto ids = m_active.ids;
    m_active = {};
    if (!jpeg.isEmpty())
        for (const auto& id : ids)
            emit ready(id, jpeg);
}

void PosterService::abort() {
    m_active = {};
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
}

void PosterService::cancel(const QString& id) {
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        it->ids.remove(id);
        if (it->ids.isEmpty())
            it = m_pending.erase(it);
        else
            ++it;
    }
    if (m_active.ids.remove(id) && m_active.ids.isEmpty()) {
        abort();
        next();
    }
}

void PosterService::clear() {
    m_pending.clear();
    m_delay.stop();
    abort();
}
} // namespace bitfly
