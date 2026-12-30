cmake_minimum_required(VERSION 3.20)
project(tetrisphere_m1 VERSION 1.3.3 LANGUAGES C CXX)

# Packaged Linux executables use only an origin-relative runtime path.
# Suppress CMake's automatic build-tree paths for every other target.
if(UNIX)
    set(CMAKE_SKIP_RPATH FALSE)
    set(CMAKE_SKIP_BUILD_RPATH TRUE)
else()
    set(CMAKE_SKIP_RPATH TRUE)
endif()

include(CTest)

set(TETRISPHERE_SIMD_FLAGS -msse4.1)

if(APPLE)
    set(BLOCKSPHERE_MACOS_AUDIO_SOURCE "" CACHE FILEPATH "Verified precompiled RSP source for the distribution build")
    set(BLOCKSPHERE_MACOS_RSPRECOMP "" CACHE FILEPATH "RSPRecomp for a Mac build from a private ROM")
    set(mac_arch "${CMAKE_OSX_ARCHITECTURES}")
    if(NOT mac_arch)
        set(mac_arch "${CMAKE_SYSTEM_PROCESSOR}")
    endif()
    if(mac_arch STREQUAL "arm64")
        # Match the separate multiply and add used by the Intel build.
        set(TETRISPHERE_SIMD_FLAGS -ffp-contract=off)
    elseif(NOT mac_arch STREQUAL "x86_64")
        message(FATAL_ERROR "Choose one native macOS architecture (arm64 or x86_64)")
    endif()

    # Xcode 13's libc++ (the newest on macOS 11) does not include standard
    # headers transitively the way newer releases do. Pinned dependencies rely
    # on that, so pre-include them for every C++ and Objective-C++ source.
    # This must precede every add_subdirectory() and target in this file.
    add_compile_options(
        "$<$<COMPILE_LANGUAGE:CXX,OBJCXX>:-include${CMAKE_SOURCE_DIR}/include/tetrisphere/macos_libcxx_prelude.h>")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(TETRISPHERE_GENERATED_DIR "" CACHE PATH "N64Recomp-generated function directory")
set(TETRISPHERE_GENERATION_MANIFEST "" CACHE FILEPATH "Sanitized Task 4 generation manifest")
set(TETRISPHERE_ROM "" CACHE FILEPATH "Private validated NTPE rev0 ROM for runtime tests")
set(RT64_ROOT "${CMAKE_SOURCE_DIR}/.local/deps/rt64"
    CACHE PATH "Exact locked RT64 checkout")
option(TETRISPHERE_RT64_PROBE "Copy and instrument pinned RT64 sources for private diagnostics" OFF)
set(TETRISPHERE_RSP_RECOMP_SOURCE "" CACHE FILEPATH
    "Private RSPRecomp output for the captured audio microcode")
set(TETRISPHERE_GRAPHICS_SNAPSHOT "" CACHE FILEPATH
    "Private 8 MiB graphics-task RDRAM capture")
set(TETRISPHERE_GRAPHICS_COMMANDS "" CACHE FILEPATH
    "Private captured graphics display list")
set(TETRISPHERE_AUDIO_SNAPSHOT "" CACHE FILEPATH
    "Private 8 MiB audio-task RDRAM capture")
set(N64MODERN_RUNTIME_ROOT "${CMAKE_SOURCE_DIR}/.local/deps/N64ModernRuntime"
    CACHE PATH "Exact locked N64ModernRuntime checkout")
# Portable releases must run after unzip, with no installer and no admin rights
# (RecompLauncher rules), so Windows builds link the C++ runtime statically
# instead of requiring the Visual C++ Redistributable installer.
option(TETRISPHERE_STATIC_MSVC_RUNTIME
       "Link the MSVC runtime statically so players need no redistributable" ON)
if(MSVC AND TETRISPHERE_STATIC_MSVC_RUNTIME)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
if(MSVC)
    add_compile_options(
        "/experimental:deterministic"
        "/pathmap:${CMAKE_SOURCE_DIR}=."
        "/pathmap:${N64MODERN_RUNTIME_ROOT}=deps/N64ModernRuntime"
        "/pathmap:${RT64_ROOT}=deps/rt64")
else()
    add_compile_options(
        "-ffile-prefix-map=${CMAKE_SOURCE_DIR}=."
        "-ffile-prefix-map=${N64MODERN_RUNTIME_ROOT}=deps/N64ModernRuntime"
        "-ffile-prefix-map=${RT64_ROOT}=deps/rt64")
endif()
if(NOT TETRISPHERE_GENERATED_DIR OR NOT EXISTS "${TETRISPHERE_GENERATED_DIR}/funcs.h")
    message(FATAL_ERROR "Generate Task 4 output and set TETRISPHERE_GENERATED_DIR to its functions directory")
endif()
if(NOT TETRISPHERE_GENERATION_MANIFEST OR NOT EXISTS "${TETRISPHERE_GENERATION_MANIFEST}")
    message(FATAL_ERROR "Set TETRISPHERE_GENERATION_MANIFEST to the matching generated manifest")
endif()

file(READ "${TETRISPHERE_GENERATION_MANIFEST}" GENERATION_MANIFEST_JSON)
string(JSON GENERATION_SCHEMA ERROR_VARIABLE GENERATION_JSON_ERROR
       GET "${GENERATION_MANIFEST_JSON}" schema_version)
if(GENERATION_JSON_ERROR OR NOT GENERATION_SCHEMA EQUAL 1)
    message(FATAL_ERROR "Unsupported generation manifest schema: ${GENERATION_JSON_ERROR}")
endif()
string(JSON TETRISPHERE_GENERATION_ID GET "${GENERATION_MANIFEST_JSON}" generation_id)
string(JSON MANIFEST_RECOMPILER_COMMIT GET "${GENERATION_MANIFEST_JSON}" recompiler commit)

set(TETRISPHERE_DEPENDENCY_LOCK "${CMAKE_SOURCE_DIR}/config/dependencies-m1.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${TETRISPHERE_DEPENDENCY_LOCK}")
file(READ "${TETRISPHERE_DEPENDENCY_LOCK}" DEPENDENCY_LOCK_JSON)
file(SHA256 "${TETRISPHERE_DEPENDENCY_LOCK}" TETRISPHERE_DEPENDENCY_LOCK_ID)
string(JSON DEPENDENCY_COUNT LENGTH "${DEPENDENCY_LOCK_JSON}" dependencies)
math(EXPR DEPENDENCY_LAST "${DEPENDENCY_COUNT} - 1")
set(LOCKED_N64RECOMP_COMMIT "")
set(LOCKED_N64MODERNRUNTIME_COMMIT "")
set(LOCKED_RT64_COMMIT "")
foreach(INDEX RANGE 0 ${DEPENDENCY_LAST})
    string(JSON DEPENDENCY_NAME GET "${DEPENDENCY_LOCK_JSON}" dependencies ${INDEX} name)
    if(DEPENDENCY_NAME STREQUAL "N64Recomp")
        string(JSON LOCKED_N64RECOMP_COMMIT GET "${DEPENDENCY_LOCK_JSON}" dependencies ${INDEX} commit)
    elseif(DEPENDENCY_NAME STREQUAL "N64ModernRuntime")
        string(JSON LOCKED_N64MODERNRUNTIME_COMMIT GET "${DEPENDENCY_LOCK_JSON}" dependencies ${INDEX} commit)
    elseif(DEPENDENCY_NAME STREQUAL "rt64")
        string(JSON LOCKED_RT64_COMMIT GET "${DEPENDENCY_LOCK_JSON}" dependencies ${INDEX} commit)
    endif()
endforeach()
if(NOT LOCKED_N64RECOMP_COMMIT OR
   NOT MANIFEST_RECOMPILER_COMMIT STREQUAL LOCKED_N64RECOMP_COMMIT)
    message(FATAL_ERROR "Generation manifest N64Recomp commit does not match dependency lock")
endif()
if(NOT LOCKED_N64MODERNRUNTIME_COMMIT)
    message(FATAL_ERROR "N64ModernRuntime is absent from dependency lock")
endif()
if(NOT LOCKED_RT64_COMMIT)
    message(FATAL_ERROR "RT64 is absent from dependency lock")
endif()

string(JSON GENERATED_FILE_COUNT LENGTH "${GENERATION_MANIFEST_JSON}" generated_files)
if(GENERATED_FILE_COUNT EQUAL 0)
    message(FATAL_ERROR "Generation manifest has no generated files")
endif()
math(EXPR GENERATED_FILE_LAST "${GENERATED_FILE_COUNT} - 1")
set(MANIFEST_GENERATED_PATHS "")
set(MANIFEST_RECOMP_SOURCES "")
set(GENERATED_HASH_MATERIAL "")
set(FUNCS_HEADER_COUNT 0)
foreach(INDEX RANGE 0 ${GENERATED_FILE_LAST})
    string(JSON GENERATED_PATH GET "${GENERATION_MANIFEST_JSON}" generated_files ${INDEX} path)
    string(JSON EXPECTED_HASH GET "${GENERATION_MANIFEST_JSON}" generated_files ${INDEX} sha256)
    if(IS_ABSOLUTE "${GENERATED_PATH}" OR GENERATED_PATH MATCHES "(^|/)\\.\\.(/|$)" OR
       GENERATED_PATH MATCHES "\\\\")
        message(FATAL_ERROR "Unsafe generated path in manifest: ${GENERATED_PATH}")
    endif()
    list(FIND MANIFEST_GENERATED_PATHS "${GENERATED_PATH}" DUPLICATE_INDEX)
    if(NOT DUPLICATE_INDEX EQUAL -1)
        message(FATAL_ERROR "Duplicate generated path in manifest: ${GENERATED_PATH}")
    endif()
    list(APPEND MANIFEST_GENERATED_PATHS "${GENERATED_PATH}")
    if(GENERATED_PATH STREQUAL "funcs.h")
        math(EXPR FUNCS_HEADER_COUNT "${FUNCS_HEADER_COUNT} + 1")
    endif()
    set(GENERATED_FILE "${TETRISPHERE_GENERATED_DIR}/${GENERATED_PATH}")
    if(NOT EXISTS "${GENERATED_FILE}")
        message(FATAL_ERROR "Generated file missing: ${GENERATED_PATH}")
    endif()
    file(SHA256 "${GENERATED_FILE}" ACTUAL_HASH)
    if(NOT ACTUAL_HASH STREQUAL EXPECTED_HASH)
        message(FATAL_ERROR "generated file hash mismatch: ${GENERATED_PATH}")
    endif()
    string(APPEND GENERATED_HASH_MATERIAL ":${GENERATED_PATH}:${ACTUAL_HASH}")
    if(GENERATED_PATH MATCHES "^funcs_[0-9]+\\.c$")
        list(APPEND MANIFEST_RECOMP_SOURCES "${GENERATED_PATH}")
    endif()
endforeach()
if(NOT FUNCS_HEADER_COUNT EQUAL 1)
    message(FATAL_ERROR "Generation manifest must contain funcs.h exactly once")
endif()
file(GLOB_RECURSE ACTUAL_GENERATED_PATHS CONFIGURE_DEPENDS
     LIST_DIRECTORIES false RELATIVE "${TETRISPHERE_GENERATED_DIR}"
     "${TETRISPHERE_GENERATED_DIR}/*")
list(SORT ACTUAL_GENERATED_PATHS)
list(SORT MANIFEST_GENERATED_PATHS)
if(NOT ACTUAL_GENERATED_PATHS STREQUAL MANIFEST_GENERATED_PATHS)
    message(FATAL_ERROR "Generated artifact list does not exactly match generation manifest")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(N64MODERN_RUNTIME "${N64MODERN_RUNTIME_ROOT}")
if(APPLE AND mac_arch STREQUAL "arm64")
    include_directories(SYSTEM "${N64MODERN_RUNTIME}/thirdparty/sse2neon")
endif()
set(N64MODERN_RUNTIME_RECEIPT
    "${CMAKE_BINARY_DIR}/n64modernruntime-verification.json")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/build/verify_runtime.py"
            --root "${N64MODERN_RUNTIME}"
            --lock "${TETRISPHERE_DEPENDENCY_LOCK}"
            --receipt "${N64MODERN_RUNTIME_RECEIPT}"
    RESULT_VARIABLE N64MODERN_RUNTIME_VERIFY_RESULT
    OUTPUT_VARIABLE N64MODERN_RUNTIME_VERIFY_STDOUT
    ERROR_VARIABLE N64MODERN_RUNTIME_VERIFY_STDERR
)
if(NOT N64MODERN_RUNTIME_VERIFY_RESULT EQUAL 0)
    message(FATAL_ERROR
        "N64ModernRuntime checkout verification failed: "
        "${N64MODERN_RUNTIME_VERIFY_STDOUT}${N64MODERN_RUNTIME_VERIFY_STDERR}")
endif()
file(READ "${N64MODERN_RUNTIME_RECEIPT}" N64MODERN_RUNTIME_RECEIPT_JSON)
string(JSON N64MODERN_RUNTIME_VERIFIED_COMMIT GET
       "${N64MODERN_RUNTIME_RECEIPT_JSON}" commit)
string(JSON N64MODERN_RUNTIME_SOURCE_ID GET
       "${N64MODERN_RUNTIME_RECEIPT_JSON}" source_identity)
string(JSON N64MODERN_RUNTIME_LOCK_ID GET
       "${N64MODERN_RUNTIME_RECEIPT_JSON}" lock_digest)
if(NOT N64MODERN_RUNTIME_VERIFIED_COMMIT STREQUAL LOCKED_N64MODERNRUNTIME_COMMIT)
    message(FATAL_ERROR "N64ModernRuntime verification receipt does not match dependency lock")
endif()
if(NOT N64MODERN_RUNTIME_LOCK_ID STREQUAL TETRISPHERE_DEPENDENCY_LOCK_ID)
    message(FATAL_ERROR "N64ModernRuntime verification receipt has stale dependency lock")
endif()
add_custom_target(verify_n64modernruntime ALL
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/build/verify_runtime.py"
            --root "${N64MODERN_RUNTIME}"
            --lock "${TETRISPHERE_DEPENDENCY_LOCK}"
            --receipt "${N64MODERN_RUNTIME_RECEIPT}"
            --expected-commit "${N64MODERN_RUNTIME_VERIFIED_COMMIT}"
            --expected-source-identity "${N64MODERN_RUNTIME_SOURCE_ID}"
            --expected-lock-digest "${N64MODERN_RUNTIME_LOCK_ID}"
    COMMENT "Verifying exact clean N64ModernRuntime checkout"
    VERBATIM
)

set(RT64_RECEIPT "${CMAKE_BINARY_DIR}/rt64-verification.json")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/build/verify_runtime.py"
            --name rt64 --root "${RT64_ROOT}"
            --lock "${TETRISPHERE_DEPENDENCY_LOCK}"
            --receipt "${RT64_RECEIPT}"
    RESULT_VARIABLE RT64_VERIFY_RESULT
    OUTPUT_VARIABLE RT64_VERIFY_STDOUT
    ERROR_VARIABLE RT64_VERIFY_STDERR)
if(NOT RT64_VERIFY_RESULT EQUAL 0)
    message(FATAL_ERROR "RT64 checkout verification failed: "
        "${RT64_VERIFY_STDOUT}${RT64_VERIFY_STDERR}")
endif()
file(READ "${RT64_RECEIPT}" RT64_RECEIPT_JSON)
string(JSON RT64_VERIFIED_COMMIT GET "${RT64_RECEIPT_JSON}" commit)
string(JSON RT64_SOURCE_ID GET "${RT64_RECEIPT_JSON}" source_identity)
string(JSON RT64_LOCK_ID GET "${RT64_RECEIPT_JSON}" lock_digest)
if(NOT RT64_VERIFIED_COMMIT STREQUAL LOCKED_RT64_COMMIT OR
   NOT RT64_LOCK_ID STREQUAL TETRISPHERE_DEPENDENCY_LOCK_ID)
    message(FATAL_ERROR "RT64 verification receipt does not match dependency lock")
endif()
add_custom_target(verify_rt64 ALL
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/build/verify_runtime.py"
            --name rt64 --root "${RT64_ROOT}"
            --lock "${TETRISPHERE_DEPENDENCY_LOCK}"
            --receipt "${RT64_RECEIPT}"
            --expected-commit "${RT64_VERIFIED_COMMIT}"
            --expected-source-identity "${RT64_SOURCE_ID}"
            --expected-lock-digest "${RT64_LOCK_ID}"
    COMMENT "Verifying exact clean RT64 checkout"
    VERBATIM)

set(N64RECOMP_INCLUDE "${N64MODERN_RUNTIME}/N64Recomp/include")
if(NOT EXISTS "${N64RECOMP_INCLUDE}/recomp.h")
    message(FATAL_ERROR "Pinned N64Recomp headers are missing; run tools/build/fetch_dependencies.py")
endif()

file(GLOB GENERATED_RECOMP_SOURCES_RELATIVE CONFIGURE_DEPENDS
     RELATIVE "${TETRISPHERE_GENERATED_DIR}" "${TETRISPHERE_GENERATED_DIR}/funcs_*.c")
list(SORT GENERATED_RECOMP_SOURCES_RELATIVE)
list(SORT MANIFEST_RECOMP_SOURCES)
if(NOT GENERATED_RECOMP_SOURCES_RELATIVE STREQUAL MANIFEST_RECOMP_SOURCES)
    message(FATAL_ERROR "Compiled generated source list does not match generation manifest")
endif()
set(GENERATED_RECOMP_SOURCES "")
foreach(GENERATED_SOURCE IN LISTS GENERATED_RECOMP_SOURCES_RELATIVE)
    list(APPEND GENERATED_RECOMP_SOURCES "${TETRISPHERE_GENERATED_DIR}/${GENERATED_SOURCE}")
endforeach()
if(NOT GENERATED_RECOMP_SOURCES)
    message(FATAL_ERROR "No genuine N64Recomp funcs_*.c files found")
endif()
set_source_files_properties(${GENERATED_RECOMP_SOURCES} PROPERTIES LANGUAGE CXX)
if(MSVC)
    set_source_files_properties(${GENERATED_RECOMP_SOURCES} PROPERTIES COMPILE_OPTIONS "/W0")
else()
    set_source_files_properties(${GENERATED_RECOMP_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")
endif()

if(APPLE)
    set_property(SOURCE ${GENERATED_RECOMP_SOURCES} APPEND PROPERTY COMPILE_OPTIONS
        "-include${CMAKE_SOURCE_DIR}/include/tetrisphere/clang_recomp_func.h")
    if(mac_arch STREQUAL "arm64")
        # Generated code aliases 8/16/32-bit views of the same guest RAM.
        set_property(SOURCE ${GENERATED_RECOMP_SOURCES} APPEND PROPERTY COMPILE_OPTIONS
            -fno-strict-aliasing)
    endif()
endif()

file(SHA256 "${CMAKE_SOURCE_DIR}/config/recomp/symbols.toml" TETRISPHERE_MAP_ID)
file(SHA256 "${CMAKE_SOURCE_DIR}/config/recomp/tetrisphere.us.rev0.toml" TETRISPHERE_CONFIG_ID)
set(TETRISPHERE_BUILD_INPUTS
    cmake/RetroAchievements.cmake
    src/platform/achievements.cpp
    src/platform/achievement_services.cpp
    src/platform/achievement_services.h
    include/tetrisphere/achievements.h
    CMakeLists.txt
    include/tetrisphere/diagnostics.h
    include/tetrisphere/recomp_support.h
    include/tetrisphere/runtime.h
    include/tetrisphere/microcode.h
    include/tetrisphere/linux_platform.h
    include/tetrisphere/close_game_menu.h
    include/tetrisphere/pc_settings_menu.h
    include/tetrisphere/pc_settings_hook.h
    include/tetrisphere/controls_editor.h
    include/tetrisphere/controls_bridge.h
    include/tetrisphere/controls_view.h
    include/tetrisphere/controls_sdl.h
    include/tetrisphere/eeprom_store.h
    include/tetrisphere/rom_input.h
    include/tetrisphere/rom_identity.h
    include/tetrisphere/rom_cache.h
    include/tetrisphere/data_directory.h
    include/tetrisphere/settings_store.h
    include/tetrisphere/run_options.h
    include/tetrisphere/window_mode_controller.h
    include/tetrisphere/controller_slot.h
    include/tetrisphere/controller_mappings.h
    assets/controllers/gamecontrollerdb.txt
    include/tetrisphere/controller_ports.h
    include/tetrisphere/qa_virtual_controllers.h
    include/tetrisphere/port_input.h
    include/tetrisphere/canonical_trace.h
    include/tetrisphere/guest_trace_hooks.h
    include/tetrisphere/keyboard_state.h
    include/tetrisphere/audio_output.h
    include/tetrisphere/audio_length_pacer.h
    include/tetrisphere/diagnostic_log.h
    include/tetrisphere/rt64_context.h
    include/tetrisphere/unlimited_frame_stream.h
    include/tetrisphere/dl_ui_tags.h
    include/tetrisphere/f3d_flat_shade.h
    include/tetrisphere/menu_medal_trace.h
    include/tetrisphere/menu_medal_wrap.h
    include/tetrisphere/menu_language.h
    include/tetrisphere/full_frame_target_height.h
    include/tetrisphere/pause_capture_scene.h
    include/tetrisphere/prompt_atlas.h
    include/tetrisphere/training_prompts.h
    include/tetrisphere/run_identity.h
    src/diagnostic/main.cpp
    src/diagnostic/indirect_dispatch.cpp
    src/diagnostic/rescue_pause_snapshot_stub.cpp
    src/platform/input_mapping.cpp
    src/runtime/runtime.cpp
    src/runtime/unsupported.cpp
    src/platform/input_mapping.cpp
    src/platform/close_game_menu.cpp
    src/platform/pc_settings_menu.cpp
    src/platform/pc_settings_hook.cpp
    src/platform/controls_sdl.cpp
    src/platform/controls_editor.cpp
    src/platform/controls_bridge.cpp
    src/graphics/controls_view.cpp
    src/graphics/controls_view_guest.cpp
    tools/build/controls_sprite_compile.cpp
    assets/ui/controllers/generic-pixel-v2.png
    src/platform/eeprom_store.cpp
    src/platform/rom_input.cpp
    src/platform/rom_cache.cpp
    src/platform/settings_store.cpp
    src/platform/run_options.cpp
    src/platform/window_mode_controller.cpp
    src/platform/config_cli.cpp
    src/platform/windows_delay_libraries.cpp
    src/platform/controller_slot.cpp
    src/platform/controller_mappings.cpp
    src/platform/controller_ports.cpp
    src/platform/qa_virtual_controllers.cpp
    src/platform/port_input.cpp
    src/platform/canonical_trace.cpp
    src/platform/guest_trace_hooks.cpp
    src/platform/keyboard_state.cpp
    src/platform/audio_output.cpp
    src/platform/diagnostic_log.cpp
    src/platform/linux_ai.cpp
    src/platform/linux_main.cpp
    src/platform/wav_capture.cpp
    src/graphics/rt64_context.cpp
    src/graphics/f3d_flat_shade.cpp
    src/graphics/menu_medal_wrap.cpp
    src/graphics/prompt_atlas.cpp
    src/graphics/prompt_atlas_probe.cpp
    src/graphics/training_prompt_hooks.cpp
    src/graphics/training_prompts.cpp
    src/graphics/rt64_renderer.cpp
    src/audio/audio_bridge.cpp
    config/recomp/microcodes.json
    config/recomp/audio-rsp.toml
    config/recomp/runtime-symbols.json
    config/recomp/ui_anchor_callsites.json
    tools/recomp/ui_anchor_hooks.py
    tools/build/RuntimeBuildIdentity.cmake
    tools/build/fetch_dependencies.py
    tools/build/verify_runtime.py
    tools/build/verify_microcode_inputs.py
    tools/build/patch_rt64_probe.py
    tools/build/rt64_frame_rate.py
    tools/build/rt64_rescue_hud_probe.py
    tools/build/rt64_rescue_hud_layout.py
    tools/build/rt64_pause_snapshot.py
    tools/build/rt64_ui_tag_patch.py
    tools/build/rt64_ui_anchor_policy.py
    tools/build/rt64_m6_inspector.py
    tools/build/build_windows.ps1
    tests/rt64_host_stubs.cpp
)
if(APPLE)
    list(APPEND TETRISPHERE_BUILD_INPUTS
        include/tetrisphere/clang_recomp_func.h
        include/tetrisphere/macos_libcxx_prelude.h
        tools/macos/Metal.cmake tools/macos/N64Recomp.cmake
        tools/macos/patch_metal.py tools/macos/audio_rsp.py
        tools/macos/Ultramodern.cmake tools/macos/patch_ultramodern.py)
endif()
set(TETRISPHERE_BUILD_INPUT_PATHS "")
foreach(INPUT IN LISTS TETRISPHERE_BUILD_INPUTS)
    list(APPEND TETRISPHERE_BUILD_INPUT_PATHS "${CMAKE_SOURCE_DIR}/${INPUT}")
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             ${TETRISPHERE_BUILD_INPUT_PATHS})
set(TETRISPHERE_BUILD_MATERIAL "${TETRISPHERE_MAP_ID}:${TETRISPHERE_CONFIG_ID}")
string(APPEND TETRISPHERE_BUILD_MATERIAL ":rt64_probe=${TETRISPHERE_RT64_PROBE}")
file(SHA256 "${TETRISPHERE_GENERATION_MANIFEST}" TETRISPHERE_MANIFEST_ID)
include("${CMAKE_SOURCE_DIR}/tools/build/RuntimeBuildIdentity.cmake")
tetrisphere_receipt_identity(N64MODERN_RUNTIME_RECEIPT_ID
                             "${N64MODERN_RUNTIME_RECEIPT}")
tetrisphere_receipt_identity(RT64_RECEIPT_ID "${RT64_RECEIPT}")
string(APPEND TETRISPHERE_BUILD_MATERIAL
       ":${TETRISPHERE_GENERATION_ID}:${TETRISPHERE_MANIFEST_ID}:"
       "${LOCKED_N64RECOMP_COMMIT}:${LOCKED_N64MODERNRUNTIME_COMMIT}:"
       "${N64MODERN_RUNTIME_SOURCE_ID}:${N64MODERN_RUNTIME_RECEIPT_ID}:"
       "${RT64_SOURCE_ID}:${RT64_RECEIPT_ID}${GENERATED_HASH_MATERIAL}")
foreach(INPUT IN LISTS TETRISPHERE_BUILD_INPUTS)
    file(SHA256 "${CMAKE_SOURCE_DIR}/${INPUT}" INPUT_HASH)
    string(APPEND TETRISPHERE_BUILD_MATERIAL ":${INPUT_HASH}")
endforeach()
tetrisphere_bind_runtime_identity(TETRISPHERE_BUILD_ID
    "${TETRISPHERE_BUILD_MATERIAL}"
    "${N64MODERN_RUNTIME_SOURCE_ID}:${RT64_SOURCE_ID}")

add_executable(tetrisphere_diag
    src/diagnostic/main.cpp
    src/platform/run_options.cpp
    src/diagnostic/indirect_dispatch.cpp
    src/diagnostic/rescue_pause_snapshot_stub.cpp
    src/platform/input_mapping.cpp
    src/platform/close_game_menu.cpp
    src/platform/pc_settings_menu.cpp
    src/platform/pc_settings_hook.cpp
    src/platform/controls_editor.cpp
    src/platform/controls_bridge.cpp
    src/graphics/controls_view.cpp
    src/graphics/controls_view_guest.cpp
    src/graphics/prompt_atlas_probe.cpp
    src/graphics/training_prompt_hooks.cpp
    src/runtime/runtime.cpp
    src/runtime/unsupported.cpp
    src/platform/eeprom_store.cpp
    src/platform/rom_input.cpp
    src/platform/rom_cache.cpp
    src/platform/guest_trace_hooks.cpp
    "${N64MODERN_RUNTIME}/librecomp/src/ai.cpp"
    "${N64MODERN_RUNTIME}/librecomp/src/cont.cpp"
    "${N64MODERN_RUNTIME}/librecomp/src/ultra_translation.cpp"
    "${N64MODERN_RUNTIME}/librecomp/src/vi.cpp"
    ${GENERATED_RECOMP_SOURCES}
)
add_library(tetrisphere_miniz STATIC "${RT64_ROOT}/src/contrib/miniz/miniz.c")
target_include_directories(tetrisphere_diag PRIVATE
    "${RT64_ROOT}/src/contrib/miniz")
target_link_libraries(tetrisphere_diag PRIVATE tetrisphere_miniz)

add_subdirectory("${N64MODERN_RUNTIME}/ultramodern"
                 "${CMAKE_BINARY_DIR}/n64modernruntime/ultramodern" EXCLUDE_FROM_ALL)
if(MSVC)
    get_target_property(ULTRAMODERN_COMPILE_OPTIONS ultramodern COMPILE_OPTIONS)
    if(ULTRAMODERN_COMPILE_OPTIONS)
        list(REMOVE_ITEM ULTRAMODERN_COMPILE_OPTIONS "-Wno-unused-parameter")
        set_property(TARGET ultramodern PROPERTY COMPILE_OPTIONS
                     "${ULTRAMODERN_COMPILE_OPTIONS}")
    endif()
endif()
add_dependencies(ultramodern verify_n64modernruntime)
if(APPLE AND mac_arch STREQUAL "arm64")
    include(tools/macos/Ultramodern.cmake)
endif()
add_dependencies(tetrisphere_diag verify_n64modernruntime)
add_dependencies(tetrisphere_diag verify_rt64)
add_executable(close_game_menu_test tests/close_game_menu_test.cpp
    src/platform/close_game_menu.cpp)
target_include_directories(close_game_menu_test PRIVATE
    "${CMAKE_SOURCE_DIR}/include" "${N64RECOMP_INCLUDE}")
if(MSVC)
    target_compile_options(close_game_menu_test PRIVATE /UNDEBUG)
else()
    target_compile_options(close_game_menu_test PRIVATE -UNDEBUG)
endif()
add_test(NAME close_game_menu COMMAND close_game_menu_test)

add_executable(controls_view_test tests/controls_view_test.cpp
    src/graphics/controls_view.cpp src/platform/controls_editor.cpp src/platform/pc_settings_menu.cpp src/platform/input_mapping.cpp)
target_include_directories(controls_view_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
if(MSVC)
    target_compile_options(controls_view_test PRIVATE /UNDEBUG)
else()
    target_compile_options(controls_view_test PRIVATE -UNDEBUG)
endif()
add_test(NAME controls_view COMMAND controls_view_test)
add_executable(controls_editor_test tests/controls_editor_test.cpp
    src/platform/controls_editor.cpp src/platform/input_mapping.cpp)
add_executable(controls_bridge_test tests/controls_bridge_test.cpp
    src/platform/controls_editor.cpp src/platform/controls_bridge.cpp src/platform/input_mapping.cpp)
foreach(CONTROLS_TARGET controls_editor_test controls_bridge_test)
    target_include_directories(${CONTROLS_TARGET} PRIVATE "${CMAKE_SOURCE_DIR}/include")
    if(MSVC)
        target_compile_options(${CONTROLS_TARGET} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${CONTROLS_TARGET} PRIVATE -UNDEBUG)
    endif()
endforeach()
add_test(NAME controls_editor COMMAND controls_editor_test)
add_test(NAME controls_bridge COMMAND controls_bridge_test)
add_executable(pc_settings_menu_test tests/pc_settings_menu_test.cpp
    src/platform/pc_settings_menu.cpp src/platform/input_mapping.cpp)
add_executable(pc_settings_hook_test tests/pc_settings_hook_test.cpp
    src/platform/pc_settings_hook.cpp src/platform/pc_settings_menu.cpp src/platform/input_mapping.cpp
    src/platform/controls_editor.cpp src/platform/controls_bridge.cpp)
foreach(PC_TARGET pc_settings_menu_test pc_settings_hook_test)
    target_include_directories(${PC_TARGET} PRIVATE "${CMAKE_SOURCE_DIR}/include" "${N64RECOMP_INCLUDE}")
    if(MSVC)
        target_compile_options(${PC_TARGET} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${PC_TARGET} PRIVATE -UNDEBUG)
    endif()
endforeach()
target_compile_definitions(pc_settings_hook_test PRIVATE TETRISPHERE_PC_SETTINGS_TEST)
add_test(NAME pc_settings_menu COMMAND pc_settings_menu_test)
add_test(NAME pc_settings_hook COMMAND pc_settings_hook_test)

add_executable(run_options_test tests/run_options_test.cpp src/platform/run_options.cpp)
target_include_directories(run_options_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
if(MSVC)
    target_compile_options(run_options_test PRIVATE /UNDEBUG)
else()
    target_compile_options(run_options_test PRIVATE -UNDEBUG)
endif()
add_test(NAME run_options COMMAND run_options_test)
add_executable(window_mode_controller_test tests/window_mode_controller_test.cpp
    src/platform/window_mode_controller.cpp)
target_include_directories(window_mode_controller_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
add_test(NAME window_mode_controller COMMAND window_mode_controller_test)

add_executable(runtime_contract_test
    tests/runtime_contract_test.cpp
    src/runtime/runtime.cpp
    src/runtime/unsupported.cpp
    src/platform/input_mapping.cpp
    src/platform/eeprom_store.cpp
    src/platform/wav_capture.cpp
)
target_include_directories(runtime_contract_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
target_include_directories(runtime_contract_test SYSTEM PRIVATE
    "${N64RECOMP_INCLUDE}"
    "${N64MODERN_RUNTIME}/ultramodern/include"
    "${N64MODERN_RUNTIME}/thirdparty"
    "${N64MODERN_RUNTIME}/thirdparty/concurrentqueue"
    "${CMAKE_SOURCE_DIR}/.local/deps/N64ModernRuntime/thirdparty/json")
target_link_libraries(runtime_contract_test PRIVATE ultramodern)
add_dependencies(runtime_contract_test verify_n64modernruntime)
if(MSVC)
    target_compile_options(runtime_contract_test PRIVATE /W4)
else()
    target_compile_options(runtime_contract_test PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME runtime_registry
    COMMAND runtime_contract_test --registry "${CMAKE_SOURCE_DIR}/config/recomp/runtime-symbols.json")
add_test(NAME runtime_unsupported
    COMMAND "${CMAKE_COMMAND}"
    -DTEST_EXECUTABLE=$<TARGET_FILE:runtime_contract_test>
    -DTEST_MODE=--unsupported
    -DEXPECTED_PATTERN=fatal_unsupported.*osPiStartDma.*0x80000000.*0x80001234.*runtime-contract-test
    -P "${CMAKE_SOURCE_DIR}/tests/assert_runtime_fatal.cmake")
add_test(NAME runtime_unknown
    COMMAND "${CMAKE_COMMAND}"
    -DTEST_EXECUTABLE=$<TARGET_FILE:runtime_contract_test>
    -DTEST_MODE=--unknown
    -DEXPECTED_PATTERN=fatal_unsupported.*unknown_system_call.*0x81234567.*0x80004321.*runtime-contract-test
    -P "${CMAKE_SOURCE_DIR}/tests/assert_runtime_fatal.cmake")
add_test(NAME runtime_concurrent_fatal
    COMMAND "${CMAKE_COMMAND}"
    -DTEST_EXECUTABLE=$<TARGET_FILE:runtime_contract_test>
    -DTEST_MODE=--concurrent-fatal
    -DEXPECTED_PATTERN=fatal_unsupported.*func_80029674.*0x80029674.*0x800295A8.*boot-thread-entry
    -DEXPECTED_JSON_LINES=1
    -P "${CMAKE_SOURCE_DIR}/tests/assert_runtime_fatal.cmake")
add_test(NAME runtime_modern_backends
    COMMAND runtime_contract_test --backends)
add_test(NAME runtime_initial_image_layout
    COMMAND runtime_contract_test --initial-image)
add_test(NAME runtime_ipl3_state
    COMMAND runtime_contract_test --ipl3-state)
add_test(NAME runtime_eeprom_probe
    COMMAND runtime_contract_test --eeprom-probe)
add_test(NAME runtime_eeprom_roundtrip
    COMMAND runtime_contract_test --eeprom-roundtrip)
add_test(NAME runtime_eeprom_persistence
    COMMAND runtime_contract_test --eeprom-persistence
            "${CMAKE_CURRENT_BINARY_DIR}/eeprom-persistence")
add_executable(eeprom_store_test
    tests/eeprom_store_test.cpp src/platform/eeprom_store.cpp)
target_include_directories(eeprom_store_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
add_test(NAME eeprom_interrupted_write
    COMMAND eeprom_store_test "${CMAKE_CURRENT_BINARY_DIR}/eeprom-store-test")
add_executable(settings_store_test tests/settings_store_test.cpp
    src/platform/settings_store.cpp src/platform/eeprom_store.cpp)
target_include_directories(settings_store_test PRIVATE "${CMAKE_SOURCE_DIR}/include"
    "${N64MODERN_RUNTIME}/thirdparty/json")
add_test(NAME settings_store_roundtrip
    COMMAND settings_store_test "${CMAKE_CURRENT_BINARY_DIR}/settings-store-test")
add_executable(config_gui_test tests/config_gui_test.cpp
    src/platform/config_gui.cpp src/platform/settings_store.cpp
    src/platform/eeprom_store.cpp)
target_include_directories(config_gui_test PRIVATE "${CMAKE_SOURCE_DIR}/include"
    "${N64MODERN_RUNTIME}/thirdparty/json")
add_test(NAME config_gui_graphics
    COMMAND config_gui_test "${CMAKE_CURRENT_BINARY_DIR}/config-gui-test")
add_executable(diagnostic_log_test tests/diagnostic_log_test.cpp
    src/platform/diagnostic_log.cpp)
target_include_directories(diagnostic_log_test PRIVATE "${CMAKE_SOURCE_DIR}/include"
    "${N64MODERN_RUNTIME}/thirdparty/json")
add_test(NAME diagnostic_log_metadata
    COMMAND diagnostic_log_test "${CMAKE_CURRENT_BINARY_DIR}")
add_executable(rom_input_test tests/rom_input_test.cpp src/platform/rom_input.cpp)
target_include_directories(rom_input_test PRIVATE "${CMAKE_SOURCE_DIR}/include"
    "${RT64_ROOT}/src/contrib/miniz")
target_link_libraries(rom_input_test PRIVATE tetrisphere_miniz)
add_test(NAME rom_input_formats
    COMMAND rom_input_test "${CMAKE_CURRENT_BINARY_DIR}/rom-input-test")
add_executable(rom_cache_test tests/rom_cache_test.cpp src/platform/rom_cache.cpp)
target_include_directories(rom_cache_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
add_test(NAME rom_cache_roundtrip
    COMMAND rom_cache_test "${CMAKE_CURRENT_BINARY_DIR}/rom-cache-test")
add_test(NAME rom_missing_actionable_error
    COMMAND "${CMAKE_COMMAND}" -DTEST_EXECUTABLE=$<TARGET_FILE:tetrisphere_diag>
            -P "${CMAKE_SOURCE_DIR}/tests/assert_rom_error.cmake")
add_test(NAME runtime_sdl_audio_pacing
    COMMAND runtime_contract_test --sdl-audio-pacing)
add_test(NAME runtime_wav_capture
    COMMAND runtime_contract_test --wav-capture
            "${CMAKE_CURRENT_BINARY_DIR}/runtime-wav-capture.wav")
add_test(NAME runtime_zero_retrace_wait
    COMMAND runtime_contract_test --zero-retrace-wait)
add_test(NAME runtime_controller_prompts
    COMMAND runtime_contract_test --controller-prompts)
add_executable(prompt_atlas_test tests/prompt_atlas_test.cpp
    src/graphics/prompt_atlas.cpp)
target_include_directories(prompt_atlas_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
add_test(NAME prompt_atlas_icons COMMAND prompt_atlas_test)
add_executable(f3d_flat_shade_test tests/f3d_flat_shade_test.cpp
    src/graphics/f3d_flat_shade.cpp)
target_include_directories(f3d_flat_shade_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
add_test(NAME f3d_flat_shade_vertex_flag COMMAND f3d_flat_shade_test)

add_executable(menu_medal_wrap_test tests/menu_medal_wrap_test.cpp
    src/graphics/menu_medal_wrap.cpp)
target_include_directories(menu_medal_wrap_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
if(MSVC)
    target_compile_options(menu_medal_wrap_test PRIVATE /UNDEBUG)
else()
    target_compile_options(menu_medal_wrap_test PRIVATE -UNDEBUG)
endif()
add_test(NAME menu_medal_wrap COMMAND menu_medal_wrap_test)
add_executable(menu_language_test tests/menu_language_test.cpp)
target_include_directories(menu_language_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
if(MSVC)
    target_compile_options(menu_language_test PRIVATE /UNDEBUG)
else()
    target_compile_options(menu_language_test PRIVATE -UNDEBUG)
endif()
add_test(NAME menu_language COMMAND menu_language_test)
add_executable(menu_medal_trace_test tests/menu_medal_trace_test.cpp)
target_include_directories(menu_medal_trace_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
add_test(NAME menu_medal_trace_return COMMAND menu_medal_trace_test)
add_executable(training_prompts_test tests/training_prompts_test.cpp
    src/graphics/training_prompts.cpp src/platform/input_mapping.cpp)
target_include_directories(training_prompts_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
add_test(NAME training_prompts COMMAND training_prompts_test)
add_test(NAME runtime_build_identity
    COMMAND "${CMAKE_COMMAND}"
    -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
    -P "${CMAKE_SOURCE_DIR}/tests/assert_runtime_build_identity.cmake")

add_executable(microcode_contract_test
    tests/microcode_contract_test.cpp
    src/graphics/rt64_renderer.cpp
    src/audio/audio_bridge.cpp
)
add_dependencies(microcode_contract_test verify_rt64)
target_include_directories(microcode_contract_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
if(MSVC)
    target_compile_options(microcode_contract_test PRIVATE /W4)
else()
    target_compile_options(microcode_contract_test PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME microcode_unit COMMAND microcode_contract_test --unit)
add_test(NAME microcode_python
    COMMAND "${Python3_EXECUTABLE}" -m unittest tests.test_m1_microcode)
set_tests_properties(microcode_python PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
add_test(NAME rt64_probe_patch
    COMMAND "${Python3_EXECUTABLE}" -m unittest tests.test_rt64_probe_patch)
set_tests_properties(rt64_probe_patch PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
add_test(NAME rt64_m6_inspector_patch
    COMMAND "${Python3_EXECUTABLE}" -m unittest tests.test_rt64_m6_inspector_patch)
set_tests_properties(rt64_m6_inspector_patch PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

if(APPLE AND mac_arch STREQUAL "arm64")
    add_executable(macos_conversions_test tests/macos_conversions_test.cpp)
    target_include_directories(macos_conversions_test PRIVATE
        "${CMAKE_SOURCE_DIR}/include" "${N64RECOMP_INCLUDE}")
    target_compile_options(macos_conversions_test PRIVATE -UNDEBUG)
    add_test(NAME macos_conversions COMMAND macos_conversions_test)
endif()

set(MICROCODE_LIVE_INPUTS
    TETRISPHERE_RSP_RECOMP_SOURCE
    TETRISPHERE_GRAPHICS_SNAPSHOT
    TETRISPHERE_GRAPHICS_COMMANDS
    TETRISPHERE_AUDIO_SNAPSHOT)
set(MICROCODE_LIVE_ENABLED TRUE)
set(MICROCODE_LIVE_INPUT_COUNT 0)
foreach(INPUT_NAME IN LISTS MICROCODE_LIVE_INPUTS)
    if("${${INPUT_NAME}}" STREQUAL "")
        set(MICROCODE_LIVE_ENABLED FALSE)
    elseif(NOT EXISTS "${${INPUT_NAME}}")
        message(FATAL_ERROR "${INPUT_NAME} does not exist: ${${INPUT_NAME}}")
    else()
        math(EXPR MICROCODE_LIVE_INPUT_COUNT "${MICROCODE_LIVE_INPUT_COUNT} + 1")
    endif()
endforeach()
if(MICROCODE_LIVE_INPUT_COUNT GREATER 0 AND NOT MICROCODE_LIVE_ENABLED)
    message(FATAL_ERROR
        "Live microcode diagnostic requires all four private capture/RSP inputs")
endif()
if(MICROCODE_LIVE_ENABLED)
    set(MICROCODE_MANIFEST "${CMAKE_SOURCE_DIR}/config/recomp/microcodes.json")
    set(MICROCODE_RECEIPT "${CMAKE_BINARY_DIR}/microcode-input-verification.json")
    execute_process(
        COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/tools/build/verify_microcode_inputs.py"
                --manifest "${MICROCODE_MANIFEST}"
                --graphics-snapshot "${TETRISPHERE_GRAPHICS_SNAPSHOT}"
                --graphics-commands "${TETRISPHERE_GRAPHICS_COMMANDS}"
                --audio-snapshot "${TETRISPHERE_AUDIO_SNAPSHOT}"
                --receipt "${MICROCODE_RECEIPT}"
        RESULT_VARIABLE MICROCODE_VERIFY_RESULT
        OUTPUT_VARIABLE MICROCODE_VERIFY_STDOUT
        ERROR_VARIABLE MICROCODE_VERIFY_STDERR)
    if(NOT MICROCODE_VERIFY_RESULT EQUAL 0)
        message(FATAL_ERROR "Microcode input verification failed: "
            "${MICROCODE_VERIFY_STDOUT}${MICROCODE_VERIFY_STDERR}")
    endif()
    file(READ "${MICROCODE_RECEIPT}" MICROCODE_RECEIPT_JSON)
    string(JSON MICROCODE_SOURCE_ID GET "${MICROCODE_RECEIPT_JSON}" source_identity)
    add_custom_target(verify_microcode_inputs ALL
        COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/tools/build/verify_microcode_inputs.py"
                --manifest "${MICROCODE_MANIFEST}"
                --graphics-snapshot "${TETRISPHERE_GRAPHICS_SNAPSHOT}"
                --graphics-commands "${TETRISPHERE_GRAPHICS_COMMANDS}"
                --audio-snapshot "${TETRISPHERE_AUDIO_SNAPSHOT}"
                --receipt "${MICROCODE_RECEIPT}"
                --expected-source-identity "${MICROCODE_SOURCE_ID}"
        COMMENT "Verifying exact private microcode inputs"
        VERBATIM)
elseif(APPLE AND BLOCKSPHERE_MACOS_AUDIO_SOURCE)
    if(BLOCKSPHERE_MACOS_RSPRECOMP OR TETRISPHERE_ROM)
        message(FATAL_ERROR "Do not mix the distribution and personal build inputs")
    endif()
    set(TETRISPHERE_RSP_RECOMP_SOURCE "${BLOCKSPHERE_MACOS_AUDIO_SOURCE}")
    file(SHA256 "${TETRISPHERE_RSP_RECOMP_SOURCE}" audio_sha)
    if(NOT audio_sha STREQUAL "f2a204730f0ba68454b7cdee4613d34b03326f57bffedd56f888019f600d1417")
        message(FATAL_ERROR "Unexpected audio RSP source")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${TETRISPHERE_RSP_RECOMP_SOURCE}")
    add_custom_target(verify_microcode_inputs
        COMMAND "${CMAKE_COMMAND}" -E compare_files
            "${TETRISPHERE_RSP_RECOMP_SOURCE}" "${CMAKE_BINARY_DIR}/verified-audio.c")
    configure_file("${TETRISPHERE_RSP_RECOMP_SOURCE}" "${CMAKE_BINARY_DIR}/verified-audio.c" COPYONLY)
elseif(APPLE AND BLOCKSPHERE_MACOS_RSPRECOMP)
    # Separate, explicit Mac build path. Never accept a partial set of captures.
    set(TETRISPHERE_RSP_RECOMP_SOURCE "${CMAKE_BINARY_DIR}/audio-rsp-recompiled.c")
    set(mac_audio_command "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/macos/audio_rsp.py"
        "${TETRISPHERE_ROM}" "${BLOCKSPHERE_MACOS_RSPRECOMP}" "${TETRISPHERE_RSP_RECOMP_SOURCE}")
    execute_process(COMMAND ${mac_audio_command} COMMAND_ERROR_IS_FATAL ANY)
    add_custom_target(verify_microcode_inputs ALL
        COMMAND ${mac_audio_command} --verify
        COMMENT "Checking ROM, audio microcode and regenerated RSP source" VERBATIM)
endif()

if(MICROCODE_LIVE_ENABLED OR (APPLE AND (BLOCKSPHERE_MACOS_RSPRECOMP OR BLOCKSPHERE_MACOS_AUDIO_SOURCE)))
    set(RT64_STATIC ON CACHE BOOL "Build locked RT64 statically" FORCE)
    if(APPLE)
        set(RT64_SDL_WINDOW_VULKAN OFF CACHE BOOL "Use native Metal" FORCE)
    else()
        set(RT64_SDL_WINDOW_VULKAN ON CACHE BOOL "Use the host SDL Vulkan window" FORCE)
        set(NFD_PORTAL ON CACHE BOOL "Use xdg-desktop-portal without GTK headers" FORCE)
    endif()
    set(TETRISPHERE_SAVED_BUILD_TESTING "${BUILD_TESTING}")
    set(BUILD_TESTING OFF)
    add_subdirectory("${RT64_ROOT}" "${CMAKE_BINARY_DIR}/rt64" EXCLUDE_FROM_ALL)
    if(APPLE)
        include(tools/macos/Metal.cmake)
    endif()
    add_executable(controls_sprite_compile tools/build/controls_sprite_compile.cpp)
    target_include_directories(controls_sprite_compile PRIVATE "${RT64_ROOT}/src/contrib/stb")
    set(CONTROLS_SPRITE_HEADER "${CMAKE_BINARY_DIR}/controls_sprite_data.h")
    add_custom_command(OUTPUT "${CONTROLS_SPRITE_HEADER}"
        COMMAND controls_sprite_compile
            "${CMAKE_SOURCE_DIR}/assets/ui/controllers/generic-pixel-v2.png" "${CONTROLS_SPRITE_HEADER}"
        DEPENDS controls_sprite_compile "${CMAKE_SOURCE_DIR}/assets/ui/controllers/generic-pixel-v2.png"
        VERBATIM)
    add_custom_target(controls_sprite_data DEPENDS "${CONTROLS_SPRITE_HEADER}")

    set(RT64_COPY_OUTPUT "${CMAKE_BINARY_DIR}/rt64-copy-src")
    set(RT64_COPY_ARGS --rt64-root "${RT64_ROOT}" --output "${RT64_COPY_OUTPUT}")
    set(RT64_COPY_NAMES rt64_application.cpp rt64_state.cpp
        rt64_projection_processor.cpp rt64_framebuffer_renderer.cpp
        rt64_framebuffer_manager.cpp rt64_workload_queue.cpp rt64_present_queue.cpp
        rt64_interpreter.cpp rt64_rdp.cpp rt64_rsp.cpp rt64_dynamic_libraries.cpp)
    if(TETRISPHERE_RT64_PROBE)
        list(APPEND RT64_COPY_ARGS --probe)
    endif()
    execute_process(
        COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/tools/build/patch_rt64_probe.py" ${RT64_COPY_ARGS}
        RESULT_VARIABLE RT64_COPY_RESULT
        OUTPUT_VARIABLE RT64_COPY_STDOUT
        ERROR_VARIABLE RT64_COPY_STDERR)
    if(NOT RT64_COPY_RESULT EQUAL 0)
        message(FATAL_ERROR "RT64 copied source verification failed: "
            "${RT64_COPY_STDOUT}${RT64_COPY_STDERR}")
    endif()
    get_target_property(RT64_COPY_TARGET_SOURCES rt64 SOURCES)
    set(RT64_COPY_REPLACED_SOURCES "")
    foreach(RT64_COPY_NAME IN LISTS RT64_COPY_NAMES)
        if(RT64_COPY_NAME STREQUAL "rt64_projection_processor.cpp" OR
           RT64_COPY_NAME STREQUAL "rt64_framebuffer_renderer.cpp")
            set(RT64_COPY_DIRECTORY "render")
        elseif(RT64_COPY_NAME STREQUAL "rt64_dynamic_libraries.cpp")
            set(RT64_COPY_DIRECTORY "common")
        else()
            set(RT64_COPY_DIRECTORY "hle")
        endif()
        set(RT64_COPY_ORIGINAL "${RT64_ROOT}/src/${RT64_COPY_DIRECTORY}/${RT64_COPY_NAME}")
        set(RT64_COPY_COUNT 0)
        foreach(RT64_COPY_SOURCE IN LISTS RT64_COPY_TARGET_SOURCES)
            if(RT64_COPY_SOURCE STREQUAL RT64_COPY_ORIGINAL)
                math(EXPR RT64_COPY_COUNT "${RT64_COPY_COUNT} + 1")
            endif()
        endforeach()
        if(NOT RT64_COPY_COUNT EQUAL 1)
            message(FATAL_ERROR "RT64 copy expected one source ${RT64_COPY_ORIGINAL}; "
                "found ${RT64_COPY_COUNT}")
        endif()
        list(REMOVE_ITEM RT64_COPY_TARGET_SOURCES "${RT64_COPY_ORIGINAL}")
        list(APPEND RT64_COPY_REPLACED_SOURCES "${RT64_COPY_OUTPUT}/${RT64_COPY_NAME}")
    endforeach()
    list(APPEND RT64_COPY_TARGET_SOURCES ${RT64_COPY_REPLACED_SOURCES})
    set_property(TARGET rt64 PROPERTY SOURCES "${RT64_COPY_TARGET_SOURCES}")
    target_include_directories(rt64 PRIVATE "${RT64_ROOT}/src/common" "${RT64_ROOT}/src/hle" "${RT64_ROOT}/src/render" "${RT64_ROOT}/src" "${CMAKE_SOURCE_DIR}/include")
    set(BUILD_TESTING "${TETRISPHERE_SAVED_BUILD_TESTING}")
    if(WIN32)
        set(TETRISPHERE_SDL_INCLUDE_DIRS
            "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/include")
        set(TETRISPHERE_SDL_LIBRARIES
            "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64/SDL2.lib"
            "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64/SDL2main.lib")
    else()
        if(APPLE)
            # RT64 finds SDL2 in its own directory scope; repeat the lookup so
            # SDL2_INCLUDE_DIRS and the SDL2::SDL2 target exist here as well.
            find_package(SDL2 REQUIRED)
        endif()
        set(TETRISPHERE_SDL_INCLUDE_DIRS ${SDL2_INCLUDE_DIRS})
        set(TETRISPHERE_SDL_LIBRARIES ${SDL2_LIBRARIES})
    endif()
    set_source_files_properties("${TETRISPHERE_RSP_RECOMP_SOURCE}"
        PROPERTIES LANGUAGE CXX)
    get_filename_component(TETRISPHERE_RSP_SOURCE_DIRECTORY
        "${TETRISPHERE_RSP_RECOMP_SOURCE}" DIRECTORY)
    if(MSVC)
        set_property(SOURCE "${TETRISPHERE_RSP_RECOMP_SOURCE}" APPEND
            PROPERTY COMPILE_OPTIONS
            "/pathmap:${TETRISPHERE_RSP_SOURCE_DIRECTORY}=generated/rsp")
    else()
        # Keep __FILE__ in generated audio diagnostics independent of the build host.
        set_property(SOURCE "${TETRISPHERE_RSP_RECOMP_SOURCE}" APPEND
            PROPERTY COMPILE_OPTIONS "-w"
            "-ffile-prefix-map=${TETRISPHERE_RSP_SOURCE_DIRECTORY}=generated/rsp")
    endif()
    if(MICROCODE_LIVE_ENABLED)
        add_executable(microcode_live_test
            tests/microcode_contract_test.cpp
            tests/rt64_host_stubs.cpp
            src/graphics/rt64_renderer.cpp
            src/audio/audio_bridge.cpp
            "${TETRISPHERE_RSP_RECOMP_SOURCE}"
            "${N64MODERN_RUNTIME}/librecomp/src/rsp.cpp"
        )
        target_compile_definitions(microcode_live_test PRIVATE
            TETRISPHERE_MICROCODE_LIVE HLSL_CPU
            IMGUI_IMPL_VULKAN_NO_PROTOTYPES)
        if(NOT MSVC)
            target_compile_definitions(microcode_live_test PRIVATE FFX_GCC)
        else()
            target_compile_definitions(microcode_live_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
        endif()
        target_include_directories(microcode_live_test PRIVATE
            "${CMAKE_SOURCE_DIR}/include"
            "${CMAKE_BINARY_DIR}/src"
            "${RT64_ROOT}/src"
            "${RT64_ROOT}/src/contrib"
            "${RT64_ROOT}/src/contrib/hlslpp/include"
            "${RT64_ROOT}/src/contrib/imgui"
            "${RT64_ROOT}/src/contrib/mupen64plus-core/src/api"
            "${N64MODERN_RUNTIME}/librecomp/include"
            "${N64MODERN_RUNTIME}/librecomp/include/librecomp"
            "${N64MODERN_RUNTIME}/ultramodern/include"
            "${N64RECOMP_INCLUDE}"
            ${TETRISPHERE_SDL_INCLUDE_DIRS})
        target_link_libraries(microcode_live_test PRIVATE rt64 ${TETRISPHERE_SDL_LIBRARIES})
        add_dependencies(microcode_live_test verify_rt64 verify_microcode_inputs)
        if(MSVC)
            target_compile_options(microcode_live_test PRIVATE /W4)
        else()
            target_compile_options(microcode_live_test PRIVATE
                -Wall -Wextra -Wpedantic ${TETRISPHERE_SIMD_FLAGS})
        endif()
        add_test(NAME microcode_live
            COMMAND microcode_live_test --live
                "${TETRISPHERE_GRAPHICS_SNAPSHOT}"
                "${TETRISPHERE_GRAPHICS_COMMANDS}"
                "${TETRISPHERE_AUDIO_SNAPSHOT}")
        set_tests_properties(microcode_live PROPERTIES TIMEOUT 15)
    endif()

    add_executable(tetrisphere-m1
        src/diagnostic/main.cpp
        src/platform/run_options.cpp
        src/platform/window_mode_controller.cpp
        src/diagnostic/indirect_dispatch.cpp
        src/graphics/prompt_atlas.cpp
        src/graphics/prompt_atlas_probe.cpp
        src/graphics/training_prompt_hooks.cpp
        src/graphics/training_prompts.cpp
        src/platform/controller_mappings.cpp
        src/platform/controls_sdl.cpp
        src/platform/linux_main.cpp
        src/platform/close_game_menu.cpp
    src/platform/pc_settings_menu.cpp
    src/platform/pc_settings_hook.cpp
    src/platform/controls_editor.cpp
    src/platform/controls_bridge.cpp
    src/graphics/controls_view.cpp
    src/graphics/controls_view_guest.cpp
        src/platform/linux_ai.cpp
        src/platform/wav_capture.cpp
        src/platform/eeprom_store.cpp
        src/platform/rom_input.cpp
        src/platform/rom_cache.cpp
        src/platform/settings_store.cpp
        src/platform/controller_slot.cpp
        src/platform/controller_ports.cpp
        src/platform/qa_virtual_controllers.cpp
        src/platform/port_input.cpp
        src/platform/canonical_trace.cpp
        src/platform/guest_trace_hooks.cpp
        src/platform/keyboard_state.cpp
        src/platform/audio_output.cpp
        src/platform/diagnostic_log.cpp
        src/platform/input_mapping.cpp
        src/graphics/rt64_context.cpp
        src/graphics/f3d_flat_shade.cpp
        src/graphics/menu_medal_wrap.cpp
        src/runtime/runtime.cpp
        src/runtime/unsupported.cpp
        "${TETRISPHERE_RSP_RECOMP_SOURCE}"
        "${N64MODERN_RUNTIME}/librecomp/src/cont.cpp"
        "${N64MODERN_RUNTIME}/librecomp/src/rsp.cpp"
        "${N64MODERN_RUNTIME}/librecomp/src/ultra_translation.cpp"
        "${N64MODERN_RUNTIME}/librecomp/src/vi.cpp"
        ${GENERATED_RECOMP_SOURCES})
    option(TETRISPHERE_GLIBC_243_RELEASE "Use the pre-2.44 glibc ABI for sinh on Linux x86-64" OFF)
    if(TETRISPHERE_GLIBC_243_RELEASE)
        if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR
           NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
            message(FATAL_ERROR "TETRISPHERE_GLIBC_243_RELEASE requires Linux x86-64 with glibc")
        endif()
        target_sources(tetrisphere-m1 PRIVATE src/platform/glibc_sinh.c)
        target_link_options(tetrisphere-m1 PRIVATE "LINKER:--wrap=sinh")
    endif()
    include(cmake/RetroAchievements.cmake)
    add_dependencies(tetrisphere-m1 controls_sprite_data)
    target_include_directories(tetrisphere-m1 PRIVATE "${CMAKE_BINARY_DIR}")
    target_compile_definitions(tetrisphere-m1 PRIVATE
        TETRISPHERE_LINUX_DEMO HLSL_CPU IMGUI_IMPL_VULKAN_NO_PROTOTYPES
        TETRISPHERE_BUILD_ID="${TETRISPHERE_BUILD_ID}"
        TETRISPHERE_MAP_ID="${TETRISPHERE_MAP_ID}")
    if(NOT MSVC)
        target_compile_definitions(tetrisphere-m1 PRIVATE FFX_GCC)
    else()
        # Keep the Windows min/max macros out of RT64 and hlslpp headers.
        target_compile_definitions(tetrisphere-m1 PRIVATE NOMINMAX)
    endif()
    target_include_directories(tetrisphere-m1 PRIVATE
        "${CMAKE_SOURCE_DIR}/include"
        "${TETRISPHERE_GENERATED_DIR}"
        "${N64MODERN_RUNTIME}/librecomp/src"
        "${N64MODERN_RUNTIME}/librecomp/include"
        "${N64MODERN_RUNTIME}/librecomp/include/librecomp"
        "${N64MODERN_RUNTIME}/thirdparty/xxHash"
        "${RT64_ROOT}/src"
        "${RT64_ROOT}/src/contrib"
        "${RT64_ROOT}/src/contrib/miniz"
        "${RT64_ROOT}/src/contrib/hlslpp/include"
        "${RT64_ROOT}/src/contrib/imgui"
        "${RT64_ROOT}/src/contrib/mupen64plus-core/src/api"
        "${CMAKE_BINARY_DIR}/src")
    target_include_directories(tetrisphere-m1 SYSTEM PRIVATE
        "${N64RECOMP_INCLUDE}"
        "${N64MODERN_RUNTIME}/ultramodern/include"
        "${N64MODERN_RUNTIME}/thirdparty"
        "${N64MODERN_RUNTIME}/thirdparty/concurrentqueue"
        "${N64MODERN_RUNTIME}/thirdparty/json"
        ${TETRISPHERE_SDL_INCLUDE_DIRS})
    target_link_libraries(tetrisphere-m1 PRIVATE ultramodern rt64
                          tetrisphere_miniz
                          ${TETRISPHERE_SDL_LIBRARIES})
    if(APPLE)
        target_link_libraries(tetrisphere-m1 PRIVATE "-framework CoreFoundation"
            "-framework AppKit" "-framework QuartzCore")
    endif()
    add_executable(audio_output_test tests/audio_output_test.cpp
        src/platform/audio_output.cpp)
    if(NOT WIN32 AND NOT APPLE)
        find_path(TETRISPHERE_AUDIO_SDL_INCLUDE SDL.h
            HINTS "/home/linuxbrew/.linuxbrew/include" PATH_SUFFIXES SDL2)
        find_library(TETRISPHERE_AUDIO_SDL_LIBRARY SDL2
            HINTS "/home/linuxbrew/.linuxbrew/lib")
    endif()
    target_include_directories(audio_output_test PRIVATE
        "${CMAKE_SOURCE_DIR}/include" ${TETRISPHERE_SDL_INCLUDE_DIRS}
        ${TETRISPHERE_AUDIO_SDL_INCLUDE})
    target_link_libraries(audio_output_test PRIVATE ${TETRISPHERE_SDL_LIBRARIES}
        ${TETRISPHERE_AUDIO_SDL_LIBRARY})
    if(WIN32)
        target_link_directories(audio_output_test PRIVATE
            "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64")
    endif()
    add_test(NAME audio_device_recovery COMMAND audio_output_test)
    add_executable(tetrisphere-config
        src/platform/config_cli.cpp src/platform/config_gui.cpp
        src/platform/settings_store.cpp
        src/platform/eeprom_store.cpp)
    target_include_directories(tetrisphere-config PRIVATE
        "${CMAKE_SOURCE_DIR}/include"
        "${N64MODERN_RUNTIME}/thirdparty/json"
        ${TETRISPHERE_SDL_INCLUDE_DIRS})
    target_link_libraries(tetrisphere-config PRIVATE ${TETRISPHERE_SDL_LIBRARIES})
    if(UNIX AND NOT APPLE)
        set_target_properties(tetrisphere-m1 PROPERTIES
            BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "$ORIGIN/lib")
        set_target_properties(tetrisphere-config PROPERTIES
            BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "$ORIGIN/lib")
    elseif(APPLE)
        # One copy shared by the executables, even in a parallel build.
        set(framework "${CMAKE_SOURCE_DIR}/.local/macos/SDL2.framework")
        if(NOT EXISTS "${framework}/Versions/A/SDL2")
            message(FATAL_ERROR "Copy SDL2.framework into .local/macos as described in docs/BUILD_MACOS.md")
        endif()
        add_custom_target(macos_sdl
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/lib"
            COMMAND /usr/bin/ditto "${framework}" "${CMAKE_BINARY_DIR}/lib/SDL2.framework"
            VERBATIM)
    endif()
    if(WIN32)
        target_link_directories(tetrisphere-config PRIVATE
            "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64")
    elseif(NOT APPLE)
        find_path(TETRISPHERE_CONFIG_SDL_INCLUDE SDL.h
            HINTS "/home/linuxbrew/.linuxbrew/include" PATH_SUFFIXES SDL2)
        find_library(TETRISPHERE_CONFIG_SDL_LIBRARY SDL2
            HINTS "/home/linuxbrew/.linuxbrew/lib")
        if(NOT TETRISPHERE_CONFIG_SDL_INCLUDE OR NOT TETRISPHERE_CONFIG_SDL_LIBRARY)
            message(FATAL_ERROR "SDL2 development files are required for tetrisphere-config")
        endif()
        target_include_directories(tetrisphere-config PRIVATE
            "${TETRISPHERE_CONFIG_SDL_INCLUDE}")
        target_link_libraries(tetrisphere-config PRIVATE
            "${TETRISPHERE_CONFIG_SDL_LIBRARY}")
    endif()
    add_test(NAME config_cli
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/config_cli_test.py"
                $<TARGET_FILE:tetrisphere-config> "${CMAKE_CURRENT_BINARY_DIR}")
    # The Windows/Linux package installer expects a release payload. The Mac
    # build uses its native personal bundle instead.
    if(NOT APPLE)
        add_executable(blocksphere-launcher WIN32
            src/launcher/main.cpp src/launcher/launcher_backend.cpp src/launcher/steam_artwork.cpp
            src/platform/rom_input.cpp src/platform/rom_cache.cpp
            src/platform/controller_mappings.cpp src/platform/input_mapping.cpp
            "${RT64_ROOT}/src/contrib/imgui/backends/imgui_impl_sdl2.cpp"
            "${RT64_ROOT}/src/contrib/imgui/backends/imgui_impl_sdlrenderer2.cpp")
        target_include_directories(blocksphere-launcher PRIVATE
            "${CMAKE_SOURCE_DIR}/include" "${RT64_ROOT}/src" "${RT64_ROOT}/src/imgui"
            "${RT64_ROOT}/src/contrib/imgui" "${RT64_ROOT}/src/contrib/imgui/backends"
            "${RT64_ROOT}/src/contrib/stb" "${RT64_ROOT}/src/contrib/miniz"
            ${TETRISPHERE_SDL_INCLUDE_DIRS} ${TETRISPHERE_CONFIG_SDL_INCLUDE})
        target_compile_definitions(blocksphere-launcher PRIVATE BLOCKSPHERE_VERSION="${PROJECT_VERSION}")
        target_link_libraries(blocksphere-launcher PRIVATE rt64 tetrisphere_miniz
            ${TETRISPHERE_SDL_LIBRARIES} ${TETRISPHERE_CONFIG_SDL_LIBRARY})
        add_dependencies(blocksphere-launcher verify_rt64)
        if(WIN32)
            target_include_directories(blocksphere-launcher PRIVATE "${RT64_ROOT}/src/contrib")
            target_compile_definitions(blocksphere-launcher PRIVATE NOMINMAX)
            target_link_directories(blocksphere-launcher PRIVATE
                "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64")
            configure_file(assets/launcher/icon.rc.in launcher-icon.rc @ONLY)
            target_sources(blocksphere-launcher PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/launcher-icon.rc")
            target_link_libraries(blocksphere-launcher PRIVATE Advapi32 winhttp)
            if(MSVC)
                target_compile_options(blocksphere-launcher PRIVATE /utf-8)
            endif()
        else()
            set_target_properties(blocksphere-launcher PROPERTIES
                BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "$ORIGIN/lib")
        endif()
        add_custom_command(TARGET blocksphere-launcher POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:blocksphere-launcher>/launcher-assets"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_SOURCE_DIR}/assets/launcher/Inter.ttf"
                "${CMAKE_SOURCE_DIR}/assets/launcher/OFL-Inter.txt"
                "$<TARGET_FILE_DIR:blocksphere-launcher>/launcher-assets"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_SOURCE_DIR}/assets/branding/tetrisphere-official-icon.png"
                "$<TARGET_FILE_DIR:blocksphere-launcher>/launcher-assets/icon.png"
            VERBATIM)
    endif()
    add_test(NAME portable_data
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/portable_data_test.py"
                $<TARGET_FILE:tetrisphere-config> "${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME recomplauncher_setup
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/recomplauncher_setup_test.py"
                $<TARGET_FILE:tetrisphere-m1> "${CMAKE_CURRENT_BINARY_DIR}" "${TETRISPHERE_ROM}")
    add_executable(controls_sdl_test tests/controls_sdl_test.cpp
        src/platform/controls_sdl.cpp src/platform/controls_editor.cpp src/platform/controls_bridge.cpp src/platform/pc_settings_hook.cpp src/platform/pc_settings_menu.cpp src/platform/input_mapping.cpp)
    target_include_directories(controls_sdl_test PRIVATE "${CMAKE_SOURCE_DIR}/include" "${N64RECOMP_INCLUDE}" ${TETRISPHERE_SDL_INCLUDE_DIRS} ${TETRISPHERE_CONFIG_SDL_INCLUDE})
    if(MSVC)
        target_compile_options(controls_sdl_test PRIVATE /UNDEBUG)
    else()
        target_compile_options(controls_sdl_test PRIVATE -UNDEBUG)
    endif()
    add_test(NAME controls_sdl COMMAND controls_sdl_test)
    add_executable(controller_slot_test tests/controller_slot_test.cpp
        src/platform/controller_slot.cpp)
    add_custom_command(TARGET tetrisphere-m1 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/assets/controllers/gamecontrollerdb.txt"
            "$<TARGET_FILE_DIR:tetrisphere-m1>/gamecontrollerdb.txt")
    add_executable(controller_mappings_test tests/controller_mappings_test.cpp
        src/platform/controller_mappings.cpp src/platform/controller_ports.cpp)
    add_executable(controller_ports_test tests/controller_ports_test.cpp
        src/platform/controller_ports.cpp)
    add_executable(qa_virtual_controllers_test tests/qa_virtual_controllers_test.cpp
        src/platform/qa_virtual_controllers.cpp src/platform/controller_ports.cpp)
    add_executable(port_input_test tests/port_input_test.cpp
        src/platform/port_input.cpp)
    add_executable(canonical_trace_test tests/canonical_trace_test.cpp
        src/platform/canonical_trace.cpp)
    add_executable(guest_trace_hooks_test tests/guest_trace_hooks_test.cpp
        src/platform/guest_trace_hooks.cpp src/platform/canonical_trace.cpp)
    add_executable(rt64_graphics_config_test tests/rt64_graphics_config_test.cpp)
    add_executable(keyboard_state_test tests/keyboard_state_test.cpp
        src/platform/keyboard_state.cpp src/platform/input_mapping.cpp)
    foreach(INPUT_TARGET controller_mappings_test controller_slot_test controller_ports_test
            qa_virtual_controllers_test
            port_input_test keyboard_state_test)
        target_include_directories(${INPUT_TARGET} PRIVATE "${CMAKE_SOURCE_DIR}/include"
            ${TETRISPHERE_SDL_INCLUDE_DIRS} ${TETRISPHERE_CONFIG_SDL_INCLUDE})
    endforeach()
    target_include_directories(qa_virtual_controllers_test PRIVATE
        "${N64MODERN_RUNTIME}/thirdparty/json")
    target_include_directories(canonical_trace_test PRIVATE "${CMAKE_SOURCE_DIR}/include")
    target_include_directories(guest_trace_hooks_test PRIVATE
        "${CMAKE_SOURCE_DIR}/include" "${N64RECOMP_INCLUDE}")
    target_include_directories(rt64_graphics_config_test PRIVATE
        "${CMAKE_SOURCE_DIR}/include"
        "${N64MODERN_RUNTIME}/ultramodern/include"
        "${N64MODERN_RUNTIME}/librecomp/include"
        "${N64MODERN_RUNTIME}/thirdparty")
    target_compile_definitions(guest_trace_hooks_test PRIVATE TETRISPHERE_LINUX_DEMO)
    target_link_libraries(controller_mappings_test PRIVATE ${TETRISPHERE_SDL_LIBRARIES} ${TETRISPHERE_CONFIG_SDL_LIBRARY})
    if(WIN32)
        target_link_directories(controller_mappings_test PRIVATE
            "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64")
    endif()
    target_link_libraries(controller_slot_test PRIVATE ${TETRISPHERE_SDL_LIBRARIES})
    target_link_libraries(controller_ports_test PRIVATE ${TETRISPHERE_SDL_LIBRARIES})
    target_link_libraries(qa_virtual_controllers_test PRIVATE ${TETRISPHERE_SDL_LIBRARIES})
    if(APPLE)
        # Standalone test targets also need the staged SDL framework at runtime.
        foreach(target tetrisphere-m1 tetrisphere-config audio_output_test
                controller_mappings_test controller_slot_test controller_ports_test
                qa_virtual_controllers_test)
            add_dependencies(${target} macos_sdl)
            set_target_properties(${target} PROPERTIES
                BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "@executable_path/lib")
        endforeach()
    endif()
    if(WIN32)
        target_link_directories(controller_slot_test PRIVATE
            "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64")
        target_link_directories(controller_ports_test PRIVATE
            "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64")
        target_link_directories(qa_virtual_controllers_test PRIVATE
            "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64")
    else()
        target_link_libraries(controller_slot_test PRIVATE
            "${TETRISPHERE_CONFIG_SDL_LIBRARY}")
        target_link_libraries(controller_ports_test PRIVATE
            "${TETRISPHERE_CONFIG_SDL_LIBRARY}")
        target_link_libraries(qa_virtual_controllers_test PRIVATE
            "${TETRISPHERE_CONFIG_SDL_LIBRARY}")
    endif()
    add_test(NAME controller_reconnect COMMAND controller_slot_test)
    add_test(NAME controller_two_ports COMMAND controller_ports_test)
    add_test(NAME controller_community_mappings COMMAND controller_mappings_test "${CMAKE_CURRENT_BINARY_DIR}/mapping-test")
    add_test(NAME controller_explicit_mapping COMMAND controller_mappings_test "${CMAKE_CURRENT_BINARY_DIR}/mapping-override-test" --inline)
    add_test(NAME qa_virtual_two_ports COMMAND qa_virtual_controllers_test)
    add_test(NAME controller_port_mapping COMMAND port_input_test)
    add_test(NAME canonical_trace COMMAND canonical_trace_test)
    add_test(NAME guest_trace_hooks COMMAND guest_trace_hooks_test)
    add_test(NAME rt64_graphics_config COMMAND rt64_graphics_config_test)
    add_test(NAME keyboard_focus_loss COMMAND keyboard_state_test)
    add_dependencies(tetrisphere-m1 verify_n64modernruntime verify_rt64
                     verify_microcode_inputs)
    if(NOT MSVC)
        target_compile_options(tetrisphere-m1 PRIVATE -Wall -Wextra -Wpedantic ${TETRISPHERE_SIMD_FLAGS})
    endif()
    if(WIN32)
        if(NOT MSVC)
            message(FATAL_ERROR "Windows portable library loading requires MSVC delay imports")
        endif()
        foreach(TETRISPHERE_PORTABLE_TARGET tetrisphere-m1 tetrisphere-config blocksphere-launcher)
            target_sources(${TETRISPHERE_PORTABLE_TARGET} PRIVATE
                src/platform/windows_delay_libraries.cpp)
            target_link_libraries(${TETRISPHERE_PORTABLE_TARGET} PRIVATE delayimp)
            target_link_options(${TETRISPHERE_PORTABLE_TARGET} PRIVATE "/DELAYLOAD:SDL2.dll")
            add_custom_command(TARGET ${TETRISPHERE_PORTABLE_TARGET} POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E make_directory
                    "$<TARGET_FILE_DIR:${TETRISPHERE_PORTABLE_TARGET}>/lib"
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                    "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64/SDL2.dll"
                    "$<TARGET_FILE_DIR:${TETRISPHERE_PORTABLE_TARGET}>/lib/SDL2.dll"
                VERBATIM)
        endforeach()
        target_sources(tetrisphere-m1 PRIVATE "${CMAKE_SOURCE_DIR}/assets/windows/utf8.manifest")
        target_sources(tetrisphere-config PRIVATE "${CMAKE_SOURCE_DIR}/assets/windows/utf8.manifest")
        target_link_options(tetrisphere-m1 PRIVATE "/DELAYLOAD:dxcompiler.dll")
        target_link_options(tetrisphere-m1 PRIVATE "/SUBSYSTEM:WINDOWS" "/ENTRY:mainCRTStartup")
        add_custom_command(TARGET tetrisphere-m1 POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${RT64_ROOT}/src/contrib/dxc/bin/x64/dxcompiler.dll"
                "$<TARGET_FILE_DIR:tetrisphere-m1>/lib/dxcompiler.dll"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${RT64_ROOT}/src/contrib/dxc/bin/x64/dxil.dll"
                "$<TARGET_FILE_DIR:tetrisphere-m1>/lib/dxil.dll"
            VERBATIM)
    endif()
    if(WIN32)
        # RT64's Windows target also exports the legacy bare SDL2 library
        # names. Make their pinned vendored directory visible to consumers.
        target_link_directories(microcode_live_test PRIVATE
            "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64")
        target_link_directories(tetrisphere-m1 PRIVATE
            "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64")
        add_custom_command(TARGET tetrisphere-m1 POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64/SDL2.dll"
                "$<TARGET_FILE_DIR:tetrisphere-m1>/SDL2.dll"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${RT64_ROOT}/src/contrib/dxc/bin/x64/dxcompiler.dll"
                "$<TARGET_FILE_DIR:tetrisphere-m1>/dxcompiler.dll"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${RT64_ROOT}/src/contrib/dxc/bin/x64/dxil.dll"
                "$<TARGET_FILE_DIR:tetrisphere-m1>/dxil.dll"
            VERBATIM)
    endif()
endif()
if(TETRISPHERE_ROM)
    add_test(NAME runtime_pi_raw_read
        COMMAND runtime_contract_test --pio "${TETRISPHERE_ROM}")
    add_test(NAME runtime_invalid_pio_destination
        COMMAND "${CMAKE_COMMAND}"
        -DTEST_EXECUTABLE=$<TARGET_FILE:runtime_contract_test>
        -DTEST_MODE=--invalid-pio-destination
        -DTEST_ARGUMENT=${TETRISPHERE_ROM}
        -DEXPECTED_PATTERN=fatal_unsupported.*osPiRawReadIo_destination.*0x80800000.*0x80029554.*boot-cartridge-pio
        -DEXPECTED_JSON_LINES=1
        -P "${CMAKE_SOURCE_DIR}/tests/assert_runtime_fatal.cmake")
    add_test(NAME runtime_boot_progress
        COMMAND "${CMAKE_COMMAND}"
        -DTEST_EXECUTABLE=$<TARGET_FILE:tetrisphere_diag>
        -DTEST_ROM=${TETRISPHERE_ROM}
        -P "${CMAKE_SOURCE_DIR}/tests/assert_runtime_boot.cmake")
endif()
target_include_directories(tetrisphere_diag PRIVATE
    "${CMAKE_SOURCE_DIR}/include"
    "${TETRISPHERE_GENERATED_DIR}"
)
target_include_directories(tetrisphere_diag SYSTEM PRIVATE "${N64RECOMP_INCLUDE}")
target_include_directories(tetrisphere_diag SYSTEM PRIVATE
    "${N64MODERN_RUNTIME}/ultramodern/include"
    "${N64MODERN_RUNTIME}/thirdparty"
    "${N64MODERN_RUNTIME}/thirdparty/concurrentqueue"
    "${N64MODERN_RUNTIME}/thirdparty/json")
target_include_directories(tetrisphere_diag PRIVATE
    "${N64MODERN_RUNTIME}/librecomp/src"
    "${N64MODERN_RUNTIME}/librecomp/include/librecomp")
target_link_libraries(tetrisphere_diag PRIVATE ultramodern)
target_compile_definitions(tetrisphere_diag PRIVATE
    TETRISPHERE_BUILD_ID="${TETRISPHERE_BUILD_ID}"
    TETRISPHERE_MAP_ID="${TETRISPHERE_MAP_ID}"
)
if(MSVC)
    target_compile_options(tetrisphere_diag PRIVATE /W4)
else()
    target_compile_options(tetrisphere_diag PRIVATE -Wall -Wextra -Wpedantic)
endif()
