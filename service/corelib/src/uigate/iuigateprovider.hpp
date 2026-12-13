#pragma once

#include "cloud/cloudtypes.hpp"
#include "utils/corralheader.hpp"
#include "utils/securestring.hpp"

#include <filesystem>
#include <list>
#include <string>

namespace synqueen {

class IUiGateProvider {
public:
  struct Folder {
    std::filesystem::path path;
    std::list<cloud::CloudDestinationConfigPtr> cloudDestinations;
  };
  typedef std::list<Folder> ListFolders;

  virtual ~IUiGateProvider() = default;

  virtual ListFolders listFolders() const = 0;

  virtual corral::Task<void> addFolder(std::filesystem::path path) = 0;
  virtual corral::Task<void> removeFolder(std::filesystem::path path) = 0;

  // Connects and authenticates to the cloud making a temporary connection that
  // will be discarded or staged depending on further actions
  // Discards previously established cloud connection if there is an unstaged
  // one
  virtual corral::Task<void> connectCloud(cloud::CloudType type,
                                          std::filesystem::path cloudPath) = 0;

  // Discards the temporary cloud connection for the current configuration
  virtual corral::Task<void> discardCloud() = 0;

  struct SubfolderStruct {
    std::string name;
    bool encrypted;
  };

  typedef std::list<SubfolderStruct> ExistentSubfolders;

  // Checks if the cloud configuration is already used and has configured
  // subfolders. Works with the previously established temporary cloud
  // connection via connectCloud()
  virtual corral::Task<ExistentSubfolders> checkCloudUsed() = 0;

  // Attempts to decrypt the cloud configuration using the provided password
  // Works with the previously established temporary cloud connection via
  // connectCloud()
  virtual corral::Task<bool>
  tryDecryptCloud(utils::SecureString &&password) = 0;

  // Sets up the necessary structure in the cloud for the given configuration
  // Works with the previously established temporary cloud connection via
  // connectCloud()
  virtual corral::Task<void>
  setupCloudStructure(std::optional<utils::SecureString> password) = 0;

  // Stages the cloud configuration for the specified folder, making it ready
  // for synchronization. Works with the previously established temporary cloud
  // connection via connectCloud()
  virtual corral::Task<void>
  stageCloudForFolder(std::filesystem::path path) = 0;
};

} // namespace synqueen
