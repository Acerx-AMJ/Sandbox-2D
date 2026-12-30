cmake_minimum_required(VERSION 3.10)
project(sandbox VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_compile_options(-Wall)

# This will fetch Raylib and SRUlib automatically if they're not installed
# on your machine
include(FetchContent)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(raylib GIT_REPOSITORY https://github.com/raysan5/raylib.git GIT_TAG 5.5 GIT_SHALLOW TRUE FIND_PACKAGE_ARGS)
FetchContent_MakeAvailable(raylib)

FetchContent_Declare(srulib GIT_REPOSITORY https://github.com/Acerx-AMJ/SRU-Library.git GIT_TAG main GIT_SHALLOW TRUE FIND_PACKAGE_ARGS)
FetchContent_MakeAvailable(srulib)

# Setup files and stuff
include_directories(${PROJECT_SOURCE_DIR}/include)
file(GLOB SOURCES ${PROJECT_SOURCE_DIR}/src/*.cpp ${PROJECT_SOURCE_DIR}/src/*/*.cpp)

add_executable(${PROJECT_NAME} ${SOURCES})
target_link_libraries(${PROJECT_NAME} PRIVATE raylib srulib)

# Versioning
if(NOT DEFINED RELEASE_TYPE)
   set(RELEASE_TYPE "Dev Build")
endif()

target_compile_definitions(${PROJECT_NAME} PRIVATE
   "S2D_MAJOR=${PROJECT_VERSION_MAJOR}"
   "S2D_MINOR=${PROJECT_VERSION_MINOR}"
   "S2D_PATCH=${PROJECT_VERSION_PATCH}"
   "S2D_RELEASE_TYPE=\"${RELEASE_TYPE}\""
)
