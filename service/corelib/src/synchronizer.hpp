#pragma once

#include "cloud/clouddestination.hpp"
#include "cloud/icloudgate.hpp"
#include "foldermanager.hpp"
#include "patch/patchbackend.hpp"
#include "patchstorage.hpp"
#include "settings.hpp"
#include "uigate/foldermanagementgrpc.hpp"
#include "uigate/iuigateprovider.hpp"
#include "utils/corralheader.hpp"
#include "utils/uvutils.hpp"
#include "watchers/timerwatcher.hpp"

#include <functional>

namespace synqueen {

class Synchronizer : public IUiGateProvider {
public:
  Synchronizer(uv_loop_t &loop, const Settings &settings,
               std::function<void(const Settings &)> saveSettingsFunc);
  ~Synchronizer();

  corral::Task<void> run(corral::TaskStarted<> started = {});
  void shutdown();

  void checkAllLocal();
  void checkAllRemotes();

  // IUiGateProvider interface
  virtual IUiGateProvider::ListFolders listFolders() const override;
  virtual corral::Task<void> addFolder(std::filesystem::path path) override;
  virtual corral::Task<void> removeFolder(std::filesystem::path path) override;

  virtual corral::Task<void> connectCloud(cloud::CloudType type) override;
  virtual corral::Task<void> discardCloud() override;
  virtual corral::Task<ExistentSubfolders> checkCloudUsed() override;
  virtual corral::Task<bool>
  tryUseExistentFolder(std::optional<utils::SecureString> password,
                       std::filesystem::path cloudPath) override;
  virtual corral::Task<void>
  setupCloudFolder(std::optional<utils::SecureString> password,
                   std::filesystem::path cloudPath) override;
  virtual corral::Task<void>
  stageCloudForFolder(std::filesystem::path path) override;

private:
  struct FolderStruct {
    std::filesystem::path path;
    PatchStoragePtr patchStorage;
    FolderManagerPtr folderManager;
    std::list<cloud::CloudDestinationPtr> cloudDestinations;
  };

  void saveSettings();
  // These two functions are called from `run` after the nursery has been
  // started
  void initAsync(corral::Nursery &nursery);
  void loadFoldersAsync(corral::Nursery &nursery);
  uv_async_t *createAsyncEvent(uv_loop_t &loop, uv_async_cb callback);

  synqueen::cloud::CloudDestinationConfigPtr
  makeCloudDestinationConfig(cloud::CloudType type);
  corral::Task<void> tearDownTempCloud();

  FolderStruct &folderByPath(const std::filesystem::path &path);
  static std::filesystem::path getFolderDataPath(const std::string &folderId);
  static std::filesystem::path normalizePath(const std::filesystem::path &path);

private:
  Settings settings;
  std::function<void(const Settings &)> saveSettingsFunc;
  uv_loop_t &loop;
  std::unique_ptr<patch::PatchBackend> patchBackend;
  std::list<FolderStruct> folders;
  // We have one timer watcher for all folders
  std::unique_ptr<TimerWatcher> timerWatcher;
  std::unique_ptr<FolderManagementGrpc> folderManagementGrpc;

  std::unique_ptr<cloud::ICloudGate> cloudGate;

  SharedAsyncPtr checkLocalEvent;
  SharedAsyncPtr checkRemoteEvent;

  corral::Nursery *nursery = nullptr;

  // The config is being configured from UI
  synqueen::cloud::CloudDestinationConfigPtr tempCloudDestinationConfig;
};

} // namespace synqueen
