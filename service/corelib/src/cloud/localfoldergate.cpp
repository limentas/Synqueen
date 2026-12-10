#include "localfoldergate.hpp"

#include "utils/exceptions.hpp"
#include "utils/logger.hpp"

#include <fstream>
#include <sstream>

namespace chrono = std::chrono;
namespace fs = std::filesystem;

namespace synqueen::cloud {

corral::Task<void> LocalFolderGate::shutdown() { return corral::noop(); }

corral::Task<void>
LocalFolderGate::connectCloud(const CloudDestinationConfig &config) {
  // No initialization needed for local folder
  co_return;
}

corral::Task<void>
LocalFolderGate::disconnectCloud(const CloudDestinationConfig &config) {
  // No teardown needed for local folder
  co_return;
}

corral::Task<bool>
LocalFolderGate::doesFileExist(const CloudDestinationConfig &config,
                               const std::string &fileName) {
  try {
    return corral::just(fs::exists(config.cloudPath / fileName) &&
                        fs::is_regular_file(config.cloudPath / fileName));
  } catch (const std::exception &e) {
    SPDLOG_ERROR("Failed to check if local file exists: {}", e.what());
    throw SqException("Failed to check if local file exists: " +
                      std::string(e.what()));
  }
}

corral::Task<bool>
LocalFolderGate::doesFolderExist(const CloudDestinationConfig &config) {
  try {
    return corral::just(fs::exists(config.cloudPath) &&
                        fs::is_directory(config.cloudPath));
  } catch (const std::exception &e) {
    SPDLOG_ERROR("Failed to check if local folder exists: {}", e.what());
    throw SqException("Failed to check if local folder exists: " +
                      std::string(e.what()));
  }
}

corral::Task<void> LocalFolderGate::setupEncryption(
    const CloudDestinationConfig & /*config*/,
    synqueen::utils::SecureString && /*password*/) {
  // No encryption is implemented for local folders
  co_return;
}

corral::Task<void>
LocalFolderGate::initFolder(const CloudDestinationConfig &config) {
  try {
    if (fs::exists(config.cloudPath)) {
      SPDLOG_ERROR("Local folder already exists: {}",
                   config.cloudPath.string());
      throw SqAlreadyExists("Local folder already exists: " +
                            config.cloudPath.string());
    }
    fs::create_directories(config.cloudPath);
  } catch (const std::exception &e) {
    SPDLOG_ERROR("Failed to create local folder: {}", e.what());
    throw SqException("Failed to create local folder: " +
                      std::string(e.what()));
  }
  co_return;
}

corral::Task<FileDetailsByFileName>
LocalFolderGate::listFiles(const CloudDestinationConfig &config,
                           std::list<std::string> extensions) {
  SPDLOG_INFO("Listing patch files in local folder: {}",
              config.cloudPath.string());
  try {
    FileDetailsByFileName fileList;
    for (const auto &entry : fs::directory_iterator(config.cloudPath)) {
      if (entry.is_regular_file()) {
        if (!extensions.empty() &&
            std::find_if(extensions.begin(), extensions.end(),
                         [&entry](const std::string &e) {
                           return entry.path().string().ends_with(e);
                         }) == extensions.end()) {
          continue;
        }
        FileDetails fileDetails{.fileName = entry.path().filename().string(),
                                .fileSize = entry.file_size()};
        fileList.insert_or_assign(fileDetails.fileName, fileDetails);
      }
    }
    return corral::just(fileList);

  } catch (const std::exception &e) {
    SPDLOG_ERROR("Failed to list patch files in local folder: {}", e.what());
    throw SqException("Failed to list patch files in local folder: " +
                      std::string(e.what()));
  }
}

corral::Task<std::string>
LocalFolderGate::readFile(const CloudDestinationConfig &config,
                          const std::string &fileName) {
  SPDLOG_INFO("Reading patch file from local folder: {}",
              (config.cloudPath / fileName).string());
  try {
    std::ifstream file(config.cloudPath / fileName, std::ios::binary);
    if (!file.is_open()) {
      throw SqException("Failed to open patch file: " + fileName);
    }
    std::ostringstream contents;
    contents << file.rdbuf();
    return corral::just(contents.str());
  } catch (const std::exception &e) {
    SPDLOG_ERROR("Failed to read patch file {} from local folder: {}", fileName,
                 e.what());
    throw SqException("Failed to read patch file " + fileName +
                      " from local folder: " + std::string(e.what()));
  }
}

corral::Task<void>
LocalFolderGate::writeFile(const CloudDestinationConfig &config,
                           const std::filesystem::path &filePath,
                           const std::string_view &content) {
  SPDLOG_INFO("Writing patch file to local folder: {}",
              (config.cloudPath / filePath).string());
  try {
    std::ofstream file(config.cloudPath / filePath, std::ios::binary);
    if (!file.is_open()) {
      throw SqException("Failed to open patch file for writing: " +
                        filePath.string());
    }
    file.write(content.data(), static_cast<std::streamsize>(content.size()));
    return corral::noop();
  } catch (const std::exception &e) {
    SPDLOG_ERROR("Failed to write patch file {} to local folder: {}",
                 filePath.string(), e.what());
    throw SqException("Failed to write patch file " + filePath.string() +
                      " to local folder: " + std::string(e.what()));
  }
}

corral::Task<void>
LocalFolderGate::uploadFiles(const CloudDestinationConfig &config,
                             const std::list<fs::path> &files) {
  // We don't care here about integrity
  SPDLOG_INFO("Uploading patch files to local folder: {}",
              config.cloudPath.string());
  for (const auto &file : files) {
    try {
      fs::copy(file, config.cloudPath / file.filename(),
               fs::copy_options::update_existing);
    } catch (const std::exception &e) {
      SPDLOG_ERROR("Failed to upload patch file {} to local folder: {}",
                   file.string(), e.what());
      throw SqException("Failed to upload patch file " + file.string() +
                        " to local folder: " + std::string(e.what()));
    }
  }
  return corral::noop();
}

corral::Task<std::list<fs::path>>
LocalFolderGate::downloadFiles(const CloudDestinationConfig &config,
                               const std::list<std::string> &files,
                               const fs::path &destination) {
  // We don't care here about integrity
  std::list<fs::path> result;
  SPDLOG_INFO("Downloading patch files from local folder: {}",
              config.cloudPath.string());
  for (const auto &file : files) {
    auto dest = destination / file;
    try {
      fs::copy(config.cloudPath / file, dest,
               fs::copy_options::update_existing);
      result.push_back(dest);
    } catch (const std::exception &e) {
      SPDLOG_ERROR("Failed to download patch file {} from local folder: {}",
                   file, e.what());
      throw SqException("Failed to download patch file " + file +
                        " from local folder: " + std::string(e.what()));
    }
  }
  return corral::just(result);
}

} // namespace synqueen::cloud
