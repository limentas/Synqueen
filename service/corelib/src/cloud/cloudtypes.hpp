#pragma once

#include <chrono>
#include <filesystem>
#include <map>
#include <memory>
#include <string>

namespace synqueen::cloud {

enum class CloudGateType { LocalFolder, Rclone };

class CloudDestinationConfig;
using CloudDestinationConfigUPtr = std::unique_ptr<CloudDestinationConfig>;

class CloudDestinationConfig {
public:
  CloudDestinationConfig(std::string id, std::filesystem::path cloudPath)
      : id(std::move(id)), cloudPath(std::move(cloudPath)) {}
  virtual ~CloudDestinationConfig() = default;

  virtual CloudGateType gateType() const = 0;

  virtual CloudDestinationConfigUPtr clone() const = 0;

  // Unique identifier for the cloud destination
  std::string id;
  // The subpath within the cloud destination where files are stored
  std::filesystem::path cloudPath;
};

typedef std::shared_ptr<CloudDestinationConfig> CloudDestinationConfigPtr;

enum class CloudType { Unspecified, Local, GoogleDrive, OneDrive };

struct FileDetails {
  std::string fileName;
  std::size_t fileSize;
  bool isFolder;
};

typedef std::map<std::string, FileDetails> FileDetailsByFileName;

} // namespace synqueen::cloud
