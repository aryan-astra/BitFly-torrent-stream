#pragma once

#include <QNetworkAccessManager>
#include <QPointer>
#include <QTimer>
#include <QVariantList>

namespace bitfly {
class SubtitleService final : public QObject {
    Q_OBJECT
  public:
    explicit SubtitleService(QNetworkAccessManager& network, const QString& cacheDirectory,
                             QObject* parent = nullptr);
    ~SubtitleService() override;

    // Call only after opt-in. mediaName is the display basename, never a path or URL.
    void search(QString mediaName, QString language, bool autoDownload);
    void download(int index);
    void cancel();
    bool busy() const;
    QString message() const {
        return m_message;
    }
    QVariantList results() const {
        return m_results;
    }

  signals:
    void changed();
    void ready(QString localPath);

  private:
    void abort();
    void finish(QString message, const QString& path = {});
    void fetch(QUrl url, bool redirected = false);
    void receive(const QByteArray& data);
    bool cached();

    QNetworkAccessManager& m_network;
    QPointer<QNetworkReply> m_reply;
    QTimer m_deadline;
    QString m_directory, m_prefix, m_message;
    QString m_media, m_language;
    QVariantList m_results;
    qint64 m_selected = 0;
    bool m_automatic = false;
};
} // namespace bitfly
