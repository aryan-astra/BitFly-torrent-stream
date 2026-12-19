#include "PosterService.h"
#include <QBuffer>
#include <QImageReader>
#include <QImageWriter>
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

QString comparisonKey(QString text) {
    // Dotted initials, hyphens, apostrophes and accents are common catalog variations.
    static const QRegularExpression accents(R"([\x{0300}-\x{036f}])");
    return words(text)
        .normalized(QString::NormalizationForm_D)
        .remove(accents)
        .remove(' ')
        .toCaseFolded();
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
    if (image.isNull() || !output.open(QIODevice::WriteOnly))
        return {};
    QImageWriter writer(&output, "jpeg");
    writer.setQuality(90);
    writer.setOptimizedWrite(true);
    if (!writer.write(image))
        return {};
    return output.data();
}
} // namespace

PosterQuery posterQuery(QString name) {
    using Re = QRegularExpression;
    if (name.isEmpty() || name.size() > 512)
        return {};
    // Drop scene tags before checking the actual title. Never extract a title from a URL,
    // local path, magnet, or query string, even if it includes a plausible display name.
    static const Re path(R"([/\\@%=#?|\p{C}]|\b(?:magnet|btih|btmh|https?|urn)\b)",
                         Re::CaseInsensitiveOption);
    if (name.contains(path))
        return {};
    static const Re prefix(R"(^(?:\s*(?:\[[^\]]+\]|www\.[a-z0-9.-]+(?:\s*[-–—:])?)\s*)+)",
                           Re::CaseInsensitiveOption);
    static const Re tags(R"(\[[^\]]*\])");
    name = name.remove(prefix).trimmed();
    const auto suffix = tags.match(name);
    const auto candidate = suffix.hasMatch() ? name.left(suffix.capturedStart()) : name;
    static const Re unsafe(
        R"([a-z0-9]{28,}|\b(?:www|tracker)\b|)"
        R"(\.(?:com|net|org|io|xyz|torrent|zip|rar|exe|iso|pdf|mp3|flac|docx?|xlsx?|txt)\b|fetching metadata|)"
        R"(\b(?:tt\d{7,10}|[a-f0-9]{8}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{12})\b)",
        Re::CaseInsensitiveOption);
    if (candidate.isEmpty() || candidate.contains(unsafe))
        return {};
    static const Re episode(
        R"(\b(?:s\s*\d{1,2}(?:e\d{1,3})*|seasons?\s*\d+|(?:episode|ep)\s*\d{1,3}|e\d{1,3}|)"
        R"(\d{1,2}x\d{1,3}|complete (?:series|seasons?)|all seasons)\b)",
        Re::CaseInsensitiveOption);
    static const Re year(R"(\b(?:19|20)\d{2}\b)");
    static const Re release(
        R"(\b(?:(?:480|576|720|1080|1440|2160|4320)[pi]|[48]k|uhd|hdr(?:10)?|blu\s*ray|b[dr]rip|)"
        R"(web\s*(?:dl|rip)|dvd(?:rip)?|hdtv|remux|x26[45]|h\s*26[45]|hevc|av1|aac|dts|)"
        R"(multi\s*audios?|dual\s*audio|uncut|extended cut|directors cut|remastered|imax|)"
        R"(mkv|avi|mp4|mov|webm|m4v|m2ts|wmv|mpg|mpeg|ts)\b)",
        Re::CaseInsensitiveOption);
    static const Re qualifiers(
        R"((?:\s+(?:hindi|english|tamil|telugu|kannada|malayalam|bengali|punjabi|japanese|kor|)"
        R"(korean|french|german|spanish|dubbed|esub|esubs|multi|amzn|nf|complete|uncensored))+$)",
        Re::CaseInsensitiveOption);
    static const Re placeholder(
        R"(^(?:untitled|unknown|movie|movies|series|season|video|videos|sample|trailer|download|torrent|disc \d+)$)",
        Re::CaseInsensitiveOption);
    const auto title = words(name);
    const auto season = episode.match(title);
    const auto date = year.match(title, 1); // Keep numeric titles like "1917 (2019)".
    auto end = title.size();
    for (const auto& match : {season, date, release.match(title)})
        if (match.hasMatch())
            end = qMin(end, match.capturedStart());
    // Strip trailing bracketed release groups, preserving bracketed years as match hints.
    if (suffix.hasMatch())
        end = qMin(end, words(candidate).size());
    const auto clean = title.left(end).trimmed().remove(qualifiers);
    if (clean.isEmpty() || clean.size() > 100 || clean.contains(placeholder))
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
    const auto title = comparisonKey(query.title);
    QUrl best;
    int bestScore = 0;
    for (const auto& item : results) {
        const auto row = item.toObject();
        const auto type = row.value("type").toString();
        const bool series =
            type == "TV Series" || type == "Mini Series" || type == "TV Mini Series";
        if (!series && (query.series || (type != "Movie" && type != "TV Movie")))
            continue;
        const int year = row.value("year").toVariant().toInt();
        const int lastYear = row.value("yearEnd").toVariant().toInt();
        // A season's release year may be later than the premiere. Prefer exact year matches,
        // and never silently substitute a different film or a later remake.
        const bool exactYear = !query.year || year == query.year;
        if (!exactYear &&
            (!query.series || !year || year > query.year || (lastYear && lastYear < query.year)))
            continue;
        const auto name = row.value("title").toString();
        const bool exact = comparisonKey(name) == title;
        if (!exact && !(query.series && title.size() >= 6 && name.contains(':') &&
                        comparisonKey(name.section(':', 0, 0)) == title))
            continue;
        const int score = (exact ? 4 : 1) + (exactYear ? 2 : 0);
        auto poster = row.value("poster").toString();
        if (score <= bestScore || !image.match(poster).hasMatch())
            continue;
        bestScore = score;
        // Ask the image service for the display width instead of downloading a print master.
        if (row.value("posterWidth").toInt() > 720 && poster.endsWith("._V1_.jpg"))
            poster.replace("._V1_.jpg", "._V1_UX720_.jpg");
        best = QUrl(poster, QUrl::StrictMode);
    }
    return best;
}

PosterService::PosterService(QNetworkAccessManager& network, QObject* parent)
    : QObject(parent), m_network(network) {
    m_delay.setSingleShot(true);
    connect(&m_delay, &QTimer::timeout, this, [this] {
        next();
        if (busy())
            emit statusChanged();
    });
}

PosterService::~PosterService() {
    blockSignals(true);
    clear();
    m_decoder.waitForDone();
}

bool PosterService::busy() const {
    return !m_active.ids.isEmpty() || !m_pending.isEmpty();
}

QString PosterService::status() const {
    if (busy()) {
        if (m_delay.remainingTime() > 5000)
            return "Poster service busy · retrying soon";
        const int done = m_matched + m_missing + m_failed;
        const auto total = done + m_pending.size() + int(!m_active.ids.isEmpty());
        return QString("Finding posters… %1 of %2").arg(done + 1).arg(total);
    }
    QStringList parts;
    if (m_matched)
        parts << QString("%1 matched").arg(m_matched);
    if (m_missing)
        parts << QString("%1 not found").arg(m_missing);
    if (m_failed)
        parts << QString("%1 unavailable · try again").arg(m_failed);
    return parts.isEmpty() ? QString("No titles to look up") : parts.join(" · ");
}

void PosterService::resetResults() {
    m_checked.clear();
    m_matched = m_missing = m_failed = 0;
    emit statusChanged();
}

void PosterService::enqueue(const QString& id, const PosterQuery& query) {
    if (id.isEmpty() || query.title.isEmpty() || m_checked.contains(id))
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
    m_pending.append(Job{query, {id}, false, {}});
    next();
    emit statusChanged();
}

void PosterService::next() {
    if (m_reply || m_decoding || m_delay.isActive() || m_pending.isEmpty())
        return;
    m_active = m_pending.takeFirst();
    if (!m_active.retryImage.isEmpty()) {
        fetch(m_active.retryImage, true);
        return;
    }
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
    connect(reply, &QNetworkReply::finished, this, [this, reply, limit, image, url] {
        m_reply = nullptr;
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool transient = !status || status == 408 || status == 429 || status >= 500 ||
                               reply->error() == QNetworkReply::OperationCanceledError;
        const bool renditionMissing =
            image && status == 404 && url.path().endsWith("._V1_UX720_.jpg");
        if (!m_active.retried && (transient || renditionMissing) &&
            reply->bytesAvailable() <= limit) {
            m_active.retried = true;
            if (image)
                m_active.retryImage =
                    renditionMissing ? QUrl(url.toString().replace("._V1_UX720_.jpg", "._V1_.jpg"))
                                     : url;
            m_pending.prepend(std::move(m_active));
            m_active = {};
            m_delay.start(status == 429 ? 60000 : 2000);
            emit statusChanged();
            return;
        }
        if (status != 200 || reply->error() != QNetworkReply::NoError ||
            reply->bytesAvailable() > limit) {
            if (status == 429 || (transient && !m_pending.isEmpty()))
                m_delay.start(status == 429 ? 60000 : 10000);
            finish({}, image || status != 404);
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
                finish(jpeg, jpeg.isEmpty());
            });
        });
    });
}

void PosterService::finish(const QByteArray& jpeg, bool error) {
    if (!m_delay.isActive())
        m_delay.start(800);
    const auto ids = m_active.ids;
    m_active = {};
    if (ids.isEmpty())
        return;
    m_checked.unite(ids);
    if (error)
        ++m_failed;
    else if (jpeg.isEmpty())
        ++m_missing;
    else
        ++m_matched;
    if (!jpeg.isEmpty())
        for (const auto& id : ids)
            emit ready(id, jpeg);
    emit statusChanged();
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
    m_checked.remove(id);
    const auto previous = m_pending.size();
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
        emit statusChanged();
    } else if (m_pending.size() != previous)
        emit statusChanged();
}

void PosterService::clear() {
    m_pending.clear();
    m_delay.stop();
    abort();
    resetResults();
}
} // namespace bitfly
