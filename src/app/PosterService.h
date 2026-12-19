#pragma once

#include <QNetworkAccessManager>
#include <QSet>
#include <QThreadPool>
#include <QTimer>

namespace bitfly {
struct PosterQuery {
    QString title;
    int year = 0;
    bool series = false;
    bool operator==(const PosterQuery&) const = default;
};

// Only this cleaned title crosses the network. Match the year and episode markers locally.
PosterQuery posterQuery(QString name);
QUrl matchPoster(const PosterQuery& query, const QByteArray& json);

class PosterService final : public QObject {
    Q_OBJECT
  public:
    explicit PosterService(QNetworkAccessManager& network, QObject* parent = nullptr);
    ~PosterService() override;
    void enqueue(const QString& id, const PosterQuery& query);
    void cancel(const QString& id);
    void clear();

  signals:
    void ready(QString id, QByteArray jpeg);

  private:
    struct Job {
        PosterQuery query;
        QSet<QString> ids;
    };
    void next();
    void fetch(const QUrl& url, bool image);
    void finish(const QByteArray& jpeg = {});
    void abort();
    QNetworkAccessManager& m_network;
    QNetworkReply* m_reply = nullptr;
    QList<Job> m_pending;
    Job m_active;
    QTimer m_delay;
    QThreadPool m_decoder;
    bool m_decoding = false;
};
} // namespace bitfly
