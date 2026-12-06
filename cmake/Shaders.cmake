include_guard(GLOBAL)

file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/shadercache)

macro(compile_shaders target installComponent)

    get_property(sources TARGET ${target} PROPERTY SOURCES)
    
    add_dependencies(${target} ShaderGen)

    foreach (source ${sources})
        
        get_filename_component(ext ${source} EXT)

        if (ext STREQUAL ".hlsl")            
            set_source_files_properties(${source} PROPERTIES VS_TOOL_OVERRIDE "None")
            
            get_filename_component(name ${source} NAME_WE)
            add_custom_command(OUTPUT ${name}_hlsl.cpp ${name}_hlsl.h
                COMMAND ${CMAKE_COMMAND}
                    -E make_directory 
                    spirv
                COMMAND $<TARGET_FILE:ShaderGen>
                    ${CMAKE_CURRENT_SOURCE_DIR}/${source}       
                    ${CMAKE_BINARY_DIR}/shadercache
                    $<IF:$<CONFIG:DEBUG>,-g,>
                    $<TARGET_PROPERTY:ShaderGen,ShaderGenTargets>
                    -I "$<JOIN:$<TARGET_PROPERTY:${target},INCLUDE_DIRECTORIES>,;-I;>"
                    -MD
                COMMAND_EXPAND_LISTS
                MAIN_DEPENDENCY ${source}
                DEPENDS ShaderGen
                DEPFILE ${name}.hlsl.d
                COMMENT "Transpiling shader: ${name}${ext}"
                VERBATIM)
            target_sources(${target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${name}_hlsl.cpp ${CMAKE_CURRENT_BINARY_DIR}/${name}_hlsl.h)
            install(DIRECTORY ${CMAKE_BINARY_DIR}/data DESTINATION .
                COMPONENT ${installComponent}
                FILES_MATCHING REGEX "${name}[\\._].*")
        endif()

    endforeach()

endmacro(compile_shaders)