cmake_minimum_required(VERSION 3.14)
project(smart-library-system VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Warnings on, so the code stays clean.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

# Core library: models + backend + API (no main()).
add_library(smart_library_core
  src/models.cpp
  src/csv_store.cpp
  src/library_service.cpp
  src/http_server.cpp
  src/router.cpp
)
target_include_directories(smart_library_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
find_package(Threads REQUIRED)
target_link_libraries(smart_library_core PUBLIC Threads::Threads)

# Server binary.
add_executable(smart-library src/main.cpp)
target_link_libraries(smart-library PRIVATE smart_library_core)

# Unit + integration tests (plain asserts, no test framework).
enable_testing()
add_executable(smart-library-tests tests/test_main.cpp)
target_link_libraries(smart-library-tests PRIVATE smart_library_core)
add_test(NAME smart-library-tests COMMAND smart-library-tests)
