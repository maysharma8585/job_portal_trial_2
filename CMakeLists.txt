cmake_minimum_required(VERSION 3.20)
project(launchboard LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
set(CROW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CROW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  asio
  GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
  GIT_TAG asio-1-30-2
  GIT_SHALLOW TRUE
)
FetchContent_Declare(
  Crow
  GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
  GIT_TAG v1.3.4
)
FetchContent_Declare(
  json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(asio)
set(ASIO_INCLUDE_DIR "${asio_SOURCE_DIR}/asio/include" CACHE PATH "Standalone Asio headers" FORCE)
FetchContent_MakeAvailable(Crow json)
find_package(ODBC REQUIRED)
if(NOT WIN32)
  find_package(OpenSSL REQUIRED)
endif()

add_executable(launchboard src/main.cpp)
target_link_libraries(
  launchboard PRIVATE Crow::Crow nlohmann_json::nlohmann_json ODBC::ODBC
)
if(WIN32)
  target_compile_definitions(launchboard PRIVATE _WIN32_WINNT=0x0A00)
  target_link_libraries(launchboard PRIVATE bcrypt)
else()
  target_link_libraries(launchboard PRIVATE OpenSSL::Crypto)
endif()
