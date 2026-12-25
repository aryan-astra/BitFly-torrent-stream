#pragma once

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <algorithm>

class SubtitleReply final : public QNetworkReply {
  public:
    SubtitleReply(const QNetworkRequest& request, QObject* parent) : QNetworkReply(parent) {
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, 200);
        m_bytes =
            url().path() == "/get/123"
                ? QByteArray("1\n00:00:00,000 --> 00:00:02,000\nHello\n")
                : QByteArray(
                      R"({"title":{"name":"Dune","media_type":"movie","year":2021},)"
                      R"("subtitles":{"items":[{"id":123,"language":"en","format":"srt",)"
                      R"("cues":1,"release_name":"Dune","download_url":"https://api.thesubtitledb.org/get/123"}]}})");
        open(QIODevice::ReadOnly);
        QTimer::singleShot(0, this, [this] {
            setFinished(true);
            emit readyRead();
            emit finished();
        });
    }
    void abort() override {}
    qint64 bytesAvailable() const override {
        return m_bytes.size() + QNetworkReply::bytesAvailable();
    }
    qint64 readData(char* data, qint64 length) override {
        const auto n = qMin<qint64>(length, m_bytes.size());
        std::copy_n(m_bytes.constData(), n, data);
        m_bytes.remove(0, n);
        return n ? n : -1;
    }

  private:
    QByteArray m_bytes;
};

class OfflineSubtitles final : public QNetworkAccessManager {
  public:
    QList<QUrl> requests;
    QNetworkReply* createRequest(Operation, const QNetworkRequest& request, QIODevice*) override {
        requests.append(request.url());
        return new SubtitleReply(request, this);
    }
};

class OfflinePosters final : public QNetworkAccessManager {
  public:
    QList<QUrl> requests;
    QNetworkReply* createRequest(Operation, const QNetworkRequest& request, QIODevice*) override {
        requests.append(request.url());
        return QNetworkAccessManager::createRequest(
            GetOperation, QNetworkRequest(QUrl("data:application/json,%7B%7D")), nullptr);
    }
};
