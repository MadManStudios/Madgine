
Project(Render)     

add_subdirectory(shared)

set(sources "")
FolderSources(sources "" src)
	FolderSources(sources src Madgine renderforward.h renderlib.h)
		FolderSources(sources Madgine render camera.cpp camera.h pipelineinstance.cpp pipelineinstance.h pipelineloader.cpp pipelineloader.h rendercontext.cpp rendercontext.h renderdata.cpp renderdata.h rendermeshloader.cpp rendermeshloader.h renderpass.cpp renderpass.h rendertarget.cpp rendertarget.h rendercontextcollector.cpp rendercontextcollector.h)	
			FolderSources(sources render fonts font.cpp font.h fontloader.cpp fontloader.h glyph.cpp glyph.h)
			FolderSources(sources render passes bloompass.cpp bloompass.h blurpass.cpp blurpass.h fullscreeneffectpass.cpp fullscreeneffectpass.h readbackpass.cpp readbackpass.h)
				FolderSources(sources passes shaders bloom.hlsl blur.hlsl tonemapping.hlsl)
		
add_plugin(Render Madgine Core ${sources} PRECOMPILED_HEADER src/Madgine/renderlib.h EXTERNAL_DEPS freetype API_PLUGIN EXCLUSIVE ATLEAST_ONE)

target_link_plugins(Render Debugger RenderLoaders ImageLoader)
target_link_plugin_groups(Render Render)

target_link_libraries(Render PUBLIC RenderLib Meta Modules CodeGen FilesystemSerialize MemorySerialize)
target_link_libraries(Render PRIVATE freetype lib_msdfgen)

target_include_directories(Render PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_include_directories(Render PRIVATE src)

target_ship_folder(Render ${CMAKE_BINARY_DIR}/shadercache)

if (NOT MADGINE_CONFIGURATION)
	target_compile_definitions(Render PRIVATE SHADERGEN_LOCATION="$<TARGET_FILE:ShaderGen>")
endif()

set(sources "")
FolderSources(sources "" tools)
	FolderSources(sources tools Madgine_Tools interactivecamera.cpp interactivecamera.h)
		FolderSources(sources Madgine_Tools render rendercontexttool.cpp rendercontexttool.h)

add_tools(Render ${sources} PRECOMPILED_HEADER tools/Madgine_Tools/rendertoolslib.h)


