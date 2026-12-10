#include "rclonecloudgate.hpp"

#include "rcloneprotocol.hpp"

#include "utils/securestring.hpp"

using namespace synqueen::utils;

namespace synqueen::cloud {

const char *RcloneCloudGate::encryptionFileName = ".ENC";

corral::Task<void> RcloneCloudGate::shutdown() { return rcloneRpc.shutdown(); }

corral::Task<void>
RcloneCloudGate::connectCloud(const CloudDestinationConfig &config) {
  json::Document d;
  RcloneProtocol::createInitRemoteCommand(getRcloneFolderConfig(config),
                                          unencryptedRemoteName(config.id), d);

  auto result = co_await rcloneRpc.runCommand("config/create", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to initialize remote: " + result.error);
  }
  co_return;
}

corral::Task<void>
RcloneCloudGate::disconnectCloud(const CloudDestinationConfig &config) {
  return corral::Task<void>();
}

corral::Task<bool>
RcloneCloudGate::doesFileExist(const CloudDestinationConfig &config,
                               const std::string &fileName) {
  try {
    auto info = co_await fileInfo(config, fileName);
    if (info.isDirectory) {
      co_return false;
    }
  } catch (const SqDoesNotExist &) {
    co_return false;
  }

  co_return true;
}

corral::Task<bool>
RcloneCloudGate::doesFolderExist(const CloudDestinationConfig &config) {
  try {
    auto info = co_await fileInfo(config, "");
    if (!info.isDirectory) {
      co_return false;
    }
  } catch (const SqDoesNotExist &) {
    co_return false;
  }

  co_return true;
}

corral::Task<void>
RcloneCloudGate::setupEncryption(const CloudDestinationConfig &config,
                                 synqueen::utils::SecureString &&password) {
  const auto &rcloneConfig = getRcloneFolderConfig(config);
  json::Document d;
  SecureString password2;
  auto initPassword2 = false;
  RcloneFolderConfig noEncryptionConfig(rcloneConfig);
  noEncryptionConfig.useEncryption = false;

  // password2 is actually a salt, so we generate it randomly and store on the
  // remote
  try {
    password2 = SecureString(
        std::move(co_await readFile(noEncryptionConfig, encryptionFileName)));
  } catch (const SqException &) {
    initPassword2 = true;
  }

  if (initPassword2) {
    password2.generateRandom(32);
    co_await writeFile(noEncryptionConfig, encryptionFileName,
                       std::string_view(password2.data(), password2.size()));
  }

  RcloneProtocol::createCreateCryptCommand(
      rcloneConfig, encryptedRemoteName(config.id),
      unencryptedRemoteName(config.id), std::move(password),
      std::move(password2), d);
  auto result = co_await rcloneRpc.runCommand("config/create", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to setup encryption: " + result.error);
  }

  co_return;
}

corral::Task<void>
RcloneCloudGate::initFolder(const CloudDestinationConfig &config) {
  json::Document d;
  const auto &rcloneConfig = getRcloneFolderConfig(config);
  RcloneProtocol::createMakeFolderCommand(rcloneConfig,
                                          remoteName(rcloneConfig), d);
  auto result = co_await rcloneRpc.runCommand("operations/mkdir", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to create folder: " + result.error);
  }
  co_return;
}

corral::Task<FileDetailsByFileName>
RcloneCloudGate::listFiles(const CloudDestinationConfig &config,
                           std::list<std::string> extensions) {
  json::Document d;
  const auto &rcloneConfig = getRcloneFolderConfig(config);
  RcloneProtocol::createListFilesCommand(rcloneConfig, remoteName(rcloneConfig),
                                         d);
  auto result = co_await rcloneRpc.runCommand("operations/list", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to list files: " + result.error);
  }

  if (!result.output->HasMember("list")) {
    throw SqException("Could not find 'list' in rclone RPC output");
  }
  const auto &list = result.output->GetObj()["list"];
  if (!list.IsArray()) {
    throw SqException("'list' is not an array in rclone RPC output");
  }
  FileDetailsByFileName fileDetails;
  for (auto &item : list.GetArray()) {
    if (!item.IsObject()) {
      continue;
    }
    const auto &obj = item.GetObj();
    if (!obj.HasMember("Name") || !obj["Name"].IsString()) {
      continue;
    }
    std::string name = obj["Name"].GetString();
    if (!extensions.empty()) {
      if (std::find_if(extensions.begin(), extensions.end(),
                       [&name](const std::string &ext) {
                         return name.ends_with(ext);
                       }) == extensions.end()) {
        continue;
      }
    }
    fileDetails[name] =
        FileDetails{.fileName = name,
                    .fileSize = obj.HasMember("Size") && obj["Size"].IsUint64()
                                    ? obj["Size"].GetUint64()
                                    : 0};
  }
  co_return fileDetails;
}

corral::Task<std::string>
RcloneCloudGate::readFile(const CloudDestinationConfig &config,
                          const std::string &fileName) {
  json::Document d;
  const auto &rcloneConfig = getRcloneFolderConfig(config);
  RcloneProtocol::createReadFileCommand(rcloneConfig, remoteName(rcloneConfig),
                                        fileName, d);
  auto result =
      co_await rcloneRpc.runCommand("operations/getfile", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to read file: " + result.error);
  }
  if (!result.output->HasMember("result") ||
      !result.output->GetObj()["result"].IsString()) {
    throw SqException("Could not find 'result' in rclone RPC output");
  }
  co_return result.output->GetObj()["result"].GetString();
}

corral::Task<void>
RcloneCloudGate::writeFile(const CloudDestinationConfig &config,
                           const std::filesystem::path &filePath,
                           const std::string_view &content) {
  json::Document d;
  const auto &rcloneConfig = getRcloneFolderConfig(config);
  RcloneProtocol::createWriteFileCommand(rcloneConfig, remoteName(rcloneConfig),
                                         filePath, content, d);
  auto result =
      co_await rcloneRpc.runCommand("operations/uploadfile", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to write file: " + result.error);
  }
  co_return;
}

corral::Task<void>
RcloneCloudGate::uploadFiles(const CloudDestinationConfig &config,
                             const std::list<std::filesystem::path> &files) {
  for (const auto &file : files) {
    json::Document d;
    const auto &rcloneConfig = getRcloneFolderConfig(config);
    RcloneProtocol::createUploadFileCommand(rcloneConfig,
                                            remoteName(rcloneConfig), file, d);
    auto result =
        co_await rcloneRpc.runCommand("operations/copyfile", std::move(d));
    if (!result.error.empty()) {
      throw SqException("Failed to upload file: " + result.error);
    }
  }
  co_return;
}

corral::Task<std::list<std::filesystem::path>>
RcloneCloudGate::downloadFiles(const CloudDestinationConfig &config,
                               const std::list<std::string> &files,
                               const std::filesystem::path &destination) {
  std::list<std::filesystem::path> result;
  for (const auto &file : files) {
    json::Document d;
    const auto &rcloneConfig = getRcloneFolderConfig(config);
    RcloneProtocol::createDownloadFileCommand(
        rcloneConfig, remoteName(rcloneConfig), file, destination, d);
    auto res =
        co_await rcloneRpc.runCommand("operations/copyfile", std::move(d));
    if (!res.error.empty()) {
      throw SqException("Failed to download file: " + res.error);
    }
    result.push_back(destination / file);
  }
  co_return result;
}

const RcloneFolderConfig &
RcloneCloudGate::getRcloneFolderConfig(const CloudDestinationConfig &config) {
  if (config.gateType() != CloudGateType::Rclone) {
    throw SqException("Invalid gate type for RcloneCloudGate");
  }
  return static_cast<const RcloneFolderConfig &>(config);
}

corral::Task<RcloneCloudGate::FileInfo>
RcloneCloudGate::fileInfo(const CloudDestinationConfig &config,
                          const std::string &subpath) {
  json::Document d;
  const auto &rcloneConfig = getRcloneFolderConfig(config);
  RcloneProtocol::createGetFileInfoCommand(
      rcloneConfig, remoteName(rcloneConfig), subpath, d);
  auto result = co_await rcloneRpc.runCommand("operations/stat", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to get file info: " + subpath +
                      ". Error: " + result.error);
  }

  if (!result.output->HasMember("item")) {
    throw SqException("Could not find 'item' in rclone RPC output");
  }

  const auto &item = result.output->GetObj()["item"];
  if (item.IsNull()) {
    // File or folder doesn't exist
    throw SqDoesNotExist("File or folder does not exist");
  }
  if (!item.IsObject()) {
    throw SqException("Expected 'item' to be an object in rclone RPC output");
  }

  const auto &itemObj = item.GetObj();
  if (!itemObj.HasMember("IsDir")) {
    throw SqException(
        "Expected 'IsDir' field in 'item' object of rclone RPC output");
  }
  if (!itemObj["IsDir"].IsBool()) {
    throw SqException("'IsDir' field in 'item' object is not a boolean");
  }
  FileInfo info;
  info.isDirectory = itemObj["IsDir"].GetBool();

  if (itemObj.HasMember("Size") && itemObj["Size"].IsUint64()) {
    info.fileSize = itemObj["Size"].GetUint64();
  }

  co_return info;
}

std::string RcloneCloudGate::unencryptedRemoteName(const std::string &id) {
  return id;
}

std::string RcloneCloudGate::encryptedRemoteName(const std::string &id) {
  return id + "_crypt";
}

std::string RcloneCloudGate::remoteName(const RcloneFolderConfig &config) {
  if (config.useEncryption) {
    return encryptedRemoteName(config.id);
  } else {
    return unencryptedRemoteName(config.id);
  }
}

} // namespace synqueen::cloud
