# cmake/Dependencies.cmake
# Find and configure all external dependencies via vcpkg.
# All targets below are imported and should be linked with target_link_libraries().

find_package(Boost REQUIRED COMPONENTS system)
find_package(unofficial-sodium REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(spdlog REQUIRED)
find_package(protobuf REQUIRED)
find_package(GTest REQUIRED)
find_package(nlohmann_json REQUIRED)

# Convenience alias so code can use Sodium::sodium
if(NOT TARGET Sodium::sodium)
    add_library(Sodium::sodium ALIAS unofficial-sodium::sodium)
endif()

message(STATUS "Boost version: ${Boost_VERSION}")
message(STATUS "Protobuf version: ${protobuf_VERSION}")
message(STATUS "spdlog version: ${spdlog_VERSION}")
message(STATUS "SQLite3 version: ${SQLite3_VERSION}")
