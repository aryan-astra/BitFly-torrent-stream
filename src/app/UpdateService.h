#pragma once
#include <QObject>
#include <QTimer>
#include <memory>

namespace bitfly {
class VelopackUpdate;
struct UpdatePackage {
    QString id, version, type, fileName;
    QByteArray sha256;
    quint64 size = 0;

    bool validFor(const QString& currentVersion, const QString& channel, bool delta) const;
    bool verified(const QString& path) const;
};

class UpdateService final : public QObject {
    Q_OBJECT
  public:
    static void initialize();
    explicit UpdateService(QString currentVersion, QObject* parent = nullptr,
                           bool diagnostic = false);
    void check();
    void download();
    bool applyAndRestart();
    QString mode() const {
        return m_mode;
    }
    bool busy() const {
        return m_busy;
    }
    bool ready() const {
        return m_ready;
    }
    QString message() const {
        return m_message;
    }
    QString availableVersion() const {
        return m_version;
    }
    double progress() const;

  signals:
    void changed();

  private:
    void start(bool download);
    std::shared_ptr<VelopackUpdate> m_updates;
    QTimer m_progressTimer;
    QString m_mode, m_message, m_version;
    bool m_busy = false, m_ready = false;
};
} // namespace bitfly
