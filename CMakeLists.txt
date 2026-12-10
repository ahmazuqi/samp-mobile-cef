cmake_minimum_required(VERSION 3.19)
project(samp-mobile-cef CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(POLICY CMP0177)
    cmake_policy(SET CMP0177 NEW)
endif()

# ── open.mp SDK ────────────────────────────────────────────────────────
set(OMP_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/omp-sdk")
if(NOT EXISTS "${OMP_SDK_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "open.mp SDK not found at ${OMP_SDK_DIR}")
endif()
add_subdirectory(${OMP_SDK_DIR} omp-sdk EXCLUDE_FROM_ALL)

# ── AMX headers ────────────────────────────────────────────────────────
set(AMX_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/samp-plugin-sdk")
if(NOT EXISTS "${AMX_INCLUDE_DIR}/amx/amx.h")
    message(FATAL_ERROR "amx/amx.h not found at ${AMX_INCLUDE_DIR}/amx/amx.h")
endif()
target_include_directories(OMP-SDK INTERFACE "${AMX_INCLUDE_DIR}")

# ── Component target ───────────────────────────────────────────────────
add_library(samp-mobile-cef SHARED
    src/main.cpp
    src/http_server.cpp
)

target_include_directories(samp-mobile-cef PRIVATE
    src/
    "${AMX_INCLUDE_DIR}"
)

target_link_libraries(samp-mobile-cef PRIVATE
    OMP-SDK
)

# Windows: link Ws2_32 dan synchronization libs yang dibutuhkan httplib
if(WIN32)
    target_link_libraries(samp-mobile-cef PRIVATE ws2_32 synchronization)
endif()

# Linux: link pthread
if(UNIX)
    target_link_libraries(samp-mobile-cef PRIVATE pthread)
endif()

# cpp-httplib tidak dipakai lagi — HTTP server ditulis sendiri
target_compile_definitions(samp-mobile-cef PRIVATE
    _WIN32_WINNT=0x0601
)

set_target_properties(samp-mobile-cef PROPERTIES PREFIX "")

# ── Install ───────────────────────────────────────────────────────────
set(SERVER_COMPONENTS_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/../liberaltown-framework/components"
    CACHE PATH "Path to server components folder")

install(TARGETS samp-mobile-cef
    LIBRARY DESTINATION "${SERVER_COMPONENTS_DIR}"
    RUNTIME DESTINATION "${SERVER_COMPONENTS_DIR}"
)
