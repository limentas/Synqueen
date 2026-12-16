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

  static std::string gateTypeToString(cloud::CloudGateType cloudType);
  static cloud::CloudGateType
  gateTypeFromString(const std::string &cloudTypeStr);
  static std::string cloudTypeToString(cloud::CloudType cloudType);
  static cloud::CloudType cloudTypeFromString(const std::string &cloudTypeStr);

private:
  static const std::string jsonSchema;
  static const int myVersion = 1;
  static const int defaultBufferSize = 1024;
};

} // namespace synqueen
