#include "rcloneprotocol.hpp"

namespace fs = std::filesystem;

namespace synqueen::cloud {

synqueen::utils::JsonDocumentDefaultPtr
RcloneProtocol::prepareInputForExecution(json::Document &input) {
  auto modifiedInput = std::make_shared<json::Document>(std::move(input));
  modifiedInput->AddMember("_async", json::Value().SetBool(true),
                           modifiedInput->GetAllocator());
  return modifiedInput;
}

json::Document
RcloneProtocol::createSetConfigPathCommand(const std::string &path) {
  json::Document input;
  input.SetObject().AddMember(
      "path",
      json::Value().SetString(path.c_str(), path.size(), input.GetAllocator()),
      input.GetAllocator());
  return input;
}

json::Document
RcloneProtocol::createConfigEncryptionCommand(const std::string &key) {
  json::Document input;
  input.SetObject().AddMember(
      "configPassword",
      json::Value().SetString(key.c_str(), key.size(), input.GetAllocator()),
      input.GetAllocator());
  return input;
}

std::string RcloneProtocol::createCheckCommandStatusCommand(long long jobId) {
  return std::string("{ \"jobid\": ") + std::to_string(jobId) + " }";
}

void RcloneProtocol::createInitRemoteCommand(const RcloneFolderConfig &config,
                                             json::Document &document) {
  if (config.remoteType == RcloneFolderConfig::RemoteType::GoogleDrive) {
    createGDriveRemoteCommand(config, document);
  } else if (config.remoteType == RcloneFolderConfig::RemoteType::Local) {
    createLocalRemoteCommand(config, document);
  } else {
    throw SqException("Unsupported remote type");
  }
}

void RcloneProtocol::createCheckFolderExistsCommand(
    const RcloneFolderConfig &config, json::Document &document) {
  auto &root = document.SetObject();
  auto fs = config.id + ":";
  root.AddMember(
      "fs",
      json::Value().SetString(fs.c_str(), fs.size(), document.GetAllocator()),
      document.GetAllocator());
  auto path = config.cloudPath.generic_string();
  root.AddMember("remote",
                 json::Value().SetString(path.c_str(), path.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
}

void RcloneProtocol::createMakeFolderCommand(const RcloneFolderConfig &config,
                                             json::Document &document) {
  auto &root = document.SetObject();
  auto fs = config.id + ":";
  root.AddMember(
      "fs",
      json::Value().SetString(fs.c_str(), fs.size(), document.GetAllocator()),
      document.GetAllocator());
  auto path = config.cloudPath.generic_string();
  root.AddMember("remote",
                 json::Value().SetString(path.c_str(), path.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
}

void RcloneProtocol::createListFilesCommand(const RcloneFolderConfig &config,
                                            json::Document &document) {
  auto &root = document.SetObject();
  auto fs = config.id + ":";
  root.AddMember(
      "fs",
      json::Value().SetString(fs.c_str(), fs.size(), document.GetAllocator()),
      document.GetAllocator());
  auto path = config.cloudPath.generic_string();
  root.AddMember("remote",
                 json::Value().SetString(path.c_str(), path.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
  json::Value opt(json::kObjectType);
  opt.AddMember("recurse", false, document.GetAllocator());
  opt.AddMember("noModTime", true, document.GetAllocator());
  opt.AddMember("filesOnly", true, document.GetAllocator());
  opt.AddMember("showEncrypted", false, document.GetAllocator());
  opt.AddMember("showOrigIDs", false, document.GetAllocator());
  opt.AddMember("noMimeType", true, document.GetAllocator());
  opt.AddMember("metadata", true, document.GetAllocator());
  root.AddMember("opt", opt, document.GetAllocator());
}

void RcloneProtocol::createUploadFileCommand(const RcloneFolderConfig &config,
                                             const fs::path &localFilePath,
                                             json::Document &document) {
  auto &root = document.SetObject();

  // This is controversial to the docs which state that we have to use "/" for
  // local paths. But it is taken from sources and experiments.
  // The documented way doesn't work.
  auto localPath = localFilePath.parent_path().generic_string();
  root.AddMember("srcFs",
                 json::Value().SetString(localPath.c_str(), localPath.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
  auto localFileName = localFilePath.filename().generic_string();
  root.AddMember("srcRemote",
                 json::Value().SetString(localFileName.c_str(),
                                         localFileName.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());

  auto dstFs = config.id + ":";
  root.AddMember("dstFs",
                 json::Value().SetString(dstFs.c_str(), dstFs.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
  auto remotePath =
      (config.cloudPath / localFilePath.filename()).generic_string();
  root.AddMember("dstRemote",
                 json::Value().SetString(remotePath.c_str(), remotePath.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
}

void RcloneProtocol::createDownloadFileCommand(
    const RcloneFolderConfig &config, const std::string &file,
    const std::filesystem::path &destination, json::Document &document) {
  auto &root = document.SetObject();

  auto srcFs = config.id + ":";
  root.AddMember("srcFs",
                 json::Value().SetString(srcFs.c_str(), srcFs.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
  auto srcFile = (config.cloudPath / file).generic_string();
  root.AddMember("srcRemote",
                 json::Value().SetString(srcFile.c_str(), srcFile.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());

  // This is controversial to the docs which state that we have to use "/" for
  // local paths. But it is taken from sources and experiments.
  // The documented way doesn't work.
  auto destPath = destination.generic_string();
  root.AddMember("dstFs",
                 json::Value().SetString(destPath.c_str(), destPath.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
  root.AddMember("dstRemote",
                 json::Value().SetString(file.c_str(), file.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
}

void RcloneProtocol::createGDriveRemoteCommand(const RcloneFolderConfig &config,
                                               json::Document &document) {
  auto &root = document.SetObject();
  root.AddMember("type", "drive", document.GetAllocator());
  root.AddMember("name",
                 json::Value().SetString(config.id.c_str(), config.id.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
  json::Value parameters(json::kObjectType);
  parameters.AddMember("client_id", "", document.GetAllocator());
  parameters.AddMember("client_secret", "", document.GetAllocator());
  parameters.AddMember("config_is_local", true, document.GetAllocator());
  parameters.AddMember("description", "Syqueen remote",
                       document.GetAllocator());
  parameters.AddMember("skip_gdocs", true, document.GetAllocator());
  parameters.AddMember("scope", "drive.file", document.GetAllocator());
  parameters.AddMember("skip_checksum_gphotos", true, document.GetAllocator());
  // Shared and team drives are not supported atm
  parameters.AddMember("config_change_team_drive", false,
                       document.GetAllocator());
  root.AddMember("parameters", parameters, document.GetAllocator());

  json::Value opt(json::kObjectType);
  opt.AddMember("obscure", true, document.GetAllocator());
  opt.AddMember("noOutput", true, document.GetAllocator());
  opt.AddMember("nonInteractive", true, document.GetAllocator());
  root.AddMember("opt", opt, document.GetAllocator());
}

void RcloneProtocol::createLocalRemoteCommand(const RcloneFolderConfig &config,
                                              json::Document &document) {
  auto &root = document.SetObject();
  root.AddMember("type", "local", document.GetAllocator());
  root.AddMember("name",
                 json::Value().SetString(config.id.c_str(), config.id.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
  json::Value parameters(json::kObjectType);
  parameters.AddMember("description", "Syqueen remote",
                       document.GetAllocator());
  root.AddMember("parameters", parameters, document.GetAllocator());

  json::Value opt(json::kObjectType);
  opt.AddMember("obscure", true, document.GetAllocator());
  opt.AddMember("noOutput", true, document.GetAllocator());
  opt.AddMember("nonInteractive", true, document.GetAllocator());
  root.AddMember("opt", opt, document.GetAllocator());
}

} // namespace synqueen::cloud
