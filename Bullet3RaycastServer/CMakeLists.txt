set(SERVER_SOURCES
    src/collar.cpp
    src/config.cpp
    src/data.cpp
    src/logging.cpp
    src/main.cpp
    src/messages.cpp
    src/scene.cpp
    src/server.cpp
    src/world.cpp
)

if(NOT MINGW)
    find_package(Threads REQUIRED)
endif()

if(COLLISION_USE_SYSTEM_BULLET)
    set(COLLISION_BULLET_INCLUDE_DIRS ${BULLET_INCLUDE_DIRS})
else()
    list(APPEND SERVER_SOURCES
        ${bullet_SOURCE_DIR}/examples/ThirdPartyLibs/Wavefront/tiny_obj_loader.cpp
        ${bullet_SOURCE_DIR}/examples/Utils/b3ResourcePath.cpp
    )
    set(COLLISION_BULLET_INCLUDE_DIRS
        ${bullet_SOURCE_DIR}/src
        ${bullet_SOURCE_DIR}/examples
    )
endif()

if(COLLISION_BUILD_FUZZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "COLLISION_BUILD_FUZZERS requires Clang")
    endif()

    add_executable(protocol-fuzzer
        fuzz/protocol_fuzzer.cpp
        src/collar.cpp
        src/messages.cpp
    )
    target_compile_features(protocol-fuzzer PRIVATE cxx_std_17)
    target_include_directories(protocol-fuzzer PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${COLLISION_BULLET_INCLUDE_DIRS}
    )
    target_compile_options(protocol-fuzzer PRIVATE
        -fsanitize=fuzzer,address,undefined
        -fno-omit-frame-pointer
    )
    target_link_options(protocol-fuzzer PRIVATE
        -fsanitize=fuzzer,address,undefined
    )
    target_link_libraries(protocol-fuzzer PRIVATE
        BulletDynamics
        BulletCollision
        LinearMath
    )
endif()

add_executable(collision-detection-server ${SERVER_SOURCES})

target_compile_features(collision-detection-server PRIVATE cxx_std_17)
target_include_directories(collision-detection-server PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${COLLISION_BULLET_INCLUDE_DIRS}
)
target_link_libraries(collision-detection-server PRIVATE
    Bullet3Common
    BulletDynamics
    BulletCollision
    LinearMath
)

if(WIN32)
    target_link_libraries(collision-detection-server PRIVATE ws2_32)
else()
    target_compile_definitions(collision-detection-server PRIVATE LINUX)
    target_link_libraries(collision-detection-server PRIVATE Threads::Threads)
endif()

if(MINGW)
    target_compile_definitions(collision-detection-server PRIVATE COLLISION_SINGLE_THREADED)
endif()

if(MSVC)
    target_compile_options(collision-detection-server PRIVATE /W4 /permissive-)
else()
    target_compile_options(collision-detection-server PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(
    TARGETS collision-detection-server
    RUNTIME DESTINATION bin
    COMPONENT Runtime
)

if(BUILD_TESTING)
    add_executable(protocol-tests
        tests/protocol_tests.cpp
        src/collar.cpp
        src/messages.cpp
    )
    target_compile_features(protocol-tests PRIVATE cxx_std_17)
    target_include_directories(protocol-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${COLLISION_BULLET_INCLUDE_DIRS}
    )
    target_link_libraries(protocol-tests PRIVATE
        BulletDynamics
        BulletCollision
        LinearMath
    )
    add_test(NAME protocol-tests COMMAND protocol-tests)

    add_executable(config-tests
        tests/config_tests.cpp
        src/config.cpp
    )
    target_compile_features(config-tests PRIVATE cxx_std_17)
    target_include_directories(config-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    add_test(NAME config-tests COMMAND config-tests)

    if(NOT MINGW)
        find_package(Python3 COMPONENTS Interpreter REQUIRED)
        add_test(
            NAME network-integration
            COMMAND
                ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/network_integration.py
                $<TARGET_FILE:collision-detection-server>
                ${PROJECT_SOURCE_DIR}
        )
        set_tests_properties(network-integration PROPERTIES TIMEOUT 90)
    endif()
endif()
