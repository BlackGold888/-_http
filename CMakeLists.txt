cmake_minimum_required(VERSION 3.16)
project(auth_register_service LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Threads REQUIRED)
find_package(Boost REQUIRED COMPONENTS system)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)

find_package(libpqxx CONFIG QUIET)
if(TARGET libpqxx::pqxx)
    set(PQXX_TARGET libpqxx::pqxx)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(pqxx REQUIRED IMPORTED_TARGET libpqxx)
    set(PQXX_TARGET PkgConfig::pqxx)
endif()

find_package(unofficial-sodium CONFIG QUIET)
if(TARGET unofficial-sodium::sodium)
    set(SODIUM_TARGET unofficial-sodium::sodium)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(sodium REQUIRED IMPORTED_TARGET libsodium)
    set(SODIUM_TARGET PkgConfig::sodium)
endif()

add_executable(auth_register_service
    src/main.cpp
    src/config.cpp
    src/validation.cpp
    src/password.cpp
    src/db_pool.cpp
    src/auth_service.cpp
    src/auth_handler.cpp
    src/http_server.cpp
)

target_include_directories(auth_register_service PRIVATE src)

target_link_libraries(auth_register_service PRIVATE
    Threads::Threads
    Boost::system
    Boost::headers
    nlohmann_json::nlohmann_json
    spdlog::spdlog
    ${PQXX_TARGET}
    ${SODIUM_TARGET}
)

if(MSVC)
    target_compile_options(auth_register_service PRIVATE /W4 /bigobj)
else()
    target_compile_options(auth_register_service PRIVATE -Wall -Wextra)
endif()
