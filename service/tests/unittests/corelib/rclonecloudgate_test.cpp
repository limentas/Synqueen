
#include "cloud/rclonecloudgate.hpp"
#include "gtestprinters.hpp"
#include "testutils.hpp"
#include "utils/continuationscheduler.hpp"
#include "utils/corraleventlooptraits.hpp"
#include "utils/scopeguard.hpp"
#include "utils/standardpaths.hpp"

#include <fstream>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

using namespace testing;
using namespace std;
using namespace std::string_literals;
using namespace synqueen;
using namespace synqueen::cloud;
using namespace synqueen::utils;

class RcloneCloudGateTest : public testing::Test {
protected:
  void SetUp() override { StandardPaths::initializeInTemp("Synqueen-test"); }
  void TearDown() override { cleanupAppFolders(); }
};

TEST_F(RcloneCloudGateTest, Shutdown) {
  auto l = new uv_loop_t();
  auto result = uv_loop_init(l);
  EXPECT_EQ(result, 0);
  auto loop = LoopPtr(l, deleteLoop);
  corral::run(*loop, [&loop]() -> corral::Task<void> {
    RcloneCloudGate rcloneCloudGate(*loop);
    co_await rcloneCloudGate.shutdown();
    co_return;
  });
}

TEST_F(RcloneCloudGateTest, AuthLocalFolderDestination) {
  auto l = new uv_loop_t();
  auto result = uv_loop_init(l);
  EXPECT_EQ(result, 0);
  auto loop = LoopPtr(l, deleteLoop);
  corral::run(*loop, [&loop]() -> corral::Task<void> {
    ContinuationScheduler::initialize(*loop);
    RcloneCloudGate rcloneCloudGate(*loop);
    RcloneFolderConfig config("id", StandardPaths::getTempPath());
    config.cloudType = CloudType::Local;
    co_await rcloneCloudGate.connectCloud(config);
    co_await rcloneCloudGate.shutdown();
    co_return;
  });
}

TEST_F(RcloneCloudGateTest, DoesFolderExist) {
  auto l = new uv_loop_t();
  auto result = uv_loop_init(l);
  EXPECT_EQ(result, 0);
  auto loop = LoopPtr(l, deleteLoop);
  // local remote root is set to working path and there is no way to do
  // something in an upper folder
  uv_chdir(StandardPaths::getTempPath().string().c_str());
  // Just to not hold the temp dir from removing
  SQ_DEFER(uv_chdir("/"));
  corral::run(*loop, [&loop]() -> corral::Task<void> {
    ContinuationScheduler::initialize(*loop);
    RcloneCloudGate rcloneCloudGate(*loop);
    RcloneFolderConfig config("id", StandardPaths::getTempPath());
    config.cloudType = CloudType::Local;
    config.cloudPath = fs::path("synqueen") / "id";
    co_await rcloneCloudGate.connectCloud(config);

    // Initially, the folder should not exist
    auto exists = co_await rcloneCloudGate.doesFolderExist(config);
    EXPECT_FALSE(exists);

    // Now create the folder
    fs::create_directories(StandardPaths::getTempPath() / config.cloudPath);
    exists = co_await rcloneCloudGate.doesFolderExist(config);
    EXPECT_TRUE(exists);

    // Try an non-existent subfolder
    config.cloudPath = fs::path("synqueen") / "id" / "nonexistent";
    exists = co_await rcloneCloudGate.doesFolderExist(config);
    EXPECT_FALSE(exists);

    // Try a subfolder of non-existent path
    config.cloudPath = fs::path("nonexistent") / "nonexistent" / "subfolder";
    exists = co_await rcloneCloudGate.doesFolderExist(config);
    EXPECT_FALSE(exists);

    // Try a file
    auto testFilePath = StandardPaths::getTempPath() / fs::path("synqueen") /
                        "id" / "test.patch";
    std::ofstream(testFilePath) << "test content";
    config.cloudPath = fs::path("synqueen") / "id" / "test.patch";
    exists = co_await rcloneCloudGate.doesFolderExist(config);
    EXPECT_FALSE(exists);

    co_await rcloneCloudGate.shutdown();
    co_return;
  });
}

TEST_F(RcloneCloudGateTest, DoesFileExist) {
  auto l = new uv_loop_t();
  auto result = uv_loop_init(l);
  EXPECT_EQ(result, 0);
  auto loop = LoopPtr(l, deleteLoop);
  // local remote root is set to working path and there is no way to do
  // something in an upper folder
  uv_chdir(StandardPaths::getTempPath().string().c_str());
  // Just to not hold the temp dir from removing
  SQ_DEFER(uv_chdir("/"));
  corral::run(*loop, [&loop]() -> corral::Task<void> {
    ContinuationScheduler::initialize(*loop);
    RcloneCloudGate rcloneCloudGate(*loop);
    RcloneFolderConfig config("id", StandardPaths::getTempPath());
    config.cloudType = CloudType::Local;
    config.cloudPath = fs::path("synqueen") / "id";
    co_await rcloneCloudGate.connectCloud(config);

    // Initially, the file should not exist
    auto exists = co_await rcloneCloudGate.doesFileExist(config, "test.patch");
    EXPECT_FALSE(exists);

    // Now create the file
    fs::create_directories(StandardPaths::getTempPath() / config.cloudPath);
    std::ofstream(StandardPaths::getTempPath() / config.cloudPath /
                  "test.patch")
        << "test content";
    exists = co_await rcloneCloudGate.doesFileExist(config, "test.patch");
    EXPECT_TRUE(exists);

    // Try an non-existent file
    exists =
        co_await rcloneCloudGate.doesFileExist(config, "nonexistent.patch");
    EXPECT_FALSE(exists);

    // Try a folder
    fs::create_directories(StandardPaths::getTempPath() / config.cloudPath /
                           "subfolder");
    exists = co_await rcloneCloudGate.doesFileExist(config, "subfolder");
    EXPECT_FALSE(exists);

    co_await rcloneCloudGate.shutdown();
    co_return;
  });
}

TEST_F(RcloneCloudGateTest, InitFolder) {
  auto l = new uv_loop_t();
  auto result = uv_loop_init(l);
  EXPECT_EQ(result, 0);
  auto loop = LoopPtr(l, deleteLoop);
  // local remote root is set to working path and there is no way to do
  // something in an upper folder
  uv_chdir(StandardPaths::getTempPath().string().c_str());
  // Just to not hold the temp dir from removing
  SQ_DEFER(uv_chdir("/"));
  corral::run(*loop, [&loop]() -> corral::Task<void> {
    ContinuationScheduler::initialize(*loop);
    RcloneCloudGate rcloneCloudGate(*loop);
    RcloneFolderConfig config("id", StandardPaths::getTempPath());
    config.cloudType = CloudType::Local;
    config.cloudPath = fs::path("synqueen") / "id";
    co_await rcloneCloudGate.connectCloud(config);
    co_await rcloneCloudGate.initFolder(config);
    auto exists = co_await rcloneCloudGate.doesFolderExist(config);
    EXPECT_TRUE(exists);

    co_await rcloneCloudGate.shutdown();
    co_return;
  });
}

TEST_F(RcloneCloudGateTest, ListFiles) {
  auto l = new uv_loop_t();
  auto result = uv_loop_init(l);
  EXPECT_EQ(result, 0);
  auto loop = LoopPtr(l, deleteLoop);
  // local remote root is set to working path and there is no way to do
  // something in an upper folder
  uv_chdir(StandardPaths::getTempPath().string().c_str());
  // Just to not hold the temp dir from removing
  SQ_DEFER(uv_chdir("/"));
  corral::run(*loop, [&loop]() -> corral::Task<void> {
    ContinuationScheduler::initialize(*loop);
    RcloneCloudGate rcloneCloudGate(*loop);
    RcloneFolderConfig config("id", StandardPaths::getTempPath());
    config.cloudType = CloudType::Local;
    config.cloudPath = fs::path("synqueen") / "id";
    co_await rcloneCloudGate.connectCloud(config);
    co_await rcloneCloudGate.initFolder(config);

    auto files = co_await rcloneCloudGate.listFiles(config, {".patch"});
    EXPECT_TRUE(files.empty());

    // Create test files in the cloud folder
    auto testFilePath1 =
        StandardPaths::getTempPath() / config.cloudPath / "test.patch";
    std::ofstream(testFilePath1) << "test content";

    auto testFilePath2 =
        StandardPaths::getTempPath() / config.cloudPath / "another_test2.patch";
    std::ofstream(testFilePath2) << "some another test content";

    // Non matching file extension
    std::ofstream(StandardPaths::getTempPath() / config.cloudPath /
                  "test.patch.temp")
        << "test content";

    files = co_await rcloneCloudGate.listFiles(config, {".patch"});
    EXPECT_THAT(files, SizeIs(2));
    EXPECT_THAT(files, Contains(Key("test.patch")));
    EXPECT_THAT(files, Contains(Key("another_test2.patch")));
    EXPECT_EQ(files["test.patch"].fileName, "test.patch");
    EXPECT_EQ(files["test.patch"].fileSize,
              std::filesystem::file_size(testFilePath1));
    EXPECT_EQ(files["another_test2.patch"].fileName, "another_test2.patch");
    EXPECT_EQ(files["another_test2.patch"].fileSize,
              std::filesystem::file_size(testFilePath2));

    // Non-existent remote
    RcloneFolderConfig nonExistentRemoteConfig("nonexistent",
                                               StandardPaths::getTempPath());
    nonExistentRemoteConfig.cloudType = CloudType::Local;
    nonExistentRemoteConfig.cloudPath = fs::path("synqueen") / "nonexistent";
    EXPECT_THROW(
        {
          auto nonExistentExists =
              co_await rcloneCloudGate.doesFolderExist(nonExistentRemoteConfig);
          (void)nonExistentExists;
        },
        SqException);

    co_await rcloneCloudGate.shutdown();
    co_return;
  });
}

TEST_F(RcloneCloudGateTest, ReadFile) {
  auto l = new uv_loop_t();
  auto result = uv_loop_init(l);
  EXPECT_EQ(result, 0);
  auto loop = LoopPtr(l, deleteLoop);
  uv_chdir(StandardPaths::getTempPath().string().c_str());
  SQ_DEFER(uv_chdir("/"));
  corral::run(*loop, [&loop]() -> corral::Task<void> {
    ContinuationScheduler::initialize(*loop);
    RcloneCloudGate rcloneCloudGate(*loop);
    RcloneFolderConfig config("id", StandardPaths::getTempPath());
    config.cloudType = CloudType::Local;
    config.cloudPath = fs::path("synqueen") / "id";
    co_await rcloneCloudGate.connectCloud(config);
    co_await rcloneCloudGate.initFolder(config);

    auto testFilePath = StandardPaths::getTempPath() / "test.patch";
    std::ofstream(testFilePath) << "test content";

    co_await rcloneCloudGate.uploadFiles(config, {testFilePath});
    auto content = co_await rcloneCloudGate.readFile(config, "test.patch");
    EXPECT_EQ(content, readAll(testFilePath));

    // Try reading a non-existent file
    EXPECT_THROW(
        {
          auto content =
              co_await rcloneCloudGate.readFile(config, "nonexistent.patch");
          (void)content;
        },
        SqException);

    co_await rcloneCloudGate.shutdown();
    co_return;
  });
}

TEST_F(RcloneCloudGateTest, WriteFile) {
  auto l = new uv_loop_t();
  auto result = uv_loop_init(l);
  EXPECT_EQ(result, 0);
  auto loop = LoopPtr(l, deleteLoop);
  uv_chdir(StandardPaths::getTempPath().string().c_str());
  SQ_DEFER(uv_chdir("/"));
  corral::run(*loop, [&loop]() -> corral::Task<void> {
    ContinuationScheduler::initialize(*loop);
    RcloneCloudGate rcloneCloudGate(*loop);
    RcloneFolderConfig config("id", StandardPaths::getTempPath());
    config.cloudType = CloudType::Local;
    config.cloudPath = fs::path("synqueen") / "id";
    co_await rcloneCloudGate.connectCloud(config);
    co_await rcloneCloudGate.initFolder(config);

    auto testFilePath = StandardPaths::getTempPath() / "test_write.patch";
    std::ofstream(testFilePath) << "test write content";

    co_await rcloneCloudGate.writeFile(config, testFilePath.filename(),
                                       "test write content");
    auto content =
        co_await rcloneCloudGate.readFile(config, "test_write.patch");
    EXPECT_EQ(content, readAll(testFilePath));

    co_await rcloneCloudGate.shutdown();
    co_return;
  });
}

TEST_F(RcloneCloudGateTest, UploadFiles) {
  auto l = new uv_loop_t();
  auto result = uv_loop_init(l);
  EXPECT_EQ(result, 0);
  auto loop = LoopPtr(l, deleteLoop);
  // local remote root is set to working path and there is no way to do
  // something in an upper folder
  uv_chdir(StandardPaths::getTempPath().string().c_str());
  // Just to not hold the temp dir from removing
  SQ_DEFER(uv_chdir("/"));
  corral::run(*loop, [&loop]() -> corral::Task<void> {
    ContinuationScheduler::initialize(*loop);
    RcloneCloudGate rcloneCloudGate(*loop);
    RcloneFolderConfig config("id", StandardPaths::getTempPath());
    config.cloudType = CloudType::Local;
    config.cloudPath = fs::path("synqueen") / "id";
    co_await rcloneCloudGate.connectCloud(config);
    co_await rcloneCloudGate.initFolder(config);

    auto files = co_await rcloneCloudGate.listFiles(config, {".patch"});
    EXPECT_TRUE(files.empty());

    // Create test files in the temp folder
    auto testFilePath1 = StandardPaths::getTempPath() / "test.patch";
    std::ofstream(testFilePath1) << "test content";

    auto testFilePath2 = StandardPaths::getTempPath() / "another_test2.patch";
    std::ofstream(testFilePath2) << "some another test content";

    co_await rcloneCloudGate.uploadFiles(config,
                                         {testFilePath1, testFilePath2});
    auto uploadedFiles = co_await rcloneCloudGate.listFiles(config, {".patch"});
    EXPECT_THAT(uploadedFiles, SizeIs(2));
    EXPECT_THAT(uploadedFiles, Contains(Key("test.patch")));
    EXPECT_THAT(uploadedFiles, Contains(Key("another_test2.patch")));
    EXPECT_EQ(uploadedFiles["test.patch"].fileName, "test.patch");
    EXPECT_EQ(uploadedFiles["test.patch"].fileSize,
              std::filesystem::file_size(testFilePath1));
    EXPECT_EQ(uploadedFiles["another_test2.patch"].fileName,
              "another_test2.patch");
    EXPECT_EQ(uploadedFiles["another_test2.patch"].fileSize,
              std::filesystem::file_size(testFilePath2));

    // Compare files content
    auto remotePath = StandardPaths::getTempPath() / config.cloudPath;
    EXPECT_EQ(readAll(remotePath / "test.patch"), readAll(testFilePath1));
    EXPECT_EQ(readAll(remotePath / "another_test2.patch"),
              readAll(testFilePath2));

    // Try upload non-existent file
    auto nonExistentFilePath =
        StandardPaths::getTempPath() / "non_existent.patch";
    EXPECT_THROW(
        {
          co_await rcloneCloudGate.uploadFiles(config, {nonExistentFilePath});
        },
        SqException);

    // Try upload to non-existent remote
    RcloneFolderConfig nonExistentRemoteConfig("non_existent_id",
                                               StandardPaths::getTempPath());
    nonExistentRemoteConfig.cloudType = CloudType::Local;
    nonExistentRemoteConfig.cloudPath =
        fs::path("synqueen") / "non_existent_id";
    EXPECT_THROW(
        {
          co_await rcloneCloudGate.uploadFiles(nonExistentRemoteConfig,
                                               {testFilePath1});
        },
        SqException);

    co_await rcloneCloudGate.shutdown();
    co_return;
  });
}

TEST_F(RcloneCloudGateTest, DownloadFiles) {
  auto l = new uv_loop_t();
  auto result = uv_loop_init(l);
  EXPECT_EQ(result, 0);
  auto loop = LoopPtr(l, deleteLoop);
  // local remote root is set to working path and there is no way to do
  // something in an upper folder
  uv_chdir(StandardPaths::getTempPath().string().c_str());
  // Just to not hold the temp dir from removing
  SQ_DEFER(uv_chdir("/"));
  corral::run(*loop, [&loop]() -> corral::Task<void> {
    ContinuationScheduler::initialize(*loop);
    RcloneCloudGate rcloneCloudGate(*loop);
    RcloneFolderConfig config("id", StandardPaths::getTempPath());
    config.cloudType = CloudType::Local;
    config.cloudPath = fs::path("synqueen") / "id";
    co_await rcloneCloudGate.connectCloud(config);
    co_await rcloneCloudGate.initFolder(config);

    // Create test files in remote folder
    auto remoteFolder = StandardPaths::getTempPath() / "synqueen" / "id";
    auto testFilePath1 = remoteFolder / "test.patch";
    std::ofstream(testFilePath1) << "test content";

    auto testFilePath2 = remoteFolder / "another_test2.patch";
    std::ofstream(testFilePath2) << "some another test content";

    // Make sure we did this correctly
    auto files = co_await rcloneCloudGate.listFiles(config, {".patch"});
    EXPECT_FALSE(files.empty());

    co_await rcloneCloudGate.downloadFiles(
        config, {"test.patch", "another_test2.patch"},
        StandardPaths::getTempPath());

    // Make sure the files were downloaded correctly
    EXPECT_TRUE(fs::exists(StandardPaths::getTempPath() / "test.patch"));
    EXPECT_TRUE(
        fs::exists(StandardPaths::getTempPath() / "another_test2.patch"));

    // Compare files content
    EXPECT_EQ(readAll(StandardPaths::getTempPath() / "test.patch"),
              readAll(testFilePath1));
    EXPECT_EQ(readAll(StandardPaths::getTempPath() / "another_test2.patch"),
              readAll(testFilePath2));

    // Test error paths
    // requesting a non-existent remote file
    EXPECT_THROW(
        {
          co_await rcloneCloudGate.downloadFiles(config,
                                                 {"non_existent_file.patch"},
                                                 StandardPaths::getTempPath());
        },
        SqException);
    // using a non-existent remote config
    EXPECT_THROW(
        {
          RcloneFolderConfig invalidConfig("invalid_id",
                                           StandardPaths::getTempPath());
          invalidConfig.cloudType = CloudType::Local;
          invalidConfig.cloudPath = fs::path("synqueen") / "invalid_id";
          co_await rcloneCloudGate.downloadFiles(invalidConfig, {"test.patch"},
                                                 StandardPaths::getTempPath());
        },
        SqException);
    // cannot create destination folder
    EXPECT_THROW(
        {
          RcloneFolderConfig validConfig("id", StandardPaths::getTempPath());
          validConfig.cloudType = CloudType::Local;
          validConfig.cloudPath = fs::path("synqueen") / "id";
          co_await rcloneCloudGate.downloadFiles(
              validConfig, {"test.patch"}, testFilePath1 / "subdir_of_a_file");
        },
        SqException);

    co_await rcloneCloudGate.shutdown();
    co_return;
  });
}

TEST_F(RcloneCloudGateTest, SetupEncryption) {
  auto l = new uv_loop_t();
  auto result = uv_loop_init(l);
  EXPECT_EQ(result, 0);
  auto loop = LoopPtr(l, deleteLoop);
  // local remote root is set to working path and there is no way to do
  // something in an upper folder
  uv_chdir(StandardPaths::getTempPath().string().c_str());
  // Just to not hold the temp dir from removing
  SQ_DEFER(uv_chdir("/"));
  corral::run(*loop, [&loop]() -> corral::Task<void> {
    ContinuationScheduler::initialize(*loop);
    RcloneCloudGate rcloneCloudGate(*loop);
    RcloneFolderConfig config("id", StandardPaths::getTempPath());
    config.cloudType = CloudType::Local;
    config.cloudPath = fs::path("synqueen") / "id";
    config.useEncryption = true;
    co_await rcloneCloudGate.connectCloud(config);
    co_await rcloneCloudGate.setupEncryption(config, SecureString("password"));
    // Try upload a file and then read it back
    fs::create_directories(StandardPaths::getTempPath() / config.cloudPath);
    auto originFilePath = StandardPaths::getTempPath() / "test.patch";
    std::ofstream(originFilePath) << "test content";
    co_await rcloneCloudGate.uploadFiles(config, {originFilePath});
    auto exists = co_await rcloneCloudGate.doesFileExist(config, "test.patch");
    EXPECT_TRUE(exists);

    // File name should not be encrypted
    auto filePath =
        StandardPaths::getTempPath() / config.cloudPath / "test.patch";
    EXPECT_TRUE(fs::exists(filePath));
    auto content = readAll(filePath);
    EXPECT_NE(content, "test content");
    EXPECT_THAT(content, StartsWith("RCLONE\0\0"));

    // Check list command
    auto files = co_await rcloneCloudGate.listFiles(config, {".patch"});
    EXPECT_THAT(files, SizeIs(1));
    EXPECT_THAT(files, Contains(Key("test.patch")));

    // Check download command
    auto downloadFolderPath = StandardPaths::getTempPath() / "download";
    co_await rcloneCloudGate.downloadFiles(config, {"test.patch"},
                                           downloadFolderPath);
    auto downloadedFilePath = downloadFolderPath / "test.patch";
    EXPECT_TRUE(fs::exists(downloadedFilePath));
    EXPECT_EQ(readAll(downloadedFilePath), readAll(originFilePath));

    // Let's try to setup another remote pointed to the same folder. It should
    // correctly take password2
    RcloneFolderConfig config2("id2", StandardPaths::getTempPath());
    config2.cloudType = CloudType::Local;
    config2.cloudPath = fs::path("synqueen") / "id";
    config2.useEncryption = true;
    co_await rcloneCloudGate.connectCloud(config2);
    co_await rcloneCloudGate.setupEncryption(config2, SecureString("password"));

    fs::remove(downloadedFilePath);
    EXPECT_FALSE(fs::exists(downloadedFilePath));
    co_await rcloneCloudGate.downloadFiles(config2, {"test.patch"},
                                           downloadFolderPath);
    EXPECT_TRUE(fs::exists(downloadedFilePath));
    EXPECT_EQ(readAll(downloadedFilePath), readAll(originFilePath));

    co_await rcloneCloudGate.shutdown();
    co_return;
  });
}
