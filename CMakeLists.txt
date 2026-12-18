cmake_minimum_required(VERSION 3.20)
project(SmartCampusParking VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

option(SCP_BUILD_TESTS "Build the automated tests" ON)

# ---------------------------------------------------------------------------
# Bundled third-party libraries (see third_party/README.md)
# ---------------------------------------------------------------------------
find_package(Threads REQUIRED)

add_library(sqlite3 STATIC third_party/sqlite/sqlite3.c)
target_include_directories(sqlite3 SYSTEM PUBLIC third_party/sqlite)
target_compile_definitions(sqlite3 PRIVATE SQLITE_OMIT_LOAD_EXTENSION SQLITE_THREADSAFE=1)
target_link_libraries(sqlite3 PUBLIC Threads::Threads)
if(MSVC)
    target_compile_options(sqlite3 PRIVATE /w)
else()
    target_compile_options(sqlite3 PRIVATE -w)
endif()

add_library(qrcodegen STATIC third_party/qrcodegen/qrcodegen.cpp)
target_include_directories(qrcodegen SYSTEM PUBLIC third_party/qrcodegen)

add_library(httplib INTERFACE)
target_include_directories(httplib SYSTEM INTERFACE third_party/httplib)
target_link_libraries(httplib INTERFACE Threads::Threads)
if(WIN32)
    target_link_libraries(httplib INTERFACE ws2_32)
endif()

set_target_properties(sqlite3 qrcodegen PROPERTIES FOLDER "third_party")

# ---------------------------------------------------------------------------
# Compiler settings for our own code
# ---------------------------------------------------------------------------
function(scp_configure target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /bigobj)
        target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    endif()
endfunction()

# ---------------------------------------------------------------------------
# scp_core: Model layer (entities, services, repositories) + simulated devices.
# It has no dependency on the web server, so the tests link only against this.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE SCP_CORE_SOURCES CONFIGURE_DEPENDS
    src/common/*.cpp src/common/*.h
    src/config/*.h
    src/models/*.cpp src/models/*.h
    src/repositories/*.cpp src/repositories/*.h
    src/services/*.cpp src/services/*.h
    src/adapters/*.cpp src/adapters/*.h
    src/app/*.cpp src/app/*.h)
add_library(scp_core STATIC ${SCP_CORE_SOURCES})
target_include_directories(scp_core PUBLIC src)
target_link_libraries(scp_core PUBLIC sqlite3)
scp_configure(scp_core)

# ---------------------------------------------------------------------------
# scp_web: Controllers, Views and the HTTP adapter
# ---------------------------------------------------------------------------
file(GLOB_RECURSE SCP_WEB_SOURCES CONFIGURE_DEPENDS
    src/http/*.cpp src/http/*.h
    src/controllers/*.cpp src/controllers/*.h
    src/views/*.cpp src/views/*.h)
add_library(scp_web STATIC ${SCP_WEB_SOURCES})
target_link_libraries(scp_web PUBLIC scp_core PRIVATE httplib qrcodegen)
scp_configure(scp_web)

# ---------------------------------------------------------------------------
# The application
# ---------------------------------------------------------------------------
add_executable(smart_campus_parking src/main.cpp)
target_link_libraries(smart_campus_parking PRIVATE scp_web)
target_compile_definitions(smart_campus_parking PRIVATE SCP_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
scp_configure(smart_campus_parking)
set_property(DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT smart_campus_parking)
set_target_properties(smart_campus_parking PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

# ---------------------------------------------------------------------------
# Automated tests (GoogleTest)
# ---------------------------------------------------------------------------
if(SCP_BUILD_TESTS)
    enable_testing()
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    add_subdirectory(third_party/googletest EXCLUDE_FROM_ALL)
    set_target_properties(gtest gtest_main PROPERTIES FOLDER "third_party")

    file(GLOB_RECURSE SCP_TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp tests/*.h)
    add_executable(scp_tests ${SCP_TEST_SOURCES})
    target_include_directories(scp_tests PRIVATE tests)
    target_link_libraries(scp_tests PRIVATE scp_core gtest gtest_main)
    scp_configure(scp_tests)

    include(GoogleTest)
    gtest_discover_tests(scp_tests DISCOVERY_TIMEOUT 60)
endif()
