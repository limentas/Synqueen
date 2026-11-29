#pragma once

#include <filesystem>
#include <list>
#include <string>

#include "cloud/cloudtypes.hpp"
#include "utils/corralheader.hpp"

namespace synqueen::cloud {

class ICloudGate {
public:
  virtual ~ICloudGate() = default;

  virtual corral::Task<void> shutdown() = 0;

  // Does authentication for the cloud destination
  virtual corral::Task<void>
  initDestination(const CloudDestinationConfig &config) = 0;

  // Checks if a subfolder exists in the cloud destination
  virtual corral::Task<bool>
  doesFolderExist(const CloudDestinationConfig &config) = 0;

  // Creates the subfolder and all necessary files inside
  virtual corral::Task<void>
  initFolder(const CloudDestinationConfig &config) = 0;

  // Lists all files in the cloud destination subfolder
  virtual corral::Task<FileDetailsByFileName>
  listFiles(const CloudDestinationConfig &config,
            std::list<std::string> extensions) = 0;

  virtual corral::Task<void>
  uploadFiles(const CloudDestinationConfig &config,
              const std::list<std::filesystem::path> &files) = 0;

  virtual corral::Task<std::list<std::filesystem::path>>
  downloadFiles(const CloudDestinationConfig &config,
                const std::list<std::string> &files,
                const std::filesystem::path &destination) = 0;
};

} // namespace synqueen::cloud
