# Keep the SDK out of the source tree. Allow an existing, verified offline clone.
set(RCHEEVOS_ROOT "${CMAKE_SOURCE_DIR}/.local/rcheevos" CACHE PATH "rcheevos v12.5.0 checkout")
set(RCHEEVOS_REV 1433173220a7eaede6a9ed7a18e94117be1821e0)
find_package(Git REQUIRED)
if(NOT EXISTS "${RCHEEVOS_ROOT}")
    include(FetchContent)
    FetchContent_Declare(blocksphere_sdk
        GIT_REPOSITORY https://github.com/RetroAchievements/rcheevos.git
        GIT_TAG "${RCHEEVOS_REV}"
        GIT_SUBMODULES ""
        UPDATE_DISCONNECTED ON)
    FetchContent_MakeAvailable(blocksphere_sdk)
    set(RCHEEVOS_ROOT "${blocksphere_sdk_SOURCE_DIR}")
endif()
execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD WORKING_DIRECTORY "${RCHEEVOS_ROOT}"
                OUTPUT_VARIABLE sdk_commit OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${GIT_EXECUTABLE}" status --porcelain -- include src WORKING_DIRECTORY "${RCHEEVOS_ROOT}"
                OUTPUT_VARIABLE sdk_changes COMMAND_ERROR_IS_FATAL ANY)
if(NOT sdk_commit STREQUAL RCHEEVOS_REV OR sdk_changes)
    message(FATAL_ERROR "Expected a clean rcheevos checkout at ${RCHEEVOS_REV}")
endif()
set(rc "${RCHEEVOS_ROOT}/src")
file(GLOB rc_runtime "${rc}/rcheevos/*.c" "${rc}/rapi/*.c")
add_library(blocksphere_ra STATIC src/platform/achievements.cpp
    ${rc_runtime} "${rc}/rc_client.c" "${rc}/rc_compat.c" "${rc}/rc_util.c" "${rc}/rc_version.c"
    "${rc}/rhash/md5.c" "${rc}/rhash/hash.c" "${rc}/rhash/hash_rom.c")
target_compile_definitions(blocksphere_ra PRIVATE RC_CLIENT_SUPPORTS_HASH RC_HASH_NO_DISC
    RC_HASH_NO_ENCRYPTED RC_HASH_NO_ZIP _CRT_SECURE_NO_WARNINGS
    BLOCKSPHERE_VERSION="${PROJECT_VERSION}" BLOCKSPHERE_OS="${CMAKE_SYSTEM_NAME}")
target_include_directories(blocksphere_ra PRIVATE "${RCHEEVOS_ROOT}/include" include)
target_sources(tetrisphere-m1 PRIVATE src/platform/achievement_services.cpp)
target_link_libraries(tetrisphere-m1 PRIVATE blocksphere_ra)
if(WIN32)
    target_link_libraries(tetrisphere-m1 PRIVATE winhttp advapi32)
elseif(APPLE)
    # Link the system libcurl and the user's Keychain without Homebrew.
    target_link_libraries(tetrisphere-m1 PRIVATE curl "-framework Security" "-framework CoreFoundation")
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(RA_CURL REQUIRED IMPORTED_TARGET libcurl)
    target_link_libraries(tetrisphere-m1 PRIVATE PkgConfig::RA_CURL)
    pkg_check_modules(SECRET QUIET IMPORTED_TARGET libsecret-1)
    if(SECRET_FOUND)
        target_compile_definitions(tetrisphere-m1 PRIVATE BLOCKSPHERE_SECRET_SERVICE)
        target_link_libraries(tetrisphere-m1 PRIVATE PkgConfig::SECRET)
    endif()
endif()
add_executable(achievements_test tests/achievements_test.cpp)
target_include_directories(achievements_test PRIVATE include src/platform)
target_link_libraries(achievements_test PRIVATE blocksphere_ra)
add_test(NAME achievements_offline COMMAND achievements_test)
add_test(NAME achievements_restore COMMAND achievements_test restore)
