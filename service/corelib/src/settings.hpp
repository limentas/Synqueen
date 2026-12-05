#pragma once

#include "cloud/cloudtypes.hpp"
#include "cloud/rclonecloudgate.hpp"

#include <rapidjson/document.h>

#include <filesystem>
#include <list>
#include <string>

namespace synqueen {

struct FolderSettings {
  std::string id;
  std::filesystem::path path;
  std::list<cloud::CloudDestinationConfigPtr> cloudDestinations;
};

struct Settings {
  std::list<FolderSettings> folders;
  std::string rcloneEncryptionKey;
  bool useLocalCloud = false; // For testing and debugging purposes ATM
};

class SettingsProvider {
public:
  ~SettingsProvider() = default;

  Settings loadSettingsFromJson(const std::filesystem::path &path);
  void saveSettingsToJson(const std::filesystem::path &path,
                          const Settings &settings);

private:
  Settings createDefaultSettingsFile(const std::filesystem::path &path);
  bool validateSchema(const rapidjson::Document &document,
                      std::string &errorMessage);
  std::string
  rcloneRemoteTypeToString(cloud::RcloneFolderConfig::RemoteType remoteType);
  cloud::RcloneFolderConfig::RemoteType
  rcloneRemoteTypeFromString(const std::string &remoteTypeStr);

private:
  static const std::string jsonSchema;
  static const int myVersion = 1;
  static const int defaultBufferSize = 1024;
};

} // namespace synqueen
