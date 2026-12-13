#include "clouddestination.hpp"

#include "utils/standardpaths.hpp"

#include <spdlog/spdlog.h>

namespace fs = std::filesystem;

namespace synqueen::cloud {

CloudDestination::CloudDestination(ICloudGate &cloudGate,
                                   CloudDestinationConfigPtr config,
                                   IPatchStorage &patchStorage,
                                   corral::Nursery &nursery)
    : cloudGate(cloudGate), config(config), patchStorage(patchStorage),
      nursery(nursery) {
  assert(config != nullptr);
  patchStorage.getOutgoingNotifier().addSyncHandler(
      this, [this]() { this->synchronize(); });
}

CloudDestination::~CloudDestination() {
  patchStorage.getOutgoingNotifier().removeSyncHandler(this);
}

void CloudDestination::synchronize() {
  nursery.start([this]() -> corral::Task<void> {
    try {
      const auto cloudPatches =
          co_await cloudGate.listFiles(*config, true, false, {".patch"});
      const auto &patchesToApply = patchStorage.listPatchesToApply();
      const auto &appliedPatches = patchStorage.listAppliedPatches();
      const auto &outgoingPatches = patchStorage.listOutgoingPatches();
      // Compare cloudPatches and local patches and perform necessary
      // synchronization actions
      std::list<std::string> missingLocalPatches;
      for (const auto &cloudPatch : std::views::keys(cloudPatches)) {
        auto itToApply = patchesToApply.find(cloudPatch);
        if (itToApply != patchesToApply.end())
          continue; // Patch exists => go next
        auto itApplied = appliedPatches.find(cloudPatch);
        if (itApplied != appliedPatches.end())
          continue; // Patch already applied
        auto itOutgoing = outgoingPatches.find(cloudPatch);
        if (itOutgoing != outgoingPatches.end())
          continue; // Patch is already outgoing

        missingLocalPatches.push_back(cloudPatch);
      }
      co_await pullPatches(missingLocalPatches);

      // TODO: Upload outgoing patches
      std::list<fs::path> patchesToUpload;
      for (const auto &patches = patchStorage.listOutgoingPatches();
           const auto &[fileName, file] : patches) {
        if (cloudPatches.find(fileName) == cloudPatches.end()) {
          patchesToUpload.push_back(file.path);
        }
      }
      if (!patchesToUpload.empty()) {
        SPDLOG_INFO("Uploading {} patches to cloud", patchesToUpload.size());
        co_await cloudGate.uploadFiles(*config, patchesToUpload);
      }
    } catch (const SqException &e) {
      SPDLOG_ERROR("Failed to synchronize cloud destination: {}", e.what());
    }

    co_return;
  });
}

corral::Task<void>
CloudDestination::pullPatches(const std::list<std::string> &patches) {
  if (patches.empty())
    co_return;

  auto tempPath = StandardPaths::getTempPath();
  auto downloadedFiles =
      co_await cloudGate.downloadFiles(*config, patches, tempPath);
  patchStorage.movePatchesToApply(downloadedFiles);
  co_return;
}

} // namespace synqueen::cloud
