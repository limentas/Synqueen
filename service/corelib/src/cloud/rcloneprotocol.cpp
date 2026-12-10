#include "rcloneprotocol.hpp"

#include <format>
#include <fstream>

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
                                             const std::string &remoteName,
                                             json::Document &document) {
  if (config.cloudType == CloudType::GoogleDrive) {
    createGDriveRemoteCommand(config, remoteName, document);
  } else if (config.cloudType == CloudType::Local) {
    createLocalRemoteCommand(config, remoteName, document);
  } else {
    throw SqException("Unsupported remote type");
  }
}

void RcloneProtocol::createCreateCryptCommand(
    const RcloneFolderConfig &config, const std::string &encryptedRemoteName,
    const std::string &unencryptedRemoteName,
    synqueen::utils::SecureString &&password,
    synqueen::utils::SecureString &&password2, json::Document &document) {
  auto &root = document.SetObject();
  root.AddMember("name",
                 json::Value().SetString(encryptedRemoteName.c_str(),
                                         encryptedRemoteName.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
  root.AddMember("type", "crypt", document.GetAllocator());
  auto path = config.cloudPath.generic_string();
  json::Value parameters(json::kObjectType);
  // We point remote wrapper to root so that we can work with both remotes
  // equally
  auto remotePath = unencryptedRemoteName + ":";
  parameters.AddMember("remote",
                       json::Value().SetString(remotePath.c_str(),
                                               remotePath.size(),
                                               document.GetAllocator()),
                       document.GetAllocator());
  parameters.AddMember("filename_encryption", "off", document.GetAllocator());
  parameters.AddMember("directory_name_encryption", "false",
                       document.GetAllocator());
  parameters.AddMember("password",
                       json::Value().SetString(password.data(), password.size(),
                                               document.GetAllocator()),
                       document.GetAllocator());
  parameters.AddMember("password2",
                       json::Value().SetString(password2.data(),
                                               password2.size(),
                                               document.GetAllocator()),
                       document.GetAllocator());
  parameters.AddMember("filename_encoding", "base64", document.GetAllocator());
  parameters.AddMember("suffix", "none", document.GetAllocator());
  parameters.AddMember("description", "Synqueen crypt remote",
                       document.GetAllocator());
  root.AddMember("parameters", parameters, document.GetAllocator());
}

void RcloneProtocol::createGetFileInfoCommand(const RcloneFolderConfig &config,
                                              const std::string &remoteName,
                                              const std::string &subpath,
                                              json::Document &document) {
  auto &root = document.SetObject();
  auto fs = remoteName + ":";
  root.AddMember(
      "fs",
      json::Value().SetString(fs.c_str(), fs.size(), document.GetAllocator()),
      document.GetAllocator());
  auto path = (config.cloudPath / subpath).generic_string();
  root.AddMember("remote",
                 json::Value().SetString(path.c_str(), path.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
}

void RcloneProtocol::createMakeFolderCommand(const RcloneFolderConfig &config,
                                             const std::string &remoteName,
                                             json::Document &document) {
  auto &root = document.SetObject();
  auto fs = remoteName + ":";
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
                                            const std::string &remoteName,
                                            json::Document &document) {
  auto &root = document.SetObject();
  auto fs = remoteName + ":";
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

void RcloneProtocol::createReadFileCommand(const RcloneFolderConfig &config,
                                           const std::string &remoteName,
                                           const std::string &fileName,
                                           json::Document &document) {
  auto &root = document.SetObject();
  auto fs = remoteName + ":";
  root.AddMember(
      "fs",
      json::Value().SetString(fs.c_str(), fs.size(), document.GetAllocator()),
      document.GetAllocator());
  auto path = (config.cloudPath / fileName).generic_string();
  root.AddMember("remote",
                 json::Value().SetString(path.c_str(), path.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
}

void RcloneProtocol::createWriteFileCommand(
    const RcloneFolderConfig &config, const std::string &remoteName,
    const std::filesystem::path &filePath, const std::string_view &content,
    json::Document &document) {
  auto &root = document.SetObject();
  auto fs = remoteName + ":";
  root.AddMember(
      "fs",
      json::Value().SetString(fs.c_str(), fs.size(), document.GetAllocator()),
      document.GetAllocator());
  auto path = (config.cloudPath / filePath.parent_path()).generic_string();
  root.AddMember("remote",
                 json::Value().SetString(path.c_str(), path.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
  const auto multiPartRequestHeader =
      "POST / HTTP/1.1\r\n"
      "Content-Type: multipart/form-data; boundary=\"X-BOUNDARY-X\"\r\n"
      "Content-Length: {}\r\n"
      "\r\n";

  const auto mutliPartRequestBody =
      "--X-BOUNDARY-X\r\n"
      "Content-Disposition: form-data; name=\"file\"; filename=\"{}\"\r\n"
      "Content-Type: application/octet-stream\r\n"
      "\r\n"
      "{}\r\n"
      "--X-BOUNDARY-X--\r\n";
  auto body = std::format(mutliPartRequestBody,
                          filePath.filename().generic_string(), content);
  auto request = std::format(multiPartRequestHeader, body.size()) + body;
  root.AddMember("_request",
                 json::Value().SetString(request.c_str(), request.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
}

void RcloneProtocol::createUploadFileCommand(const RcloneFolderConfig &config,
                                             const std::string &remoteName,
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

  auto dstFs = remoteName + ":";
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
    const RcloneFolderConfig &config, const std::string &remoteName,
    const std::string &file, const std::filesystem::path &destination,
    json::Document &document) {
  auto &root = document.SetObject();

  auto srcFs = remoteName + ":";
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
                                               const std::string &remoteName,
                                               json::Document &document) {
  auto &root = document.SetObject();
  root.AddMember("type", "drive", document.GetAllocator());
  root.AddMember("name",
                 json::Value().SetString(remoteName.c_str(), remoteName.size(),
                                         document.GetAllocator()),
                 document.GetAllocator());
  json::Value parameters(json::kObjectType);
  parameters.AddMember("client_id", "", document.GetAllocator());
  parameters.AddMember("client_secret", "", document.GetAllocator());
  parameters.AddMember("config_is_local", true, document.GetAllocator());
  parameters.AddMember("description", "Syqueen remote",
                       document.GetAllocator());
  parameters.AddMember("skip_gdocs", true, document.GetAllocator());
  // drive.appfolder scope lets rclone work in a hidden from Web UI app folder
  // The limitation here is that this folder will be cleared
  // So we use `drive.file` instead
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
                                              const std::string &remoteName,
                                              json::Document &document) {
  auto &root = document.SetObject();
  root.AddMember("type", "local", document.GetAllocator());
  root.AddMember("name",
                 json::Value().SetString(remoteName.c_str(), remoteName.size(),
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
