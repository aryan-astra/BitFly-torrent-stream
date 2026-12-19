#pragma once
#include "UpdateService.h"
#include <Velopack.h>
#include <atomic>

namespace bitfly {
// The service owns one manager per installation and serializes its operations.
class VelopackUpdate final {
  public:
    static std::shared_ptr<VelopackUpdate> installed(const QString& currentVersion);
    VelopackUpdate(QString root, QString currentVersion);
    bool open(vpkc_update_source_t* source, vpkc_locator_config_t* locator = nullptr);
    void check();
    void download();
    bool applyAndRestart();

    std::atomic<int> percent = 0;
    QString version, message;
    bool ready = false;

  private:
    std::unique_ptr<vpkc_update_manager_t, decltype(&vpkc_free_update_manager)> m_manager{
        nullptr, vpkc_free_update_manager};
    std::unique_ptr<vpkc_update_info_t, decltype(&vpkc_free_update_info)> m_update{
        nullptr, vpkc_free_update_info};
    QString m_root, m_currentVersion;
    bool validDeltaChain() const;
    bool recordReconstruction();
    QString packagePath() const;
    UpdatePackage m_package, m_rebuilt;
    QByteArray m_rebuiltFrom;
    QByteArray m_updaterDigest;
};
} // namespace bitfly
