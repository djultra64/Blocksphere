# arm64 only: patch a build-tree copy of events.cpp. Fail if the source drifts.
set(ultramodern_dir "${CMAKE_BINARY_DIR}/macos-ultramodern")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${N64MODERN_RUNTIME}/ultramodern/src/events.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/patch_ultramodern.py")
execute_process(COMMAND "${Python3_EXECUTABLE}" -m tools.macos.patch_ultramodern
    "${N64MODERN_RUNTIME}/ultramodern" "${ultramodern_dir}"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" COMMAND_ERROR_IS_FATAL ANY)
get_target_property(sources ultramodern SOURCES)
set(matches "${sources}")
list(FILTER matches INCLUDE REGEX "(^|/)src/events[.]cpp$")
list(LENGTH matches count)
if(NOT count EQUAL 1)
    message(FATAL_ERROR "Expected one events.cpp in ultramodern")
endif()
list(REMOVE_ITEM sources "${matches}")
set_property(TARGET ultramodern PROPERTY SOURCES "${sources}" "${ultramodern_dir}/events.cpp")
target_include_directories(ultramodern PRIVATE "${N64MODERN_RUNTIME}/ultramodern/src")
