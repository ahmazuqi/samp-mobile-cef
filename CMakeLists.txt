cmake_minimum_required(VERSION 3.19)
project(samp-mobile-cef CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── open.mp SDK ────────────────────────────────────────────────────────
set(OMP_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/omp-sdk")
if(NOT EXISTS "${OMP_SDK_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "open.mp SDK not found at ${OMP_SDK_DIR}")
endif()
add_subdirectory(${OMP_SDK_DIR} omp-sdk EXCLUDE_FROM_ALL)

# ── Component target ───────────────────────────────────────────────────
add_library(samp-mobile-cef SHARED
    src/main.cpp
)

target_include_directories(samp-mobile-cef PRIVATE
    src/
)

target_link_libraries(samp-mobile-cef PRIVATE
    OMP-SDK
)

# No lib prefix on Linux
set_target_properties(samp-mobile-cef PROPERTIES PREFIX "")

# ── Install to server components folder ───────────────────────────────
set(SERVER_COMPONENTS_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/../liberaltown-framework/components"
    CACHE PATH "Path to server components folder")

install(TARGETS samp-mobile-cef
    LIBRARY DESTINATION "${SERVER_COMPONENTS_DIR}"
    RUNTIME DESTINATION "${SERVER_COMPONENTS_DIR}"
)
