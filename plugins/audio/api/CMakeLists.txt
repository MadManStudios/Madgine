Project(Audio)

add_subdirectory(shared)

set(sources "")
FolderSources(sources "" src)
	FolderSources(sources src Madgine audioforward.h audiolib.h)
		FolderSources(sources Madgine audio audioapi.cpp audioapi.h audiobuffer.h audioloader.cpp audioloader.h channel.cpp channel.h)
			FolderSources(sources audio util oggdecode.cpp oggdecode.h oggdecodebuf.cpp oggdecodebuf.h sincresampler.cpp sincresampler.h)

add_plugin(Audio Madgine API ${sources} PRECOMPILED_HEADER src/Madgine/audiolib.h API_PLUGIN EXCLUSIVE)

target_link_plugins(Audio Behavior Resources)

target_link_libraries(Audio PRIVATE vorbisfile)

