# Patch only build-tree copies. Fail if the locked sources or targets drift.
set(metal_dir "${CMAKE_BINARY_DIR}/macos-metal")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${RT64_ROOT}/src/contrib/plume/plume_metal.cpp"
    "${RT64_ROOT}/src/render/rt64_raster_shader.cpp")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/patch_metal.py"
    "${RT64_ROOT}" "${metal_dir}" COMMAND_ERROR_IS_FATAL ANY)

function(blocksphere_metal_source target name)
    get_target_property(sources ${target} SOURCES)
    set(matches "${sources}")
    list(FILTER matches INCLUDE REGEX "(^|/)${name}[.]cpp$")
    list(LENGTH matches count)
    if(NOT count EQUAL 1)
        message(FATAL_ERROR "Expected one ${name}.cpp in ${target}")
    endif()
    list(REMOVE_ITEM sources "${matches}")
    set_property(TARGET ${target} PROPERTY SOURCES "${sources}" "${metal_dir}/${name}.cpp")
endfunction()

blocksphere_metal_source(plume plume_metal)
blocksphere_metal_source(rt64 rt64_raster_shader)
target_include_directories(plume PRIVATE "${RT64_ROOT}/src/contrib/plume")
target_link_libraries(plume PRIVATE "-framework CoreFoundation")
