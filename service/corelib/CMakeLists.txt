cmake_minimum_required(VERSION 4.3)

project(synqueen-corelib)

find_package(gRPC CONFIG REQUIRED)

set(PROTO_FILES
  ../proto/service.proto
)

add_library(
  ${PROJECT_NAME}
  STATIC
  ${PROTO_FILES}
  include/corelib.hpp
  src/corelib.cpp
  src/settings.hpp
  src/settings.cpp
  src/settingsjsonschema.cpp
  src/synchronizer.hpp
  src/synchronizer.cpp
  src/precompiled.hpp
  src/foldermanager.hpp
  src/foldermanager.cpp
  src/patchstorage.hpp
  src/patchstorage.cpp
  src/cloud/cloudtypes.hpp
  src/cloud/icloudgate.hpp
  src/cloud/clouddestination.hpp
  src/cloud/clouddestination.cpp
  src/cloud/localfoldergate.hpp
  src/cloud/localfoldergate.cpp
  src/cloud/rclonecloudgate.hpp
  src/cloud/rclonecloudgate.cpp
  src/cloud/rclonerpc.hpp
  src/cloud/rclonerpc.cpp
  src/cloud/rcloneprotocol.hpp
  src/cloud/rcloneprotocol.cpp
  src/const.hpp
  src/patch/patchbackend.hpp
  src/patch/patchbackend.cpp
  src/patch/hgbackend.hpp
  src/patch/hgbackend.cpp
  src/patch/hgprotocol.hpp
  src/patch/hgprotocol.cpp
  src/patch/hgprocess.hpp
  src/patch/hgprocess.cpp
  src/watchers/basewatcher.hpp
  src/watchers/basewatcher.cpp
  src/watchers/timerwatcher.hpp
  src/watchers/timerwatcher.cpp
  include/utils/platform.hpp
  include/utils/compilerwarnings.hpp
  include/utils/standardpaths.hpp
  include/utils/utils.hpp
  include/utils/uvheader.hpp
  include/utils/uvutils.hpp
  include/utils/corralheader.hpp
  include/utils/corralutils.hpp
  include/utils/corraleventlooptraits.hpp
  include/utils/logger.hpp
  include/utils/stopwatch.hpp
  include/utils/exceptions.hpp
  include/utils/scopeguard.hpp
  include/utils/systeminfo.hpp
  include/utils/jsontypes.hpp
  include/utils/continuationscheduler.hpp
  include/utils/securestring.hpp
  src/utils/notifier.hpp
  src/utils/notifier.cpp
  src/utils/scopeguard.cpp
  src/utils/standardpaths.cpp
  src/utils/uvutils.cpp
  src/utils/utils.cpp
  src/utils/taskscheduler.hpp
  src/utils/taskscheduler.cpp
  src/utils/systeminfo.cpp
  src/utils/uuid.hpp
  src/utils/uuid.cpp
  src/utils/corralutils.cpp
  src/utils/continuationscheduler.cpp
  src/utils/securestring.cpp
  src/uigate/foldermanagementgrpc.hpp
  src/uigate/foldermanagementgrpc.cpp
  src/uigate/iuigateprovider.hpp
)

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src)

target_precompile_headers(${PROJECT_NAME} PRIVATE src/precompiled.hpp)

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_BINARY_DIR})

# Protobuf and gRPC libraries
target_link_libraries(${PROJECT_NAME}
  PUBLIC
  protobuf::libprotobuf gRPC::grpc++
)

set(PROTO_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(PROTO_IMPORT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../proto")

target_include_directories(${PROJECT_NAME} PUBLIC "${PROTO_BINARY_DIR}")

protobuf_generate(
  TARGET ${PROJECT_NAME}
  IMPORT_DIRS ${PROTO_IMPORT_DIRS}
  PROTOC_OUT_DIR "${PROTO_BINARY_DIR}")

protobuf_generate(
  TARGET ${PROJECT_NAME}
  LANGUAGE grpc
  GENERATE_EXTENSIONS .grpc.pb.h .grpc.pb.cc
  PLUGIN "protoc-gen-grpc=\$<TARGET_FILE:gRPC::grpc_cpp_plugin>"
  PLUGIN_OPTIONS allow_sync_server_api=false,allow_cq_api=false
  IMPORT_DIRS ${PROTO_IMPORT_DIRS}
  PROTOC_OUT_DIR "${PROTO_BINARY_DIR}")
