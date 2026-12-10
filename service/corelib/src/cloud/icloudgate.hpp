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

  // Checks if a file exists in the cloud destination
  virtual corral::Task<bool> doesFileExist(const CloudDestinationConfig &config,
                                           const std::string &fileName) = 0;

  // Checks if a subfolder exists in the cloud destination
  virtual corral::Task<bool>
  doesFolderExist(const CloudDestinationConfig &config) = 0;

  // Sets up encryption for the cloud destination
  virtual corral::Task<void>
  setupEncryption(const CloudDestinationConfig &config,
                  synqueen::utils::SecureString &&password) = 0;

  // Creates the subfolder and all necessary files inside
  virtual corral::Task<void>
  initFolder(const CloudDestinationConfig &config) = 0;

  // Lists all files in the cloud destination subfolder
  virtual corral::Task<FileDetailsByFileName>
  listFiles(const CloudDestinationConfig &config,
            std::list<std::string> extensions) = 0;

  // Reads the content of a file from the cloud destination
  virtual corral::Task<std::string>
  readFile(const CloudDestinationConfig &config,
           const std::string &fileName) = 0;

  // Writes the content of a file to the cloud destination
  virtual corral::Task<void> writeFile(const CloudDestinationConfig &config,
                                       const std::filesystem::path &filePath,
                                       const std::string_view &content) = 0;

  virtual corral::Task<void>
  uploadFiles(const CloudDestinationConfig &config,
              const std::list<std::filesystem::path> &files) = 0;

  virtual corral::Task<std::list<std::filesystem::path>>
  downloadFiles(const CloudDestinationConfig &config,
                const std::list<std::string> &files,
                const std::filesystem::path &destination) = 0;
};

} // namespace synqueen::cloud
