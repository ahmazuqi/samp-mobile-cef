cmake_minimum_required(VERSION 3.19)
project(samp-mobile-cef CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Suppress policy warnings from omp-sdk submodules
if(POLICY CMP0177)
    cmake_policy(SET CMP0177 NEW)
endif()

# ── open.mp SDK ────────────────────────────────────────────────────────
set(OMP_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/omp-sdk")
if(NOT EXISTS "${OMP_SDK_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "open.mp SDK not found at ${OMP_SDK_DIR}")
endif()
add_subdirectory(${OMP_SDK_DIR} omp-sdk EXCLUDE_FROM_ALL)

# ── AMX headers (not bundled in omp-sdk, must be provided separately) ─
set(AMX_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/samp-plugin-sdk")
if(NOT EXISTS "${AMX_INCLUDE_DIR}/amx/amx.h")
    message(FATAL_ERROR "amx/amx.h not found at ${AMX_INCLUDE_DIR}/amx/amx.h")
endif()

# Inject amx include path into OMP-SDK so pawn.hpp can resolve <amx/amx.h>
target_include_directories(OMP-SDK INTERFACE "${AMX_INCLUDE_DIR}")

# ── Component target ───────────────────────────────────────────────────
add_library(samp-mobile-cef SHARED
    src/main.cpp
)

target_include_directories(samp-mobile-cef PRIVATE
    src/
    "${AMX_INCLUDE_DIR}"
)

target_link_libraries(samp-mobile-cef PRIVATE
    OMP-SDK
)

# No lib prefix on Linux
set_target_properties(samp-mobile-cef PROPERTIES PREFIX "")

# ── Install ───────────────────────────────────────────────────────────
set(SERVER_COMPONENTS_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/../liberaltown-framework/components"
    CACHE PATH "Path to server components folder")

install(TARGETS samp-mobile-cef
    LIBRARY DESTINATION "${SERVER_COMPONENTS_DIR}"
    RUNTIME DESTINATION "${SERVER_COMPONENTS_DIR}"
)
