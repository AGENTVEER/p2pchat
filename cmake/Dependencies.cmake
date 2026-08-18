find_package(Boost REQUIRED COMPONENTS system)
find_package(unofficial-sodium CONFIG REQUIRED)
find_package(unofficial-sqlite3 CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(Protobuf CONFIG REQUIRED)

if(P2P_BUILD_TESTS)
    find_package(GTest CONFIG REQUIRED)
endif()
