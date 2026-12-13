#include "corelib/src/uigate/foldermanagementgrpc.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

using namespace testing;
using namespace std;
using namespace std::string_literals;
using namespace synqueen;
using namespace grpc;

class MockUiGateProvider : public IUiGateProvider {
public:
  MOCK_METHOD(ListFolders, listFolders, (), (const, override));
  MOCK_METHOD(corral::Task<void>, addFolder, (std::filesystem::path path),
              (override));
  MOCK_METHOD(corral::Task<void>, removeFolder, (std::filesystem::path path),
              (override));
  MOCK_METHOD(corral::Task<void>, connectCloud,
              (cloud::CloudType type, std::filesystem::path cloudPath),
              (override));
  MOCK_METHOD(corral::Task<void>, discardCloud, (), (override));
  MOCK_METHOD(corral::Task<IUiGateProvider::ExistentSubfolders>, checkCloudUsed,
              (), (override));
  MOCK_METHOD(corral::Task<bool>, tryDecryptCloud,
              (utils::SecureString && password), (override));
  MOCK_METHOD(corral::Task<void>, setupCloudStructure,
              (std::optional<utils::SecureString>), (override));
  MOCK_METHOD(corral::Task<void>, stageCloudForFolder,
              (std::filesystem::path path), (override));
};

TEST(FolderManagementGrpcTest, CtorDtor) {
  MockUiGateProvider mockProvider;
  FolderManagementGrpc grpc(mockProvider);
}

class FolderManagementGrpcProxy : public FolderManagementGrpc {
public:
  FolderManagementGrpcProxy(IUiGateProvider &provider)
      : FolderManagementGrpc(provider) {}

  using FolderManagementGrpc::AddFolder;
  using FolderManagementGrpc::ListFolders;
  using FolderManagementGrpc::RemoveFolder;
};
