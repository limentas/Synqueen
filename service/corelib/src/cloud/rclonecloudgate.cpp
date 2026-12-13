#include "rclonecloudgate.hpp"

#include "rcloneprotocol.hpp"

#include "utils/securestring.hpp"

using namespace synqueen::utils;

namespace synqueen::cloud {

const char *RcloneCloudGate::encryptionFileName = ".ENC";
const char *RcloneCloudGate::challengeFileName = ".CHALLENGE";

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
  co_return;
}

corral::Task<bool>
RcloneCloudGate::isDestinationEncrypted(const CloudDestinationConfig &config) {
  // Check if the encryption file exists to determine if the destination is
  // encrypted
  const auto &rcloneConfig = getRcloneFolderConfig(config);
  RcloneFolderConfig noEncryptionConfig(rcloneConfig);
  noEncryptionConfig.useEncryption = false;
  co_return co_await doesFileExist(noEncryptionConfig, encryptionFileName);
}

corral::Task<void> RcloneCloudGate::createFolder(
    const CloudDestinationConfig &config,
    std::optional<synqueen::utils::SecureString> password) {
  json::Document d;
  const auto &rcloneConfig = getRcloneFolderConfig(config);
  RcloneFolderConfig noEncryptionConfig(rcloneConfig);
  noEncryptionConfig.useEncryption = false;
  RcloneProtocol::createMakeFolderCommand(noEncryptionConfig,
                                          remoteName(noEncryptionConfig), d);
  auto result = co_await rcloneRpc.runCommand("operations/mkdir", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to create folder: " + result.error);
  }

  if (password.has_value()) {
    co_await setupEncryption(rcloneConfig, std::move(*password));
  }
  co_return;
}

corral::Task<void> RcloneCloudGate::useExistentEncryption(
    const CloudDestinationConfig &config,
    synqueen::utils::SecureString &&password) {
  const auto &rcloneConfig = getRcloneFolderConfig(config);
  RcloneFolderConfig noEncryptionConfig(rcloneConfig);
  noEncryptionConfig.useEncryption = false;

  // Read the salt
  auto password2 = SecureString(
      std::move(co_await readFile(noEncryptionConfig, encryptionFileName)));

  co_await createCryptRemote(rcloneConfig, std::move(password),
                             std::move(password2));

  auto challengeResult = co_await verifyChallengeFile(rcloneConfig);
  if (!challengeResult) {
    throw SqInvalidPassword("Password is incorrect");
  }
}

corral::Task<FileDetailsByFileName>
RcloneCloudGate::listFiles(const CloudDestinationConfig &config, bool listFiles,
                           bool listFolders,
                           std::list<std::string> includeSuffixes) {
  json::Document d;
  const auto &rcloneConfig = getRcloneFolderConfig(config);
  RcloneProtocol::createListFilesCommand(rcloneConfig, remoteName(rcloneConfig),
                                         listFiles, listFolders, d);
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
    if (!includeSuffixes.empty()) {
      if (std::find_if(includeSuffixes.begin(), includeSuffixes.end(),
                       [&name](const std::string &ext) {
                         return name.ends_with(ext);
                       }) == includeSuffixes.end()) {
        continue;
      }
    }
    fileDetails[name] =
        FileDetails{.fileName = name,
                    .fileSize = obj.HasMember("Size") && obj["Size"].IsUint64()
                                    ? obj["Size"].GetUint64()
                                    : 0,
                    .isFolder = obj.HasMember("IsDir") && obj["IsDir"].IsBool()
                                    ? obj["IsDir"].GetBool()
                                    : false};
  }
  co_return fileDetails;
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

corral::Task<bool>
RcloneCloudGate::doesFileExist(const RcloneFolderConfig &config,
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

corral::Task<std::string>
RcloneCloudGate::readFile(const RcloneFolderConfig &config,
                          const std::string &fileName) {
  json::Document d;
  RcloneProtocol::createReadFileCommand(config, remoteName(config), fileName,
                                        d);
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
RcloneCloudGate::writeFile(const RcloneFolderConfig &config,
                           const std::filesystem::path &filePath,
                           const std::string_view &content) {
  json::Document d;
  RcloneProtocol::createWriteFileCommand(config, remoteName(config), filePath,
                                         content, d);
  auto result =
      co_await rcloneRpc.runCommand("operations/uploadfile", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to write file: " + result.error);
  }
  co_return;
}

corral::Task<void>
RcloneCloudGate::setupEncryption(const RcloneFolderConfig &config,
                                 synqueen::utils::SecureString &&password) {
  RcloneFolderConfig noEncryptionConfig(config);
  noEncryptionConfig.useEncryption = false;

  // password2 is actually a salt, so we generate it randomly and store on the
  // remote
  auto password2 = co_await createEncryptionFile(noEncryptionConfig);
  co_await createCryptRemote(config, std::move(password), std::move(password2));
  co_await createChallengeFile(config);
}

corral::Task<SecureString>
RcloneCloudGate::createEncryptionFile(const RcloneFolderConfig &config) {
  SecureString salt;
  salt.generateRandom(32);
  co_await writeFile(config, encryptionFileName,
                     std::string_view(salt.data(), salt.size()));
  co_return salt;
}

corral::Task<void>
RcloneCloudGate::createChallengeFile(const RcloneFolderConfig &config) {
  SecureString challenge;
  challenge.generateRandom(32); // Generate a 32-byte random challenge
  co_await writeFile(config, challengeFileName,
                     std::string_view(challenge.data(), challenge.size()));
}

corral::Task<bool>
RcloneCloudGate::verifyChallengeFile(const RcloneFolderConfig &config) {
  try {
    // TODO: distringuish between file doesn't exist and authentication failure
    co_await readFile(config, challengeFileName);
  } catch (const SqException &) {
    co_return false;
  }
  co_return true;
}

corral::Task<void>
RcloneCloudGate::createCryptRemote(const RcloneFolderConfig &config,
                                   synqueen::utils::SecureString &&password,
                                   synqueen::utils::SecureString &&password2) {
  json::Document d;
  RcloneProtocol::createCreateCryptCommand(
      config, encryptedRemoteName(config.id), unencryptedRemoteName(config.id),
      std::move(password), std::move(password2), d);
  auto result = co_await rcloneRpc.runCommand("config/create", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to setup encryption: " + result.error);
  }
}

corral::Task<RcloneCloudGate::FileInfo>
RcloneCloudGate::fileInfo(const RcloneFolderConfig &config,
                          const std::string &subpath) {
  json::Document d;
  RcloneProtocol::createGetFileInfoCommand(config, remoteName(config), subpath,
                                           d);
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

const RcloneFolderConfig &
RcloneCloudGate::getRcloneFolderConfig(const CloudDestinationConfig &config) {
  if (config.gateType() != CloudGateType::Rclone) {
    throw SqException("Invalid gate type for RcloneCloudGate");
  }
  return static_cast<const RcloneFolderConfig &>(config);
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
