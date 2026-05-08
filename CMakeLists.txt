cmake_minimum_required(VERSION 3.14)
project(mygit CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Fetch zlib from source to avoid Windows dependency issues
include(FetchContent)
FetchContent_Declare(
    zlib
    GIT_REPOSITORY https://github.com/madler/zlib.git
    GIT_TAG        v1.3.1
)
FetchContent_MakeAvailable(zlib)

# Include directories
include_directories(src)
include_directories(${zlib_SOURCE_DIR})

# Source files
set(SOURCES
    src/cmd/main.cpp
    src/core/config/repository.cpp
    src/core/config/config.cpp
    src/core/config/ignore.cpp
    src/core/objects/blob.cpp
    src/core/objects/tree.cpp
    src/core/objects/commit.cpp
    src/core/refs/refs.cpp
    src/core/refs/reflog.cpp
    src/core/index/index.cpp
    src/core/ops/checkout.cpp
    src/core/ops/network.cpp
    src/core/ops/gc.cpp
    src/core/ops/merge.cpp
    src/storage/disk.cpp
    src/storage/pack.cpp
    src/util/hash.cpp
    src/util/sha1.cpp
    src/util/diff.cpp
)

# Executable
add_executable(mygit ${SOURCES})

# Link libraries
target_link_libraries(mygit zlibstatic)

