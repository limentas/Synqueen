#pragma once

#include "cloud/rclonecloudgate.hpp"
#include "utils/jsontypes.hpp"

#include <filesystem>
#include <string>

namespace synqueen::cloud {

class RcloneProtocol {
public:
  static synqueen::utils::JsonDocumentDefaultPtr
  prepareInputForExecution(json::Document &input);

  static json::Document createSetConfigPathCommand(const std::string &path);
  static json::Document createConfigEncryptionCommand(const std::string &key);
  static std::string createCheckCommandStatusCommand(long long jobId);

  static void createInitRemoteCommand(const RcloneFolderConfig &config,
                                      json::Document &document);

  static void createCheckFolderExistsCommand(const RcloneFolderConfig &config,
                                             json::Document &document);

  static void createMakeFolderCommand(const RcloneFolderConfig &config,
                                      json::Document &document);

  static void createListFilesCommand(const RcloneFolderConfig &config,
                                     json::Document &document);

  static void
  createUploadFileCommand(const RcloneFolderConfig &config,
                          const std::filesystem::path &localFilePath,
                          json::Document &document);

  static void createDownloadFileCommand(
      const RcloneFolderConfig &config, const std::string &file,
      const std::filesystem::path &destination, json::Document &document);

private:
  RcloneProtocol() = default;

  static void createGDriveRemoteCommand(const RcloneFolderConfig &config,
                                        json::Document &document);
  static void createLocalRemoteCommand(const RcloneFolderConfig &config,
                                       json::Document &document);
};

} // namespace synqueen::cloud
