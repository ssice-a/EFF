cmake_minimum_required(VERSION 3.24)
project(EffectViewer LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan REQUIRED COMPONENTS glslc)

# Resolve Vulkan SDK root to pick up bundled SDL3 and GLM cleanly.
get_filename_component(VULKAN_SDK_ROOT "${Vulkan_INCLUDE_DIR}/.." ABSOLUTE)
set(SDL3_INCLUDE_DIR "${VULKAN_SDK_ROOT}/Include")
set(SDL3_IMPORT_LIB "${VULKAN_SDK_ROOT}/Lib/SDL3.lib")
set(SDL3_RUNTIME_DLL "${VULKAN_SDK_ROOT}/Bin/SDL3.dll")
if(NOT EXISTS "${SDL3_IMPORT_LIB}")
    message(FATAL_ERROR "Expected SDL3.lib under Vulkan SDK at ${SDL3_IMPORT_LIB}")
endif()

include(FetchContent)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)

FetchContent_Declare(nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG 9cca280a4d0ccf0c08f47a99aa71d1b0e52f8d03
    GIT_SHALLOW TRUE)
FetchContent_Declare(lz4
    GIT_REPOSITORY https://github.com/lz4/lz4.git
    GIT_TAG ebb370ca83af193212df4dcbadcc5d87bc0de2f0
    GIT_SHALLOW TRUE)
FetchContent_Declare(smolv
    GIT_REPOSITORY https://github.com/aras-p/smol-v.git
    GIT_TAG 6303e979b59153ee7007fd14e06d3fed8687b64c
    GIT_SHALLOW TRUE)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG 8e37352da450748cb038ea9f80b5d320be070ac2
    GIT_SHALLOW TRUE)
FetchContent_Declare(implot
    GIT_REPOSITORY https://github.com/epezent/implot.git
    GIT_TAG 4707b245fbcd69075b1a8a74fa8d2435561b3134
    GIT_SHALLOW TRUE)
FetchContent_Declare(imguizmo
    GIT_REPOSITORY https://github.com/CedricGuillemet/ImGuizmo.git
    GIT_TAG 5b473bc30438dc128520b90b688745bca85c4a91
    GIT_SHALLOW TRUE)

FetchContent_MakeAvailable(nlohmann_json)
FetchContent_GetProperties(lz4)
if(NOT lz4_POPULATED)
    FetchContent_Populate(lz4)
endif()
FetchContent_GetProperties(smolv)
if(NOT smolv_POPULATED)
    FetchContent_Populate(smolv)
endif()
FetchContent_GetProperties(imgui)
if(NOT imgui_POPULATED)
    FetchContent_Populate(imgui)
endif()
FetchContent_GetProperties(implot)
if(NOT implot_POPULATED)
    FetchContent_Populate(implot)
endif()
FetchContent_GetProperties(imguizmo)
if(NOT imguizmo_POPULATED)
    FetchContent_Populate(imguizmo)
endif()

add_library(lz4_lib STATIC "${lz4_SOURCE_DIR}/lib/lz4.c")
target_include_directories(lz4_lib PUBLIC "${lz4_SOURCE_DIR}/lib")

add_library(smolv_lib STATIC "${smolv_SOURCE_DIR}/source/smolv.cpp")
target_include_directories(smolv_lib PUBLIC "${smolv_SOURCE_DIR}/source")

add_library(imgui_docking STATIC
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp"
    "${implot_SOURCE_DIR}/implot.cpp"
    "${implot_SOURCE_DIR}/implot_items.cpp"
    "${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp"
)
target_include_directories(imgui_docking PUBLIC
    "${imgui_SOURCE_DIR}"
    "${imgui_SOURCE_DIR}/backends"
    "${implot_SOURCE_DIR}"
    "${imguizmo_SOURCE_DIR}/src"
    "${SDL3_INCLUDE_DIR}"
)
target_link_libraries(imgui_docking PUBLIC Vulkan::Vulkan "${SDL3_IMPORT_LIB}")
target_compile_definitions(imgui_docking PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)

# Core parsing/packing library (windowless & testable)
add_library(EffectViewerCore STATIC
    src/core/AnimationEvaluator.cpp
    src/core/CharacterLoader.cpp
    src/core/EditHistory.cpp
    src/core/EffectPackageLoader.cpp
    src/core/PackageSaver.cpp
    src/core/ParticleSimulator.cpp
    src/core/SkillTimeline.cpp
    src/core/VkShaderCache.cpp
    src/render/Camera.cpp
)
target_include_directories(EffectViewerCore PUBLIC
    src
    "${VULKAN_SDK_ROOT}/Include"
)
target_include_directories(EffectViewerCore PRIVATE
    "E:/vscode/EIEM/deps/acl/includes"
    "E:/vscode/EIEM/deps/rtm/includes"
)
target_link_libraries(EffectViewerCore PUBLIC
    nlohmann_json::nlohmann_json
    lz4_lib
    smolv_lib
)
if(WIN32)
    target_link_libraries(EffectViewerCore PUBLIC windowscodecs ole32)
endif()
target_compile_definitions(EffectViewerCore PUBLIC
    GLM_FORCE_RADIANS
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

# Compile built-in studio viewport helper shaders
set(SHADER_OUT "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(TO_CMAKE_PATH "${SHADER_OUT}" SHADER_OUT_CMAKE)
set(HELPER_SHADERS
    shaders/character_skin.vert
    shaders/character_skin.frag
    shaders/character_gbuffer.frag
    shaders/character_forward.frag
    shaders/character_outline.vert
    shaders/character_outline.frag
    shaders/character_transparent.frag
    shaders/character_shadow.vert
    shaders/character_shadow.frag
    shaders/hgrp_depth_copy.frag
    shaders/hgrp_deferred_comp.frag
    shaders/hgrp_taa.frag
    shaders/hgrp_bloom.frag
    shaders/viewport_grid.vert
    shaders/viewport_grid.frag
    shaders/viewport_composite.vert
    shaders/viewport_composite.frag
)
set(HELPER_SPVS)
foreach(SRC IN LISTS HELPER_SHADERS)
    get_filename_component(FNAME "${SRC}" NAME)
    set(DST "${SHADER_OUT}/${FNAME}.spv")
    add_custom_command(
        OUTPUT "${DST}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${SHADER_OUT}"
        COMMAND "${Vulkan_GLSLC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/${SRC}" -o "${DST}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${SRC}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/character_ubo.glsl" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/character_frag_helpers.glsl"
        VERBATIM
    )
    list(APPEND HELPER_SPVS "${DST}")
endforeach()
add_custom_target(EffectViewerShaders DEPENDS ${HELPER_SPVS})

# Main Vulkan application executable (also supports --headless-render verification)
add_executable(EffectViewer
    src/main.cpp
    src/rhi/VulkanDevice.cpp
    src/rhi/GpuResources.cpp
    src/render/ViewportTarget.cpp
    src/render/EffectRenderer.cpp
    src/ui/UiPlatform.cpp
    src/ui/WorkbenchApp.cpp
    src/ui/WorkbenchPanels.cpp
)
add_dependencies(EffectViewer EffectViewerShaders)
target_include_directories(EffectViewer PRIVATE
    src
    "${VULKAN_SDK_ROOT}/Include"
)
target_link_libraries(EffectViewer PRIVATE
    EffectViewerCore
    Vulkan::Vulkan
    "${SDL3_IMPORT_LIB}"
    imgui_docking
)
if(WIN32)
    target_link_libraries(EffectViewer PRIVATE ole32 shell32)
endif()
target_compile_definitions(EffectViewer PRIVATE
    EFFECT_VIEWER_SHADER_DIR="${SHADER_OUT_CMAKE}"
    VK_USE_PLATFORM_WIN32_KHR
)

# Copy SDL3.dll next to EffectViewer.exe
add_custom_command(TARGET EffectViewer POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${SDL3_RUNTIME_DLL}" "$<TARGET_FILE_DIR:EffectViewer>/SDL3.dll"
)

if(MSVC)
    target_compile_options(EffectViewerCore PRIVATE /W4 /permissive- /utf-8)
    target_compile_options(EffectViewer PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(EffectViewerCore PRIVATE -Wall -Wextra)
    target_compile_options(EffectViewer PRIVATE -Wall -Wextra)
endif()

enable_testing()
add_executable(EffectViewerTests tests/EffectViewerTests.cpp)
target_link_libraries(EffectViewerTests PRIVATE EffectViewerCore)
if(MSVC)
    target_compile_options(EffectViewerTests PRIVATE /W4 /permissive- /utf-8)
endif()
add_test(NAME EffectViewerCoreTests COMMAND EffectViewerTests)
