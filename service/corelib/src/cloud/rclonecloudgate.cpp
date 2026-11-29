#include "rclonecloudgate.hpp"

#include "rcloneprotocol.hpp"

namespace synqueen::cloud {
corral::Task<void> RcloneCloudGate::shutdown() { return rcloneRpc.shutdown(); }

corral::Task<void>
RcloneCloudGate::initDestination(const CloudDestinationConfig &config) {
  json::Document d;
  RcloneProtocol::createInitRemoteCommand(getRcloneFolderConfig(config), d);

  auto result = co_await rcloneRpc.runCommand("config/create", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to initialize remote: " + result.error);
  }
  co_return;
}

corral::Task<bool>
RcloneCloudGate::doesFolderExist(const CloudDestinationConfig &config) {
  json::Document d;
  RcloneProtocol::createCheckFolderExistsCommand(getRcloneFolderConfig(config),
                                                 d);
  auto result = co_await rcloneRpc.runCommand("operations/stat", std::move(d));
  if (!result.error.empty()) {
    throw SqException("Failed to check if folder exists: " + result.error);
  }

  if (!result.output->HasMember("item")) {
    throw SqException("Could not find 'item' in rclone RPC output");
  }

  const auto &item = result.output->GetObj()["item"];
  if (item.IsNull()) {
    co_return false;
  }
  if (!item.IsObject()) {
    throw SqException("Expected 'item' to be an object in rclone RPC output");
  }

  if (!item.GetObj().HasMember("IsDir")) {
    throw SqException(
        "Expected 'IsDir' field in 'item' object of rclone RPC output");
  }
  if (!item.GetObj()["IsDir"].IsBool()) {
    throw SqException("'IsDir' field in 'item' object is not a boolean");
  }
  if (!item.GetObj()["IsDir"].GetBool()) {
    co_return false;
  }

  co_return true;
}

corral::Task<void>
RcloneCloudGate::initFolder(const CloudDestinationConfig &config) {
  json::Document d;
  RcloneProtocol::createMakeFolderCommand(getRcloneFolderConfig(config), d);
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
  RcloneProtocol::createListFilesCommand(getRcloneFolderConfig(config), d);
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

corral::Task<void>
RcloneCloudGate::uploadFiles(const CloudDestinationConfig &config,
                             const std::list<std::filesystem::path> &files) {
  for (const auto &file : files) {
    json::Document d;
    RcloneProtocol::createUploadFileCommand(getRcloneFolderConfig(config), file,
                                            d);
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
    RcloneProtocol::createDownloadFileCommand(getRcloneFolderConfig(config),
                                              file, destination, d);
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

} // namespace synqueen::cloud
