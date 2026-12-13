#pragma once

#include <filesystem>
#include <list>
#include <string>
#include <string_view>

#include "cloud/cloudtypes.hpp"
#include "utils/corralheader.hpp"
#include "utils/securestring.hpp"

namespace synqueen::cloud {

class ICloudGate {
public:
  virtual ~ICloudGate() = default;

  virtual corral::Task<void> shutdown() = 0;

  // Connects to the cloud destination
  virtual corral::Task<void>
  connectCloud(const CloudDestinationConfig &config) = 0;

  // Removes local config related to the cloud destination (authentication,
  // encryption, etc.)
  virtual corral::Task<void>
  disconnectCloud(const CloudDestinationConfig &config) = 0;

  // Checks if the cloud destination is encrypted
  virtual corral::Task<bool>
  isDestinationEncrypted(const CloudDestinationConfig &config) = 0;

  // Creates the subfolder and all necessary files inside, setups encryption if
  // a password is provided
  virtual corral::Task<void>
  createFolder(const CloudDestinationConfig &config,
               std::optional<synqueen::utils::SecureString> password) = 0;

  // Uses an existing encryption setup for the cloud destination. Doesn't modify
  // the encryption configuration
  virtual corral::Task<void>
  useExistentEncryption(const CloudDestinationConfig &config,
                        synqueen::utils::SecureString &&password) = 0;

  // Lists all files/folders in the cloud destination subfolder
  virtual corral::Task<FileDetailsByFileName>
  listFiles(const CloudDestinationConfig &config, bool listFiles,
            bool listFolders, std::list<std::string> includeSuffixes) = 0;

  virtual corral::Task<void>
  uploadFiles(const CloudDestinationConfig &config,
              const std::list<std::filesystem::path> &files) = 0;

  virtual corral::Task<std::list<std::filesystem::path>>
  downloadFiles(const CloudDestinationConfig &config,
                const std::list<std::string> &files,
                const std::filesystem::path &destination) = 0;
};

} // namespace synqueen::cloud
