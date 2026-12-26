cmake_minimum_required(VERSION 3.20)
project(tetrisphere_m1 VERSION 1.2.1 LANGUAGES C CXX)

# The RSP vector unit code needs SSE4.1 on x86-64. On arm64 (Apple Silicon,
# Linux ARM) N64ModernRuntime uses sse2neon instead, and -msse4.1 is invalid.
set(TETRISPHERE_SIMD_FLAGS "")
if(NOT MSVC)
    if(APPLE AND CMAKE_OSX_ARCHITECTURES)
        set(_tetrisphere_target_arches "${CMAKE_OSX_ARCHITECTURES}")
    else()
        set(_tetrisphere_target_arches "${CMAKE_SYSTEM_PROCESSOR}")
    endif()
    list(LENGTH _tetrisphere_target_arches _tetrisphere_arch_count)
    if(_tetrisphere_arch_count GREATER 1)
        # Universal macOS build: pass the flag to the x86-64 slice only.
        set(TETRISPHERE_SIMD_FLAGS -Xarch_x86_64 -msse4.1)
    elseif(_tetrisphere_target_arches MATCHES "^(x86_64|amd64|AMD64|i[3-6]86)$")
        set(TETRISPHERE_SIMD_FLAGS -msse4.1)
    else()
        # arm64 has fused multiply-add, which Clang uses by default and which
        # rounds differently. The x86-64 build (no FMA) is the reference, so
        # keep separate multiply and add for identical game arithmetic.
        set(TETRISPHERE_SIMD_FLAGS -ffp-contract=off)
    endif()
    message(STATUS "Tetrisphere target architecture: ${_tetrisphere_target_arches}")
endif()

# Packaged Linux executables use only an origin-relative runtime path.
# Suppress CMake's automatic build-tree paths for every other target.
if(UNIX)
    # On macOS the executables find SDL2.framework through @executable_path/lib.
    set(CMAKE_SKIP_RPATH FALSE)
    set(CMAKE_SKIP_BUILD_RPATH TRUE)
else()
    set(CMAKE_SKIP_RPATH TRUE)
endif()

include(CTest)

if(APPLE)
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
# librecomp's rsp_vu.hpp includes <sse2neon.h> on arm64 (Apple Silicon).
# The header sits in its own folder, so make it visible to every target that
# compiles RSP code. It is never included on x86-64.
include_directories(SYSTEM "${N64MODERN_RUNTIME}/thirdparty/sse2neon")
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
# Diagnostic: extra compiler options for the recompiled game code only, for
# example -O0 or -O1 to rule out optimiser differences between architectures.
set(TETRISPHERE_RECOMP_EXTRA_FLAGS "" CACHE STRING
    "Extra compiler options for N64Recomp-generated sources (diagnostic)")
# The generated code accesses N64 memory through 32-, 16- and 8-bit pointers
# to the same bytes, which breaks C's strict aliasing rules. On arm64 the
# optimiser reorders such accesses: pieces got the wrong shape and positions
# on Apple Silicon. Turn type-based alias analysis off there.
set(TETRISPHERE_RECOMP_ARCH_FLAGS "")
if(NOT MSVC AND NOT _tetrisphere_target_arches MATCHES "^(x86_64|amd64|AMD64|i[3-6]86)$")
    set(TETRISPHERE_RECOMP_ARCH_FLAGS "-fno-strict-aliasing")
endif()
set(TETRISPHERE_RECOMP_OPTIONS -w ${TETRISPHERE_RECOMP_ARCH_FLAGS} ${TETRISPHERE_RECOMP_EXTRA_FLAGS})
if(MSVC)
    set_source_files_properties(${GENERATED_RECOMP_SOURCES} PROPERTIES COMPILE_OPTIONS "/W0")
else()
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        # Keep Clang from discarding the recompiled functions when the
        # generated .c files are compiled as C++ (see the header).
        set_source_files_properties(${GENERATED_RECOMP_SOURCES} PROPERTIES COMPILE_OPTIONS
            "${TETRISPHERE_RECOMP_OPTIONS};-include${CMAKE_SOURCE_DIR}/include/tetrisphere/clang_recomp_func.h")
    else()
        set_source_files_properties(${GENERATED_RECOMP_SOURCES} PROPERTIES COMPILE_OPTIONS
            "${TETRISPHERE_RECOMP_OPTIONS}")
    endif()
endif()

file(SHA256 "${CMAKE_SOURCE_DIR}/config/recomp/symbols.toml" TETRISPHERE_MAP_ID)
file(SHA256 "${CMAKE_SOURCE_DIR}/config/recomp/tetrisphere.us.rev0.toml" TETRISPHERE_CONFIG_ID)
set(TETRISPHERE_BUILD_INPUTS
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
    include/tetrisphere/input_override.h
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
    src/platform/input_override.cpp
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
# arm64: ultramodern reports a graphics task's RSP as finished before RT64
# has read its display list, assuming the game leaves that memory alone until
# the RDP is done. On fast Apple Silicon cores Tetrisphere wakes up and reuses
# the buffers while RT64 still reads them: garbage textures, then a stuck game
# at level transitions. Compile a copy of events.cpp that reports the RSP as
# finished after RT64 has processed the display list. The pinned checkout is
# unchanged. TETRISPHERE_EARLY_SP_COMPLETE=1 restores the original order.
if(NOT MSVC AND NOT _tetrisphere_target_arches MATCHES "^(x86_64|amd64|AMD64|i[3-6]86)$")
    set(ULTRAMODERN_EVENTS_ORIGINAL "${N64MODERN_RUNTIME}/ultramodern/src/events.cpp")
    set(ULTRAMODERN_EVENTS_PATCHED "${CMAKE_BINARY_DIR}/ultramodern-arm64/events.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ULTRAMODERN_EVENTS_ORIGINAL}")
    file(READ "${ULTRAMODERN_EVENTS_ORIGINAL}" ULTRAMODERN_EVENTS_SOURCE)
    set(ULTRAMODERN_EVENTS_OLD_1 "                sp_complete();\n                ultramodern::measure_input_latency();")
    set(ULTRAMODERN_EVENTS_NEW_1 "                if (tetrisphere_early_sp_complete()) sp_complete();\n                ultramodern::measure_input_latency();")
    set(ULTRAMODERN_EVENTS_OLD_2 "                dp_complete();\n                // TODO hook the parsed event")
    set(ULTRAMODERN_EVENTS_NEW_2 "                if (!tetrisphere_early_sp_complete()) sp_complete();\n                dp_complete();\n                // TODO hook the parsed event")
    foreach(ULTRAMODERN_PATCH_INDEX 1 2)
        string(FIND "${ULTRAMODERN_EVENTS_SOURCE}" "${ULTRAMODERN_EVENTS_OLD_${ULTRAMODERN_PATCH_INDEX}}" ULTRAMODERN_PATCH_AT)
        if(ULTRAMODERN_PATCH_AT EQUAL -1)
            message(FATAL_ERROR "ultramodern events.cpp patch ${ULTRAMODERN_PATCH_INDEX} no longer applies")
        endif()
        string(REPLACE "${ULTRAMODERN_EVENTS_OLD_${ULTRAMODERN_PATCH_INDEX}}"
            "${ULTRAMODERN_EVENTS_NEW_${ULTRAMODERN_PATCH_INDEX}}"
            ULTRAMODERN_EVENTS_SOURCE "${ULTRAMODERN_EVENTS_SOURCE}")
    endforeach()
    set(ULTRAMODERN_EVENTS_SOURCE "#include <cstdlib>\nstatic bool tetrisphere_early_sp_complete() {\n    static const bool enabled = std::getenv(\"TETRISPHERE_EARLY_SP_COMPLETE\") != nullptr;\n    return enabled;\n}\n${ULTRAMODERN_EVENTS_SOURCE}")
    file(WRITE "${ULTRAMODERN_EVENTS_PATCHED}.staging" "${ULTRAMODERN_EVENTS_SOURCE}")
    file(COPY_FILE "${ULTRAMODERN_EVENTS_PATCHED}.staging" "${ULTRAMODERN_EVENTS_PATCHED}" ONLY_IF_DIFFERENT)
    get_target_property(ULTRAMODERN_SOURCES_LIST ultramodern SOURCES)
    list(TRANSFORM ULTRAMODERN_SOURCES_LIST REPLACE "^.*/src/events\\.cpp$" "${ULTRAMODERN_EVENTS_PATCHED}")
    list(FIND ULTRAMODERN_SOURCES_LIST "${ULTRAMODERN_EVENTS_PATCHED}" ULTRAMODERN_EVENTS_INDEX)
    if(ULTRAMODERN_EVENTS_INDEX EQUAL -1)
        message(FATAL_ERROR "ultramodern events.cpp is not in the ultramodern target")
    endif()
    set_property(TARGET ultramodern PROPERTY SOURCES "${ULTRAMODERN_SOURCES_LIST}")
    # The copy lives outside ultramodern/src; keep its private includes working.
    target_include_directories(ultramodern PRIVATE "${N64MODERN_RUNTIME}/ultramodern/src")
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

# The game needs only the RSPRecomp output for the audio microcode. The three
# emulator captures feed the optional microcode_live diagnostic test.
set(MICROCODE_CAPTURE_INPUTS
    TETRISPHERE_GRAPHICS_SNAPSHOT
    TETRISPHERE_GRAPHICS_COMMANDS
    TETRISPHERE_AUDIO_SNAPSHOT)
set(MICROCODE_LIVE_ENABLED FALSE)
if(NOT "${TETRISPHERE_RSP_RECOMP_SOURCE}" STREQUAL "")
    if(NOT EXISTS "${TETRISPHERE_RSP_RECOMP_SOURCE}")
        message(FATAL_ERROR "TETRISPHERE_RSP_RECOMP_SOURCE does not exist: ${TETRISPHERE_RSP_RECOMP_SOURCE}")
    endif()
    set(MICROCODE_LIVE_ENABLED TRUE)
endif()
set(MICROCODE_CAPTURES_ENABLED TRUE)
set(MICROCODE_CAPTURE_INPUT_COUNT 0)
foreach(INPUT_NAME IN LISTS MICROCODE_CAPTURE_INPUTS)
    if("${${INPUT_NAME}}" STREQUAL "")
        set(MICROCODE_CAPTURES_ENABLED FALSE)
    elseif(NOT EXISTS "${${INPUT_NAME}}")
        message(FATAL_ERROR "${INPUT_NAME} does not exist: ${${INPUT_NAME}}")
    else()
        math(EXPR MICROCODE_CAPTURE_INPUT_COUNT "${MICROCODE_CAPTURE_INPUT_COUNT} + 1")
    endif()
endforeach()
if(MICROCODE_CAPTURE_INPUT_COUNT GREATER 0 AND NOT MICROCODE_CAPTURES_ENABLED)
    message(FATAL_ERROR
        "The microcode_live diagnostic requires all three private capture inputs")
endif()
if(MICROCODE_CAPTURES_ENABLED AND NOT MICROCODE_LIVE_ENABLED)
    message(FATAL_ERROR
        "The microcode_live diagnostic also requires TETRISPHERE_RSP_RECOMP_SOURCE")
endif()
if(MICROCODE_LIVE_ENABLED)
  if(MICROCODE_CAPTURES_ENABLED)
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
  endif()
    set(RT64_STATIC ON CACHE BOOL "Build locked RT64 statically" FORCE)
    if(APPLE)
        # RT64 renders through Metal on macOS and receives the NSWindow and
        # CAMetalLayer from the host SDL window.
        set(RT64_SDL_WINDOW_VULKAN OFF CACHE BOOL "Use the host SDL Vulkan window" FORCE)
    else()
        set(RT64_SDL_WINDOW_VULKAN ON CACHE BOOL "Use the host SDL Vulkan window" FORCE)
        set(NFD_PORTAL ON CACHE BOOL "Use xdg-desktop-portal without GTK headers" FORCE)
    endif()
    set(TETRISPHERE_SAVED_BUILD_TESTING "${BUILD_TESTING}")
    set(BUILD_TESTING OFF)
    add_subdirectory("${RT64_ROOT}" "${CMAKE_BINARY_DIR}/rt64" EXCLUDE_FROM_ALL)
    if(APPLE)
        # Compile a patched copy of plume's Metal backend for older macOS,
        # keeping the pinned RT64 checkout unmodified:
        # 1. plume enables argument-buffer Tier 2 whenever the GPU reports it,
        #    but that path calls gpuResourceID, which exists only on macOS 13+.
        #    PLUME_FORCE_ARGUMENT_BUFFERS_TIER1=1 uses the Tier 1 path (the one
        #    verified on Big Sur) on newer macOS too, for comparison.
        # 2. Timestamp query results are read with NSData mutableBytes.
        # 3. Partial clears bind their own pipeline and depth state, then
        #    restore the state cache, so the next draw skips rebinding its
        #    pipeline and depth state and renders without depth testing.
        # 4. A pipeline without depth bias leaves its depth-bias fields
        #    uninitialized, so draws can get a garbage bias that pushes every
        #    fragment to the same clamped depth and defeats depth testing.
        set(PLUME_METAL_ORIGINAL "${RT64_ROOT}/src/contrib/plume/plume_metal.cpp")
        set(PLUME_METAL_PATCHED "${CMAKE_BINARY_DIR}/plume-macos/plume_metal.cpp")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PLUME_METAL_ORIGINAL}")
        file(READ "${PLUME_METAL_ORIGINAL}" PLUME_METAL_SOURCE)
        # Each OLD text must occur in the pinned source; all copies are replaced.
        set(PLUME_PATCH_OLD_1
            "useArgumentBuffersTier2 = mtl->argumentBuffersSupport() == MTL::ArgumentBuffersTier2;")
        set(PLUME_PATCH_NEW_1
            "useArgumentBuffersTier2 = osVersion.majorVersion >= 13 && std::getenv(\"PLUME_FORCE_ARGUMENT_BUFFERS_TIER1\") == nullptr && mtl->argumentBuffersSupport() == MTL::ArgumentBuffersTier2;")
        # resolveCounterRange can return an immutable NSData (e.g. on Big Sur),
        # which has no mutableBytes; read it through CoreFoundation instead and
        # never copy more than it holds.
        set(PLUME_PATCH_OLD_2
            "std::memcpy(results.data(), data->mutableBytes(), results.size() * sizeof(uint64_t));")
        set(PLUME_PATCH_NEW_2
            "std::fill(results.begin(), results.end(), 0); if (data != nullptr) { const CFDataRef cfData = reinterpret_cast<CFDataRef>(data); const size_t available = size_t(CFDataGetLength(cfData)); std::memcpy(results.data(), CFDataGetBytePtr(cfData), std::min(available, results.size() * sizeof(uint64_t))); }")
        # After a partial clear, forget what the encoder had bound so the next
        # draw binds its own pipeline, depth state, viewport and scissor again.
        set(PLUME_PATCH_OLD_3
            "stateCache = previousCache;")
        set(PLUME_PATCH_NEW_3
            "stateCache = previousCache; stateCache.lastPipelineState = nullptr; stateCache.lastDepthStencilState = nullptr; stateCache.lastCullMode = MTL::CullModeNone; stateCache.lastDepthBias = 0.0f; stateCache.lastDepthBiasClamp = 0.0f; stateCache.lastSlopeScaledDepthBias = 0.0f; stateCache.lastViewports.clear(); stateCache.lastScissors.clear();")
        set(PLUME_PATCH_OLD_4
            "state.cullMode = mapCullMode(desc.cullMode);")
        set(PLUME_PATCH_NEW_4
            "state.depthBiasConstantFactor = 0.0f; state.depthBiasClamp = 0.0f; state.depthBiasSlopeFactor = 0.0f; state.dynamicDepthBiasEnabled = false; state.cullMode = mapCullMode(desc.cullMode);")
        # 5-10. Optional depth diagnostics (include/tetrisphere/plume_depth_debug.h),
        # printed only when the PLUME_DEBUG_DEPTH environment variable is set.
        set(PLUME_PATCH_OLD_5
            "state.stencilReference = desc.stencilEnabled ? desc.stencilReference : 0;")
        set(PLUME_PATCH_NEW_5
            "state.stencilReference = desc.stencilEnabled ? desc.stencilReference : 0; PLUME_DEPTH_DEBUG_PIPELINE()")
        set(PLUME_PATCH_OLD_6
            "activeRenderEncoder = mtl->renderCommandEncoder(renderDescriptor);")
        set(PLUME_PATCH_NEW_6
            "PLUME_DEPTH_DEBUG_ENCODER() activeRenderEncoder = mtl->renderCommandEncoder(renderDescriptor);")
        set(PLUME_PATCH_OLD_7
            "activeRenderEncoder->setDepthBias(newDepthBias, newSlopeScale, newClamp);")
        set(PLUME_PATCH_NEW_7
            "PLUME_DEPTH_DEBUG_BIAS() activeRenderEncoder->setDepthBias(newDepthBias, newSlopeScale, newClamp);")
        set(PLUME_PATCH_OLD_8
            "activeRenderEncoder->setViewports(viewportVector.data(), viewportVector.size());")
        set(PLUME_PATCH_NEW_8
            "PLUME_DEPTH_DEBUG_VIEWPORT() activeRenderEncoder->setViewports(viewportVector.data(), viewportVector.size());")
        set(PLUME_PATCH_OLD_9
            "activeRenderEncoder->setDepthStencilState(activeRenderState->depthStencilState);")
        set(PLUME_PATCH_NEW_9
            "PLUME_DEPTH_DEBUG_BIND() activeRenderEncoder->setDepthStencilState(activeRenderState->depthStencilState);")
        set(PLUME_PATCH_OLD_10
            "activeRenderEncoder->drawIndexedPrimitives(currentPrimitiveType,")
        set(PLUME_PATCH_NEW_10
            "PLUME_DEPTH_DEBUG_DRAW() activeRenderEncoder->drawIndexedPrimitives(currentPrimitiveType,")
        # 11. Optional experiment: PLUME_FORCE_DEPTH_CLIP disables depth clamping.
        set(PLUME_PATCH_OLD_11
            "state.depthClipMode = (desc.depthClipEnabled) ? MTL::DepthClipModeClip : MTL::DepthClipModeClamp;")
        set(PLUME_PATCH_NEW_11
            "state.depthClipMode = (desc.depthClipEnabled || plumeForceDepthClip()) ? MTL::DepthClipModeClip : MTL::DepthClipModeClamp;")
        # 12. Optional depth-buffer readback, printed only with PLUME_DEBUG_DEPTH.
        set(PLUME_PATCH_OLD_12
            "activeRenderEncoder->endEncoding();")
        set(PLUME_PATCH_NEW_12
            "activeRenderEncoder->endEncoding(); PLUME_DEPTH_DEBUG_READBACK()")
        set(PLUME_PATCH_OLD_13
            "activeRenderEncoder->drawPrimitives(activeRenderState->primitiveType,")
        set(PLUME_PATCH_NEW_13
            "PLUME_DEPTH_DEBUG_DRAW() activeRenderEncoder->drawPrimitives(activeRenderState->primitiveType,")
        # 14. Optional experiment: PLUME_DEPTH_ALWAYS makes depth tests always pass.
        set(PLUME_PATCH_OLD_14
            "depthStencilDescriptor->setDepthCompareFunction(desc.depthEnabled ? mapCompareFunction(desc.depthFunction) : MTL::CompareFunctionAlways);")
        set(PLUME_PATCH_NEW_14
            "depthStencilDescriptor->setDepthCompareFunction((desc.depthEnabled && !plumeDepthAlways()) ? mapCompareFunction(desc.depthFunction) : MTL::CompareFunctionAlways);")
        # 15-16. Optional experiment: PLUME_DEPTH_CLEAR_HALF clears depth to 0.5.
        set(PLUME_PATCH_OLD_15
            "pendingClears.clearValues[depthIndex].depth = depthValue;")
        set(PLUME_PATCH_NEW_15
            "pendingClears.clearValues[depthIndex].depth = plumeClearDepth(depthValue);")
        set(PLUME_PATCH_OLD_16
            "clearDepths[j] = depthValue;")
        set(PLUME_PATCH_NEW_16
            "clearDepths[j] = plumeClearDepth(depthValue);")
        # 17. Include the diagnostics header after plume's own Metal includes.
        set(PLUME_PATCH_OLD_17
            "#include \"plume_metal.h\"")
        set(PLUME_PATCH_NEW_17
            "#include \"plume_metal.h\"\n#include <tetrisphere/plume_depth_debug.h>")
        # 18-19. Mark partial depth (Z) and colour (C) clears in the depth diagnostics.
        set(PLUME_PATCH_OLD_18
            "activeRenderEncoder->pushDebugGroup(MTLSTR(\"DepthClear\"));")
        set(PLUME_PATCH_NEW_18
            "PLUME_DEPTH_DEBUG_MARK('Z') activeRenderEncoder->pushDebugGroup(MTLSTR(\"DepthClear\"));")
        set(PLUME_PATCH_OLD_19
            "activeRenderEncoder->pushDebugGroup(MTLSTR(\"ColorClear\"));")
        set(PLUME_PATCH_NEW_19
            "PLUME_DEPTH_DEBUG_MARK('C') activeRenderEncoder->pushDebugGroup(MTLSTR(\"ColorClear\"));")
        # 20. Intel driver workaround: see PLUME_BLEND_WORKAROUND in plume_depth_debug.h.
        set(PLUME_PATCH_OLD_20
            "blendDescriptor->setPixelFormat(mapPixelFormat(desc.renderTargetFormat[i]));")
        set(PLUME_PATCH_NEW_20
            "blendDescriptor->setPixelFormat(mapPixelFormat(desc.renderTargetFormat[i]));\n            PLUME_BLEND_WORKAROUND(blendDescriptor, blendDesc, desc)")
        # 21. Intel driver workaround: see PLUME_HANDLE_PENDING_CLEARS in plume_depth_debug.h.
        set(PLUME_PATCH_OLD_21
            "            return;\n        }\n\n        checkActiveRenderEncoder();\n        endActiveRenderEncoder();\n    }")
        set(PLUME_PATCH_NEW_21
            "            return;\n        }\n\n        PLUME_HANDLE_PENDING_CLEARS()\n    }")
        foreach(PLUME_PATCH_INDEX 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21)
            string(FIND "${PLUME_METAL_SOURCE}" "${PLUME_PATCH_OLD_${PLUME_PATCH_INDEX}}" PLUME_PATCH_AT)
            if(PLUME_PATCH_AT EQUAL -1)
                message(FATAL_ERROR "plume_metal.cpp no longer matches macOS compatibility patch ${PLUME_PATCH_INDEX}")
            endif()
            string(REPLACE "${PLUME_PATCH_OLD_${PLUME_PATCH_INDEX}}" "${PLUME_PATCH_NEW_${PLUME_PATCH_INDEX}}"
                PLUME_METAL_SOURCE "${PLUME_METAL_SOURCE}")
        endforeach()
        set(PLUME_METAL_SOURCE "#include <CoreFoundation/CoreFoundation.h>\n#include <algorithm>\n${PLUME_METAL_SOURCE}")
        # Write via a staging file so the copy (and plume) only rebuilds on change.
        file(WRITE "${PLUME_METAL_PATCHED}.staging" "${PLUME_METAL_SOURCE}")
        configure_file("${PLUME_METAL_PATCHED}.staging" "${PLUME_METAL_PATCHED}" COPYONLY)
        get_target_property(PLUME_SOURCES_LIST plume SOURCES)
        list(TRANSFORM PLUME_SOURCES_LIST REPLACE "^plume_metal\\.cpp$" "${PLUME_METAL_PATCHED}")
        list(TRANSFORM PLUME_SOURCES_LIST REPLACE "^.*/plume_metal\\.cpp$" "${PLUME_METAL_PATCHED}")
        list(REMOVE_DUPLICATES PLUME_SOURCES_LIST)
        list(FIND PLUME_SOURCES_LIST "${PLUME_METAL_PATCHED}" PLUME_PATCHED_INDEX)
        if(PLUME_PATCHED_INDEX EQUAL -1)
            message(FATAL_ERROR "Could not substitute the patched plume_metal.cpp")
        endif()
        set_property(TARGET plume PROPERTY SOURCES "${PLUME_SOURCES_LIST}")
        target_include_directories(plume PRIVATE "${RT64_ROOT}/src/contrib/plume" "${CMAKE_SOURCE_DIR}/include")

        # Patched copy of RT64's raster shader setup: Intel Mac GPU drivers
        # (seen on Iris Plus, macOS 11) store no depth from a draw whose
        # fragment shader has a second colour output and a discard unless the
        # blending reads that second output. RT64's 3D shaders have both, but
        # only blend through the second output when alpha blending. When they
        # do not alpha blend, the shader sets that output to 1, so blending
        # with SRC1_ALPHA / INV_SRC1_ALPHA leaves the colour unchanged and
        # keeps the depth. RT64_NO_DUAL_SOURCE_WORKAROUND turns this off.
        set(RT64_RASTER_ORIGINAL "${RT64_ROOT}/src/render/rt64_raster_shader.cpp")
        set(RT64_RASTER_PATCHED "${CMAKE_BINARY_DIR}/rt64-macos/rt64_raster_shader.cpp")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${RT64_RASTER_ORIGINAL}")
        file(READ "${RT64_RASTER_ORIGINAL}" RT64_RASTER_SOURCE)
        set(RT64_RASTER_OLD "if (c.alphaBlend) {")
        set(RT64_RASTER_NEW "if (c.alphaBlend || rt64MacDualSourceWorkaround()) {")
        string(FIND "${RT64_RASTER_SOURCE}" "${RT64_RASTER_OLD}" RT64_RASTER_AT)
        if(RT64_RASTER_AT EQUAL -1)
            message(FATAL_ERROR "rt64_raster_shader.cpp no longer matches the macOS depth workaround")
        endif()
        string(REPLACE "${RT64_RASTER_OLD}" "${RT64_RASTER_NEW}" RT64_RASTER_SOURCE "${RT64_RASTER_SOURCE}")
        set(RT64_RASTER_SOURCE "#include <cstdlib>\nstatic bool rt64MacDualSourceWorkaround() {\n    static const bool enabled = std::getenv(\"RT64_NO_DUAL_SOURCE_WORKAROUND\") == nullptr;\n    return enabled;\n}\n${RT64_RASTER_SOURCE}")
        file(WRITE "${RT64_RASTER_PATCHED}.staging" "${RT64_RASTER_SOURCE}")
        configure_file("${RT64_RASTER_PATCHED}.staging" "${RT64_RASTER_PATCHED}" COPYONLY)
        get_target_property(RT64_RASTER_SOURCES_LIST rt64 SOURCES)
        list(TRANSFORM RT64_RASTER_SOURCES_LIST REPLACE "^.*/render/rt64_raster_shader\\.cpp$" "${RT64_RASTER_PATCHED}")
        list(FIND RT64_RASTER_SOURCES_LIST "${RT64_RASTER_PATCHED}" RT64_RASTER_PATCHED_INDEX)
        if(RT64_RASTER_PATCHED_INDEX EQUAL -1)
            message(FATAL_ERROR "Could not substitute the patched rt64_raster_shader.cpp")
        endif()
        set_property(TARGET rt64 PROPERTY SOURCES "${RT64_RASTER_SOURCES_LIST}")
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
    if(MSVC)
        get_filename_component(TETRISPHERE_RSP_SOURCE_DIRECTORY
            "${TETRISPHERE_RSP_RECOMP_SOURCE}" DIRECTORY)
        set_property(SOURCE "${TETRISPHERE_RSP_RECOMP_SOURCE}" APPEND
            PROPERTY COMPILE_OPTIONS
            "/pathmap:${TETRISPHERE_RSP_SOURCE_DIRECTORY}=generated/rsp")
    endif()
  if(MICROCODE_CAPTURES_ENABLED)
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
        set_source_files_properties("${TETRISPHERE_RSP_RECOMP_SOURCE}"
            PROPERTIES COMPILE_OPTIONS "-w")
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
        src/platform/input_override.cpp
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
        target_sources(tetrisphere-m1 PRIVATE src/platform/macos_layer_debug.mm)
        set_source_files_properties(src/platform/macos_layer_debug.mm PROPERTIES
            LANGUAGE CXX COMPILE_OPTIONS "-x;objective-c++;-fobjc-arc")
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
        set_target_properties(tetrisphere-m1 tetrisphere-config PROPERTIES
            BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "@executable_path/lib")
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
    elseif(APPLE)
        set_target_properties(blocksphere-launcher PROPERTIES
            BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "@executable_path/lib")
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
    if(APPLE)
        # Bundle the official SDL2.framework next to each executable so the
        # build folder runs without Homebrew. SDL2_DIR points at the
        # framework's Resources/CMake directory (see docs/BUILD_MACOS.md).
        set(TETRISPHERE_SDL2_FRAMEWORK "" CACHE PATH "SDL2.framework to copy beside the macOS executables")
        if(NOT TETRISPHERE_SDL2_FRAMEWORK AND SDL2_DIR)
            get_filename_component(TETRISPHERE_SDL2_FRAMEWORK "${SDL2_DIR}/../.." ABSOLUTE)
        endif()
        if(NOT EXISTS "${TETRISPHERE_SDL2_FRAMEWORK}/Versions/A/SDL2")
            # A Homebrew (or other dylib) SDL2 was found instead. Its install
            # name is absolute, so the executables run from the build folder
            # but depend on that installation staying in place.
            message(WARNING "SDL2.framework not found; using the SDL2 found at "
                "${SDL2_DIR}. The build will depend on that installation.")
            set(TETRISPHERE_SDL2_FRAMEWORK "")
        endif()
    endif()
    if(APPLE AND TETRISPHERE_SDL2_FRAMEWORK)
        foreach(TETRISPHERE_MAC_TARGET tetrisphere-m1 tetrisphere-config blocksphere-launcher)
            add_custom_command(TARGET ${TETRISPHERE_MAC_TARGET} POST_BUILD
                COMMAND /bin/mkdir -p "$<TARGET_FILE_DIR:${TETRISPHERE_MAC_TARGET}>/lib"
                COMMAND /usr/bin/rsync -a --delete "${TETRISPHERE_SDL2_FRAMEWORK}/"
                    "$<TARGET_FILE_DIR:${TETRISPHERE_MAC_TARGET}>/lib/SDL2.framework/"
                VERBATIM)
        endforeach()
    endif()
    add_test(NAME portable_data
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/portable_data_test.py"
                $<TARGET_FILE:tetrisphere-config> "${CMAKE_CURRENT_BINARY_DIR}")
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
        src/platform/port_input.cpp src/platform/input_override.cpp)
    add_executable(canonical_trace_test tests/canonical_trace_test.cpp
        src/platform/canonical_trace.cpp)
    add_executable(guest_trace_hooks_test tests/guest_trace_hooks_test.cpp
        src/platform/guest_trace_hooks.cpp src/platform/canonical_trace.cpp)
    add_executable(rt64_graphics_config_test tests/rt64_graphics_config_test.cpp)
    add_executable(input_override_test tests/input_override_test.cpp
        src/platform/input_override.cpp)
    add_executable(keyboard_state_test tests/keyboard_state_test.cpp
        src/platform/keyboard_state.cpp src/platform/input_mapping.cpp
        src/platform/input_override.cpp)
    foreach(INPUT_TARGET controller_mappings_test controller_slot_test controller_ports_test
            qa_virtual_controllers_test
            port_input_test keyboard_state_test input_override_test)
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
    # input_override.cpp resolves key and controller names through SDL.
    foreach(INPUT_TARGET port_input_test keyboard_state_test input_override_test)
        target_link_libraries(${INPUT_TARGET} PRIVATE ${TETRISPHERE_SDL_LIBRARIES})
        if(WIN32)
            target_link_directories(${INPUT_TARGET} PRIVATE
                "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64")
        else()
            target_link_libraries(${INPUT_TARGET} PRIVATE "${TETRISPHERE_CONFIG_SDL_LIBRARY}")
        endif()
    endforeach()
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
    add_test(NAME input_override_mapping COMMAND input_override_test)
    add_dependencies(tetrisphere-m1 verify_n64modernruntime verify_rt64)
    if(TARGET verify_microcode_inputs)
        add_dependencies(tetrisphere-m1 verify_microcode_inputs)
    endif()
    if(NOT MSVC)
        target_compile_options(tetrisphere-m1 PRIVATE -Wall -Wextra -Wpedantic ${TETRISPHERE_SIMD_FLAGS})
        set_source_files_properties("${TETRISPHERE_RSP_RECOMP_SOURCE}"
            PROPERTIES COMPILE_OPTIONS "-w")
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
        if(TARGET microcode_live_test)
            target_link_directories(microcode_live_test PRIVATE
                "${RT64_ROOT}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64")
        endif()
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
