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
                                      const std::string &remoteName,
                                      json::Document &document);

  static void
  createCreateCryptCommand(const CloudDestinationConfig &config,
                           const std::string &encryptedRemoteName,
                           const std::string &unencryptedRemoteName,
                           synqueen::utils::SecureString &&password,
                           synqueen::utils::SecureString &&password2,
                           json::Document &document);

  static void createGetFileInfoCommand(const CloudDestinationConfig &config,
                                       const std::string &remoteName,
                                       const std::string &subpath,
                                       json::Document &document);

  static void createMakeFolderCommand(const CloudDestinationConfig &config,
                                      const std::string &remoteName,
                                      json::Document &document);

  static void createListFilesCommand(const CloudDestinationConfig &config,
                                     const std::string &remoteName,
                                     bool listFiles, bool listFolders,
                                     json::Document &document);

  static void createReadFileCommand(const CloudDestinationConfig &config,
                                    const std::string &remoteName,
                                    const std::string &fileName,
                                    json::Document &document);

  static void createWriteFileCommand(const CloudDestinationConfig &config,
                                     const std::string &remoteName,
                                     const std::filesystem::path &filePath,
                                     const std::string_view &content,
                                     json::Document &document);

  static void createUploadFileCommand(
      const CloudDestinationConfig &config, const std::string &remoteName,
      const std::filesystem::path &localFilePath, json::Document &document);

  static void createDownloadFileCommand(
      const CloudDestinationConfig &config, const std::string &remoteName,
      const std::string &file, const std::filesystem::path &destination,
      json::Document &document);

private:
  RcloneProtocol() = default;

  static void createGDriveRemoteCommand(const CloudDestinationConfig &config,
                                        const std::string &remoteName,
                                        json::Document &document);
  static void createLocalRemoteCommand(const CloudDestinationConfig &config,
                                       const std::string &remoteName,
                                       json::Document &document);
};

} // namespace synqueen::cloud
