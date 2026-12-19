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
    void resetResults();
    bool busy() const;
    QString status() const;

  signals:
    void ready(QString id, QByteArray jpeg);
    void statusChanged();

  private:
    struct Job {
        PosterQuery query;
        QSet<QString> ids;
        bool retried = false;
        QUrl retryImage;
    };
    void next();
    void fetch(const QUrl& url, bool image);
    void finish(const QByteArray& jpeg = {}, bool error = false);
    void abort();
    QNetworkAccessManager& m_network;
    QNetworkReply* m_reply = nullptr;
    QList<Job> m_pending;
    Job m_active;
    QSet<QString> m_checked;
    int m_matched = 0, m_missing = 0, m_failed = 0;
    QTimer m_delay;
    QThreadPool m_decoder;
    bool m_decoding = false;
};
} // namespace bitfly
