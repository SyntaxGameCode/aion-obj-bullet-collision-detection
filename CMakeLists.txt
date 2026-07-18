cmake_minimum_required(VERSION 3.20)

set(COLLISION_VERSION "0.1.0" CACHE STRING "Project version used for builds and release packages")
set(COLLISION_PACKAGE_PLATFORM "" CACHE STRING "Platform suffix used in release package names")

project(CollisionDetectionServer VERSION ${COLLISION_VERSION} LANGUAGES CXX)

include(CTest)
include(FetchContent)

option(COLLISION_USE_SYSTEM_BULLET "Use an already installed Bullet package" OFF)
option(COLLISION_BUILD_FUZZERS "Build libFuzzer targets (Clang only)" OFF)

if(COLLISION_USE_SYSTEM_BULLET)
    find_package(Bullet 3.25 REQUIRED)
else()
    # Bullet 3.25 still declares compatibility with very old CMake versions.
    # CMake 4 requires consumers to opt into at least the 3.5 policy set.
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)
    set(BUILD_BULLET2_DEMOS OFF CACHE BOOL "" FORCE)
    set(BUILD_BULLET3 OFF CACHE BOOL "" FORCE)
    set(BUILD_CLSOCKET OFF CACHE BOOL "" FORCE)
    set(BUILD_CPU_DEMOS OFF CACHE BOOL "" FORCE)
    set(BUILD_ENET OFF CACHE BOOL "" FORCE)
    set(BUILD_OPENGL3_DEMOS OFF CACHE BOOL "" FORCE)
    set(BUILD_UNIT_TESTS OFF CACHE BOOL "" FORCE)
    set(BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
    set(INSTALL_LIBS OFF CACHE BOOL "" FORCE)
    set(USE_MSVC_RUNTIME_LIBRARY_DLL ON CACHE BOOL "" FORCE)

    FetchContent_Declare(
        bullet
        GIT_REPOSITORY https://github.com/bulletphysics/bullet3.git
        GIT_TAG 3.25
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(bullet)
endif()

add_subdirectory(Bullet3RaycastServer)

install(FILES
    README.md
    LICENSE
    data.ini
    DESTINATION .
    COMPONENT Runtime
)
install(DIRECTORY data
    DESTINATION .
    COMPONENT Runtime
)

set(CPACK_PACKAGE_NAME "collision-detection-server")
set(CPACK_PACKAGE_VENDOR "Collision Detection Server contributors")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "TCP raycasting service for static OBJ scenes")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_STRIP_FILES TRUE)
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY FALSE)
set(CPACK_INSTALL_CMAKE_PROJECTS
    "${CMAKE_BINARY_DIR};${PROJECT_NAME};Runtime;/")

if(COLLISION_PACKAGE_PLATFORM)
    set(CPACK_PACKAGE_FILE_NAME
        "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-${COLLISION_PACKAGE_PLATFORM}")
endif()

include(CPack)
