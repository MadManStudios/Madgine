
Project(RenderLoaders)

set(sources "")
FolderSources(sources "" src)
	FolderSources(sources src Madgine renderloaderslib.h)
		FolderSources(sources Madgine renderloaders gpumeshdata.h gpumeshloader.cpp gpumeshloader.h meshdata.cpp meshdata.h meshloader.cpp meshloader.h shaderobject.cpp)


add_plugin(RenderLoaders Madgine Resources ${sources} PRECOMPILED_HEADER src/Madgine/renderloaderslib.h)

target_link_libraries(RenderLoaders PRIVATE assimp)

target_link_plugins(RenderLoaders Resources)


set(sources "")
FolderSources(sources "" tools)
	FolderSources(sources tools Madgine_Tools renderloaderstoolsforward.h renderloaderstoolslib.h)
		FolderSources(sources Madgine_Tools renderloaders renderloaderstoolconfig.cpp renderloaderstoolconfig.h)


add_tools(RenderLoaders ${sources} PRECOMPILED_HEADER tools/Madgine_Tools/renderloaderstoolslib.h)
