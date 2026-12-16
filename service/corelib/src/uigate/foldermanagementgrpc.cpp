#include "foldermanagementgrpc.hpp"

#include "utils/exceptions.hpp"
#include "utils/securestring.hpp"
#include "utils/taskscheduler.hpp"

#include <grpcpp/server.h>
#include <grpcpp/server_builder.h>
#include <spdlog/spdlog.h>

using namespace grpc;
using namespace synqueen::cloud;
using namespace synqueen::utils;

namespace synqueen {

FolderManagementGrpc::FolderManagementGrpc(IUiGateProvider &provider)
    : provider(provider) {}

void FolderManagementGrpc::initialize(uv_loop_t &loop,
                                      corral::Nursery &nursery) {
  taskScheduler = std::make_unique<AsyncTaskScheduler>(loop, nursery);

  // TODO: make this configurable
  std::string server_address("127.0.0.1:50051");
  ServerBuilder builder;
  builder.AddListeningPort(server_address, InsecureServerCredentials());
  builder.RegisterService(this);
  server = builder.BuildAndStart();
  if (server == nullptr) {
    throw SqException("Failed to start gRPC server");
  }
  SPDLOG_INFO("Server listening on {}", server_address);
}

ServerUnaryReactor *FolderManagementGrpc::ListFolders(
    CallbackServerContext *context,
    const ::google::protobuf::Empty * /*request*/,
    ::synqueen::v1::ListFoldersResponse *response) {
  auto *reactor = context->DefaultReactor();
  taskScheduler->runInEventLoop([this, reactor, response]() {
    try {
      auto folders = provider.listFolders();
      for (const auto &folder : folders) {
        auto *f = response->mutable_folders()->Add();
        f->set_path(folder.path.string());
      }
      reactor->Finish(::grpc::Status::OK);
    } catch (const SqException &e) {
      SPDLOG_ERROR("Failed to list folders: {}", e.what());
      reactor->Finish(
          ::grpc::Status(::grpc::StatusCode::INTERNAL, "Internal error"));
    } catch (const std::exception &e) {
      SPDLOG_CRITICAL("Uncaught exception occurred in ListFolders task: {}",
                      e.what());
      reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                     "Unknown internal error"));
    }
  });
  return reactor;
}

ServerUnaryReactor *
FolderManagementGrpc::AddFolder(CallbackServerContext *context,
                                const ::synqueen::v1::AddFolderRequest *request,
                                ::google::protobuf::Empty *response) {
  auto *reactor = context->DefaultReactor();
  auto path = request->path();
  taskScheduler->runInEventLoopAsync([this, reactor, response,
                                      path]() -> corral::Task<void> {
    try {
      co_await provider.addFolder(std::filesystem::path(path));
      reactor->Finish(::grpc::Status::OK);
      co_return;
    } catch (const SqDoesNotExist &e) {
      SPDLOG_ERROR("Failed to add folder {}: {}", path, e.what());
      reactor->Finish(
          ::grpc::Status(::grpc::StatusCode::NOT_FOUND, "Folder not found"));
    } catch (const SqAlreadyUsed &e) {
      SPDLOG_ERROR("Failed to add folder {}: {}", path, e.what());
      reactor->Finish(::grpc::Status(::grpc::StatusCode::ALREADY_EXISTS,
                                     "Folder already used"));
    } catch (const SqPermissionDenied &e) {
      SPDLOG_ERROR("Failed to add folder {}: {}", path, e.what());
      reactor->Finish(::grpc::Status(::grpc::StatusCode::PERMISSION_DENIED,
                                     "Permission denied"));
    } catch (const SqNotADirectory &e) {
      SPDLOG_ERROR("Failed to add folder {}: {}", path, e.what());
      reactor->Finish(::grpc::Status(::grpc::StatusCode::FAILED_PRECONDITION,
                                     "Path is not a directory"));
    } catch (const SqException &e) {
      SPDLOG_ERROR("Failed to add folder {}: {}", path, e.what());
      reactor->Finish(
          ::grpc::Status(::grpc::StatusCode::INTERNAL, "Internal error"));
    } catch (const std::exception &e) {
      SPDLOG_CRITICAL("Uncaught exception occurred in AddFolder task: {}",
                      e.what());
      reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                     "Unknown internal error"));
    }
  });
  return reactor;
}

ServerUnaryReactor *FolderManagementGrpc::RemoveFolder(
    CallbackServerContext * /*context*/,
    const ::synqueen::v1::RemoveFolderRequest * /*request*/,
    ::google::protobuf::Empty * /*response*/) {
  // TODO: implement
  return nullptr;
}

ServerUnaryReactor *FolderManagementGrpc::ConnectCloud(
    CallbackServerContext *context,
    const ::synqueen::v1::ConnectCloudRequest *request,
    ::google::protobuf::Empty *response) {
  auto *reactor = context->DefaultReactor();
  auto cloudType = parseCloudType(request->cloudtype());
  if (cloudType == CloudType::Unspecified) {
    reactor->Finish(::grpc::Status(::grpc::StatusCode::INVALID_ARGUMENT,
                                   "Invalid cloud type"));
    return reactor;
  }
  taskScheduler->runInEventLoopAsync([this, reactor, response,
                                      cloudType]() -> corral::Task<void> {
    try {
      co_await provider.connectCloud(cloudType);
      reactor->Finish(::grpc::Status::OK);
      co_return;
    } catch (const SqException &e) {
      SPDLOG_ERROR("Failed to connect to cloud of type {}: {}",
                   static_cast<int>(cloudType), e.what());
      reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                     "Failed to connect to cloud"));
    } catch (const std::exception &e) {
      SPDLOG_CRITICAL("Uncaught exception occurred in ConnectCloud task: {}",
                      e.what());
      reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                     "Unknown internal error"));
    }
  });

  return reactor;
}

ServerUnaryReactor *FolderManagementGrpc::DiscardCloud(
    CallbackServerContext *context,
    const ::google::protobuf::Empty * /*request*/,
    ::google::protobuf::Empty *response) {
  auto *reactor = context->DefaultReactor();
  taskScheduler->runInEventLoopAsync([this, reactor,
                                      response]() -> corral::Task<void> {
    try {
      co_await provider.discardCloud();
      reactor->Finish(::grpc::Status::OK);
      co_return;
    } catch (const SqException &e) {
      SPDLOG_ERROR("Failed to discard cloud: {}", e.what());
      reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                     "Failed to discard cloud"));
    } catch (const std::exception &e) {
      SPDLOG_CRITICAL("Uncaught exception occurred in DiscardCloud task: {}",
                      e.what());
      reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                     "Unknown internal error"));
    }
  });

  return reactor;
}

ServerUnaryReactor *FolderManagementGrpc::CheckCloudUsed(
    CallbackServerContext *context,
    const ::google::protobuf::Empty * /*request*/,
    ::synqueen::v1::CheckCloudUsedResponse *response) {
  auto *reactor = context->DefaultReactor();
  taskScheduler->runInEventLoopAsync([this, reactor,
                                      response]() -> corral::Task<void> {
    try {
      auto subfolders = co_await provider.checkCloudUsed();
      for (const auto &folder : subfolders) {
        auto f = response->mutable_folders()->Add();
        f->set_path(folder.name);
        f->set_isencrypted(folder.encrypted);
      }
      reactor->Finish(::grpc::Status::OK);
      co_return;
    } catch (const SqException &e) {
      SPDLOG_ERROR("Failed to check cloud used: {}", e.what());
      reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                     "Failed to check cloud used"));
    } catch (const std::exception &e) {
      SPDLOG_CRITICAL("Uncaught exception occurred in CheckCloudUsed task: {}",
                      e.what());
      reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                     "Unknown internal error"));
    }
  });

  return reactor;
}

ServerUnaryReactor *FolderManagementGrpc::TryUseExistentFolder(
    CallbackServerContext *context,
    const ::synqueen::v1::TryUseExistentFolderRequest *request,
    ::synqueen::v1::TryUseExistentFolderResponse *response) {
  auto *reactor = context->DefaultReactor();
  auto secret = request->secret().empty()
                    ? std::nullopt
                    : std::optional<SecureString>(SecureString(
                          request->secret().data(), request->secret().size()));
  auto cloudPath = std::filesystem::path(request->cloudsubpath());
  taskScheduler->runInEventLoopAsync(
      [this, reactor, response, secret,
       cloudPath]() mutable -> corral::Task<void> {
        try {
          auto success = co_await provider.tryUseExistentFolder(
              std::move(secret), cloudPath);
          response->set_success(success);
          reactor->Finish(::grpc::Status::OK);
          co_return;
        } catch (const SqException &e) {
          SPDLOG_ERROR("Failed to try use existent folder: {}", e.what());
          reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                         "Failed to try use existent folder"));
        } catch (const std::exception &e) {
          SPDLOG_CRITICAL(
              "Uncaught exception occurred in TryUseExistentFolder task: {}",
              e.what());
          reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                         "Unknown internal error"));
        }
      });

  return reactor;
}

ServerUnaryReactor *FolderManagementGrpc::SetupCloudFolder(
    CallbackServerContext *context,
    const ::synqueen::v1::SetupCloudFolderRequest *request,
    ::google::protobuf::Empty *response) {
  auto *reactor = context->DefaultReactor();
  auto secret = request->secret().empty()
                    ? std::nullopt
                    : std::optional<SecureString>(SecureString(
                          request->secret().data(), request->secret().size()));
  auto cloudPath = std::filesystem::path(request->cloudsubpath());
  taskScheduler->runInEventLoopAsync(
      [this, reactor, response, secret,
       cloudPath]() mutable -> corral::Task<void> {
        try {
          co_await provider.setupCloudFolder(std::move(secret), cloudPath);
          reactor->Finish(::grpc::Status::OK);
          co_return;
        } catch (const SqException &e) {
          SPDLOG_ERROR("Failed to setup cloud folder: {}", e.what());
          reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                         "Failed to setup cloud folder"));
        } catch (const std::exception &e) {
          SPDLOG_CRITICAL(
              "Uncaught exception occurred in SetupCloudFolder task: {}",
              e.what());
          reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                         "Unknown internal error"));
        }
      });

  return reactor;
}

ServerUnaryReactor *FolderManagementGrpc::StageCloudForFolder(
    CallbackServerContext *context,
    const ::synqueen::v1::StageCloudRequest *request,
    ::google::protobuf::Empty *response) {
  auto *reactor = context->DefaultReactor();
  auto path = request->localpath();
  taskScheduler->runInEventLoopAsync(
      [this, reactor, response, path]() mutable -> corral::Task<void> {
        try {
          co_await provider.stageCloudForFolder(std::move(path));
          reactor->Finish(::grpc::Status::OK);
          co_return;
        } catch (const SqException &e) {
          SPDLOG_ERROR("Failed to stage cloud for folder: {}", e.what());
          reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                         "Failed to stage cloud for folder"));
        } catch (const std::exception &e) {
          SPDLOG_CRITICAL(
              "Uncaught exception occurred in StageCloudForFolder task: {}",
              e.what());
          reactor->Finish(::grpc::Status(::grpc::StatusCode::INTERNAL,
                                         "Unknown internal error"));
        }
      });
  return reactor;
}

CloudType
FolderManagementGrpc::parseCloudType(::synqueen::v1::CloudType cloudType) {
  switch (cloudType) {
  case ::synqueen::v1::CloudType::CLOUD_TYPE_LOCAL:
    return CloudType::Local;
  case ::synqueen::v1::CloudType::CLOUD_TYPE_GOOGLE_DRIVE:
    return CloudType::GoogleDrive;
  case ::synqueen::v1::CloudType::CLOUD_TYPE_ONEDRIVE:
    return CloudType::OneDrive;
  }
  SPDLOG_CRITICAL("Unknown cloud type: {}", static_cast<int>(cloudType));
  return CloudType::Unspecified;
}

} // namespace synqueen
