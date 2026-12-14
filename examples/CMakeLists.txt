# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

file(GLOB ANI_EXAMPLE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
list(SORT ANI_EXAMPLE_SOURCES)

foreach(example IN LISTS ANI_EXAMPLE_SOURCES)
    get_filename_component(example_name "${example}" NAME_WE)
    add_executable("example_${example_name}" "${example}" "${ANI_ROOT}/src/entry.cpp")

    if(TARGET keystone_project)
        add_dependencies("example_${example_name}" keystone_project)
    endif()

    target_link_libraries("example_${example_name}" PRIVATE ani_core)
    target_link_options("example_${example_name}" PRIVATE ${ANI_LINK_OPTIONS})

    set_target_properties("example_${example_name}" PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
    )
endforeach()
