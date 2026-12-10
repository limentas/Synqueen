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
  doesFileExist(const CloudDestinationConfig &config,
                const std::string &fileName) override;

  virtual corral::Task<bool>
  doesFolderExist(const CloudDestinationConfig &config) override;

  virtual corral::Task<void>
  setupEncryption(const CloudDestinationConfig &config,
                  synqueen::utils::SecureString &&password) override;

  virtual corral::Task<void>
  initFolder(const CloudDestinationConfig &config) override;

  virtual corral::Task<FileDetailsByFileName>
  listFiles(const CloudDestinationConfig &config,
            std::list<std::string> extensions) override;

  virtual corral::Task<std::string>
  readFile(const CloudDestinationConfig &config,
           const std::string &fileName) override;

  virtual corral::Task<void>
  writeFile(const CloudDestinationConfig &config,
            const std::filesystem::path &filePath,
            const std::string_view &content) override;

  virtual corral::Task<void>
  uploadFiles(const CloudDestinationConfig &config,
              const std::list<std::filesystem::path> &files) override;

  virtual corral::Task<std::list<std::filesystem::path>>
  downloadFiles(const CloudDestinationConfig &config,
                const std::list<std::string> &files,
                const std::filesystem::path &destination) override;

private:
  const RcloneFolderConfig &
  getRcloneFolderConfig(const CloudDestinationConfig &config);

  struct FileInfo {
    bool isDirectory;
    std::uintmax_t fileSize;
  };
  corral::Task<FileInfo> fileInfo(const CloudDestinationConfig &config,
                                  const std::string &subpath);

  static std::string unencryptedRemoteName(const std::string &id);
  static std::string encryptedRemoteName(const std::string &id);
  static std::string remoteName(const RcloneFolderConfig &config);

private:
  static const char *encryptionFileName;
  RcloneRpc rcloneRpc;
};

} // namespace synqueen::cloud
