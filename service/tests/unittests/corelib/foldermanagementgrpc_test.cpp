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
  MOCK_METHOD(corral::Task<void>, addFolder, (std::filesystem::path),
              (override));
  MOCK_METHOD(corral::Task<void>, removeFolder, (std::filesystem::path),
              (override));
  MOCK_METHOD(corral::Task<void>, connectCloud, (cloud::CloudType), (override));
  MOCK_METHOD(corral::Task<void>, discardCloud, (), (override));
  MOCK_METHOD(corral::Task<IUiGateProvider::ExistentSubfolders>, checkCloudUsed,
              (), (override));
  MOCK_METHOD(corral::Task<bool>, tryUseExistentFolder,
              (std::optional<utils::SecureString>, std::filesystem::path),
              (override));
  MOCK_METHOD(corral::Task<void>, setupCloudFolder,
              (std::optional<utils::SecureString>, std::filesystem::path),
              (override));
  MOCK_METHOD(corral::Task<void>, stageCloudForFolder, (std::filesystem::path),
              (override));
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
