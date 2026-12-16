#include "synchronizer.hpp"

#include "cloud/localfoldergate.hpp"
#include "cloud/rclonecloudgate.hpp"
#include "patch/patchbackend.hpp"
#include "utils/corralheader.hpp"
#include "utils/exceptions.hpp"
#include "utils/logger.hpp"
#include "utils/uuid.hpp"

#include <filesystem>
#include <memory>

using namespace std;

namespace synqueen {

using namespace patch;
using namespace cloud;

Synchronizer::Synchronizer(
    uv_loop_t &loop, const Settings &settings,
    std::function<void(const Settings &)> saveSettingsFunc)
    : loop(loop), settings(settings), saveSettingsFunc(saveSettingsFunc),
      folderManagementGrpc(std::make_unique<FolderManagementGrpc>(*this)) {

  if (settings.useLocalCloud) {
    cloudGate = std::make_unique<LocalFolderGate>();
  } else {
    cloudGate = std::make_unique<RcloneCloudGate>(loop);
  }
}

Synchronizer::~Synchronizer() {
  // Make sure that corral does what is should
  assert(nursery == nullptr);
}

corral::Task<void> Synchronizer::run(corral::TaskStarted<> started) {
  checkLocalEvent = SharedAsyncPtr(
      createAsyncEvent(loop,
                       [](uv_async_t *handle) {
                         auto synchronizer =
                             reinterpret_cast<Synchronizer *>(handle->data);
                         synchronizer->checkAllLocal();
                       }),
      deleteHandle<uv_async_t>);
  checkRemoteEvent = SharedAsyncPtr(
      createAsyncEvent(loop,
                       [](uv_async_t *handle) {
                         auto synchronizer =
                             reinterpret_cast<Synchronizer *>(handle->data);
                         synchronizer->checkAllRemotes();
                       }),
      deleteHandle<uv_async_t>);
  timerWatcher =
      std::make_unique<TimerWatcher>(checkLocalEvent, checkRemoteEvent, loop);
  timerWatcher->startWatch();

  // The nursery will be cleared upon last task completion/cancellation
  CORRAL_WITH_NURSERY(n) {
    co_await n.start(corral::openNursery, std::ref(nursery));
    initAsync(*nursery);
    started(); // signal readiness
    co_return corral::join;
  };

  // We arrive here after all corral tasks have completed or cancelled

  // NOTE: The approach here can be fragile. In worst case scenario loop may
  // never exit if one of handles is not closed properly.
  // At this moment I don't know how painful this approach will be.
  // If it doesn't work - consider using `uvw` C++ wrapper for libuv.
  // It keeps track of all handles and can close them properly.

  // We just have to close all libuv handles and the loop will exit
  // automatically
  timerWatcher.reset();
  checkLocalEvent.reset();
  checkRemoteEvent.reset();
}

void Synchronizer::shutdown() {
  assert(nursery != nullptr);
  assert(timerWatcher != nullptr);
  timerWatcher->stopWatch();
  nursery->start([this]() -> corral::Task<void> {
    co_await corral::noncancellable(patchBackend->shutdown());
    co_await corral::noncancellable(cloudGate->shutdown());
  });
  nursery->cancel();
}

void Synchronizer::checkAllLocal() {
  SPDLOG_INFO("Checking all local folder states...");
  for (const auto &folder : folders) {
    folder.folderManager->synchronize();
  }
}

void Synchronizer::checkAllRemotes() {
  SPDLOG_INFO("Checking all cloud states...");
  for (const auto &folder : folders) {
    for (const auto &cloudDestination : folder.cloudDestinations) {
      cloudDestination->synchronize();
    }
  }
}

IUiGateProvider::ListFolders Synchronizer::listFolders() const {
  IUiGateProvider::ListFolders result;
  for (const auto &f : this->settings.folders) {
    result.push_back(Folder{f.path, f.cloudDestinations});
  }
  return result;
}

corral::Task<void> Synchronizer::addFolder(std::filesystem::path path) {
  auto normalizedPath = Synchronizer::normalizePath(path);
  SPDLOG_INFO("Add folder {} requested", normalizedPath);
  try {
    co_await patchBackend->initRepoFolder(normalizedPath);
  } catch (const SqException &e) {
    SPDLOG_ERROR("Failed to initialize repo folder {}: {}", normalizedPath,
                 e.what());
    throw;
  }

  auto id = generateUUID();
  try {
    auto patchStorage =
        std::make_unique<PatchStorage>(Synchronizer::getFolderDataPath(id));
    auto folderManager = std::make_unique<FolderManager>(
        id, normalizedPath, *patchBackend, *patchStorage, *nursery);
    auto f = FolderStruct{
        .path = normalizedPath,
        .patchStorage = std::move(patchStorage),
        .folderManager = std::move(folderManager),
    };

    folders.push_back(std::move(f));

    auto folderSettingsEntry = FolderSettings{
        .id = id, .path = normalizedPath, .cloudDestinations = {}};
    this->settings.folders.push_back(std::move(folderSettingsEntry));
    saveSettings();
  } catch (const SqException &e) {
    SPDLOG_ERROR("Failed to add folder {}: {}", normalizedPath, e.what());
    throw;
  }

  co_return;
}

corral::Task<void> Synchronizer::removeFolder(std::filesystem::path path) {
  co_return;
}

corral::Task<void> Synchronizer::connectCloud(CloudType type) {
  co_await tearDownTempCloud();
  tempCloudDestinationConfig = makeCloudDestinationConfig(type);
  co_await cloudGate->connectCloud(*tempCloudDestinationConfig);
}

corral::Task<void> Synchronizer::discardCloud() {
  co_await tearDownTempCloud();
}

corral::Task<IUiGateProvider::ExistentSubfolders>
Synchronizer::checkCloudUsed() {
  if (tempCloudDestinationConfig == nullptr) {
    throw SqException("No temporary cloud destination configured");
  }
  // We store all apps folders in one subfolder at this moment. List them
  ExistentSubfolders result;
  auto subfolders = co_await cloudGate->listFiles(*tempCloudDestinationConfig,
                                                  false, true, {});
  for (auto &entry : subfolders) {
    auto subfolderConfig = tempCloudDestinationConfig->clone();
    subfolderConfig->cloudPath /= entry.second.fileName;
    auto isEncrypted =
        co_await cloudGate->isDestinationEncrypted(*subfolderConfig);
    result.push_back(SubfolderStruct{.name = entry.second.fileName,
                                     .encrypted = isEncrypted});
  }
  co_return result;
}

corral::Task<bool>
Synchronizer::tryUseExistentFolder(std::optional<utils::SecureString> password,
                                   std::filesystem::path cloudPath) {
  if (tempCloudDestinationConfig == nullptr) {
    throw SqException("No temporary cloud destination configured");
  }
  try {
    tempCloudDestinationConfig->cloudPath = cloudPath;
    if (password.has_value()) {
      co_await cloudGate->useExistentEncryption(*tempCloudDestinationConfig,
                                                std::move(password.value()));
    }
  } catch (SqInvalidPassword &) {
    SPDLOG_ERROR("Invalid password provided for cloud decryption");
    co_return false;
  }
  co_return true;
}

corral::Task<void>
Synchronizer::setupCloudFolder(std::optional<utils::SecureString> password,
                               std::filesystem::path cloudPath) {
  if (tempCloudDestinationConfig == nullptr) {
    throw SqException("No temporary cloud destination configured");
  }

  tempCloudDestinationConfig->cloudPath = cloudPath;
  co_await cloudGate->createFolder(*tempCloudDestinationConfig, password);
}

corral::Task<void>
Synchronizer::stageCloudForFolder(std::filesystem::path path) {
  auto normalizedPath = Synchronizer::normalizePath(path);
  if (tempCloudDestinationConfig == nullptr) {
    throw SqException("No temporary cloud destination configured");
  }
  auto &folder = folderByPath(normalizedPath);
  folder.cloudDestinations.push_back(std::make_unique<CloudDestination>(
      *cloudGate, tempCloudDestinationConfig, *folder.patchStorage, *nursery));

  for (auto &folderSettings : settings.folders) {
    if (folderSettings.path == folder.path) {
      folderSettings.cloudDestinations.push_back(tempCloudDestinationConfig);
      break;
    }
  }
  saveSettings();

  tempCloudDestinationConfig = nullptr;
  co_return;
}

void Synchronizer::saveSettings() {
  if (!saveSettingsFunc)
    return;
  saveSettingsFunc(settings);
}

void Synchronizer::initAsync(corral::Nursery &n) {
  patchBackend = std::unique_ptr<PatchBackend>(createPatchBackend(loop, n));
  loadFoldersAsync(n);
  folderManagementGrpc->initialize(loop, n);
}

void Synchronizer::loadFoldersAsync(corral::Nursery &nursery) {
  // TODO: handle possible loading errors. We could mark the folder as broken
  // or reinitialize it.
  for (const auto &folderSettings : settings.folders) {
    try {
      auto patchStorage =
          std::make_unique<PatchStorage>(getFolderDataPath(folderSettings.id));
      auto folderManager = std::make_unique<FolderManager>(
          folderSettings.id, folderSettings.path, *patchBackend, *patchStorage,
          nursery);
      std::list<CloudDestinationPtr> cloudDestinations;
      for (const auto &config : folderSettings.cloudDestinations) {
        cloudDestinations.push_back(std::make_unique<CloudDestination>(
            *cloudGate, config, *patchStorage, nursery));
      }
      auto folder = FolderStruct{
          .path = folderSettings.path,
          .patchStorage = std::move(patchStorage),
          .folderManager = std::move(folderManager),
          .cloudDestinations = std::move(cloudDestinations),
      };

      folders.push_back(std::move(folder));
      SPDLOG_INFO("Loaded folder manager for path: {}", folderSettings.path);
    } catch (const SqException &e) {
      SPDLOG_ERROR("Failed to load folder {}: {}", folderSettings.path,
                   e.what());
      // TODO: skip the folder and set its status as failed
      continue;
    }
  }
}

uv_async_t *Synchronizer::createAsyncEvent(uv_loop_t &loop,
                                           uv_async_cb callback) {
  auto event = new uv_async_t();
  auto result = uv_async_init(&loop, event, callback);
  if (result < 0) {
    delete event;
    throw SqException("Failed to create async event. Error: " +
                      std::string(uv_strerror(result)));
  }
  event->data = this;
  return event;
}

CloudDestinationConfigPtr
Synchronizer::makeCloudDestinationConfig(CloudType type) {
  auto id = generateUUID();
  if (settings.useLocalCloud) {
    assert(type == CloudType::Local);
    return std::make_shared<LocalFolderConfig>(id);
  }
  auto config = std::make_shared<RcloneFolderConfig>(id);
  config->cloudType = type;
  return config;
}

corral::Task<void> Synchronizer::tearDownTempCloud() {
  if (tempCloudDestinationConfig == nullptr)
    co_return;

  assert(cloudGate &&
         "Cloud gate must be initialized before tearing down temp cloud.");
  co_await cloudGate->disconnectCloud(*tempCloudDestinationConfig);
  tempCloudDestinationConfig.reset();
}

Synchronizer::FolderStruct &
Synchronizer::folderByPath(const std::filesystem::path &path) {
  auto normalizedPath = normalizePath(path);
  for (auto &folder : folders) {
    if (folder.path == normalizedPath) {
      return folder;
    }
  }
  throw SqException("Folder not found for path: " + path.string());
}

std::filesystem::path
Synchronizer::getFolderDataPath(const std::string &folderId) {
  return StandardPaths::getDataPath() / "folders" / folderId;
}

std::filesystem::path
Synchronizer::normalizePath(const std::filesystem::path &path) {
  return std::filesystem::absolute(path).lexically_normal();
}

} // namespace synqueen
