#pragma once

#include "icloudgate.hpp"
#include "rclonerpc.hpp"

#include <filesystem>
#include <list>
#include <string>

namespace synqueen::cloud {

class RcloneFolderConfig : public CloudDestinationConfig {
public:
  RcloneFolderConfig(std::string id, std::filesystem::path cloudPath)
      : CloudDestinationConfig(std::move(id), std::move(cloudPath)) {}
  virtual ~RcloneFolderConfig() = default;

  virtual CloudGateType gateType() const override {
    return CloudGateType::Rclone;
  }

  virtual CloudDestinationConfigUPtr clone() const override {
    return std::make_unique<RcloneFolderConfig>(*this);
  }

  CloudType cloudType = CloudType::Unspecified;
  bool useEncryption = false;
};

class RcloneCloudGate : public ICloudGate {
public:
  RcloneCloudGate(uv_loop_t &loop) : rcloneRpc(loop) {}
  virtual ~RcloneCloudGate() = default;

  virtual corral::Task<void> shutdown() override;

  virtual corral::Task<void>
  connectCloud(const CloudDestinationConfig &config) override;

  virtual corral::Task<void>
  disconnectCloud(const CloudDestinationConfig &config) override;

  virtual corral::Task<bool>
  isDestinationEncrypted(const CloudDestinationConfig &config) override;

  virtual corral::Task<void>
  useExistentEncryption(const CloudDestinationConfig &config,
                        synqueen::utils::SecureString &&password) override;

  virtual corral::Task<void>
  createFolder(const CloudDestinationConfig &config,
               std::optional<synqueen::utils::SecureString> password) override;

  virtual corral::Task<FileDetailsByFileName>
  listFiles(const CloudDestinationConfig &config, bool listFiles,
            bool listFolders, std::list<std::string> includeSuffixes) override;

  virtual corral::Task<void>
  uploadFiles(const CloudDestinationConfig &config,
              const std::list<std::filesystem::path> &files) override;

  virtual corral::Task<std::list<std::filesystem::path>>
  downloadFiles(const CloudDestinationConfig &config,
                const std::list<std::string> &files,
                const std::filesystem::path &destination) override;

private:
  corral::Task<bool> doesFileExist(const RcloneFolderConfig &config,
                                   const std::string &fileName);

  // Reads the content of a file from the cloud destination
  corral::Task<std::string> readFile(const RcloneFolderConfig &config,
                                     const std::string &fileName);
  // Writes the content of a file to the cloud destination
  corral::Task<void> writeFile(const RcloneFolderConfig &config,
                               const std::filesystem::path &filePath,
                               const std::string_view &content);

  corral::Task<void> setupEncryption(const RcloneFolderConfig &config,
                                     synqueen::utils::SecureString &&password);
  corral::Task<synqueen::utils::SecureString>
  createEncryptionFile(const RcloneFolderConfig &config);
  corral::Task<void> createChallengeFile(const RcloneFolderConfig &config);
  corral::Task<bool> verifyChallengeFile(const RcloneFolderConfig &config);
  corral::Task<void>
  createCryptRemote(const RcloneFolderConfig &config,
                    synqueen::utils::SecureString &&password,
                    synqueen::utils::SecureString &&password2);

  struct FileInfo {
    bool isDirectory;
    std::uintmax_t fileSize;
  };
  corral::Task<FileInfo> fileInfo(const RcloneFolderConfig &config,
                                  const std::string &subpath);

  static const RcloneFolderConfig &
  getRcloneFolderConfig(const CloudDestinationConfig &config);
  static std::string unencryptedRemoteName(const std::string &id);
  static std::string encryptedRemoteName(const std::string &id);
  static std::string remoteName(const RcloneFolderConfig &config);

private:
  static const char *encryptionFileName;
  static const char *challengeFileName;
  RcloneRpc rcloneRpc;
};

} // namespace synqueen::cloud
