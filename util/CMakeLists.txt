include(ExternalProject)

add_executable(ShaderGen IMPORTED GLOBAL)

set(endpoint)

if (CMAKE_HOST_WIN32)
	set(endpoint windows-latest)
	set(hash SHA256=ef739a12848321caae57f970fd82c32bb8c119b6a12bf8e8be8e922429e824f8)
elseif ("${CMAKE_HOST_SYSTEM_NAME}" STREQUAL "Darwin")
	set(endpoint macos-latest)
	set(hash SHA256=45f4483d5680d38f3f03404d1e35682175f5e4b8951fc942b82c10fe8827e53d)
elseif ("${CMAKE_HOST_SYSTEM_NAME}" STREQUAL "Linux")
	set(endpoint ubuntu-latest)
	set(hash SHA256=7a40b142ebea11e27b75fbe8729f36787ac1c791e4b1d5bf2ae4d7d3353109db)
else()
	MESSAGE(FATAL_ERROR "Unknown host platform to fetch ShaderGen")
endif()

set(version v0.0.4)

FetchContent_Declare(
  ShaderGenExt 
  URL https://github.com/MadManStudios/MadgineShadergen/releases/download/${version}/${endpoint}.zip
  URL_HASH ${hash}
)

FetchContent_MakeAvailable(ShaderGenExt)

set(shadergenPath ${shadergenext_SOURCE_DIR}/ShaderGen${HOST_EXECUTABLE_SUFFIX})

set_target_properties(ShaderGen 
	PROPERTIES ShaderGenTargets "-CPP"
	IMPORTED_LOCATION ${shadergenPath})

add_tooling_parameters(--shadergen ${shadergenPath})
	
function(add_shadergen_target target flag)

	get_target_property(exclude ${target} EXCLUDE_FROM_ALL)
	if (NOT exclude)
		add_dependencies(${target} ShaderGen)

		get_target_property(targets ShaderGen ShaderGenTargets)
	    list(APPEND targets -${flag})
		list(REMOVE_DUPLICATES targets)
		set_target_properties(ShaderGen PROPERTIES ShaderGenTargets "${targets}")

		add_tooling_parameters(--shadergen-target ${flag})
	endif()

endfunction(add_shadergen_target)


add_library(dxcompiler SHARED IMPORTED GLOBAL)

set_target_properties(dxcompiler 
	PROPERTIES
	IMPORTED_LOCATION ${shadergenext_SOURCE_DIR}/dxcompiler${CMAKE_SHARED_LIBRARY_SUFFIX}
	IMPORTED_IMPLIB ${shadergenext_SOURCE_DIR}/dxcompiler${CMAKE_IMPORT_LIBRARY_SUFFIX} )

target_include_directories(dxcompiler INTERFACE ${shadergenext_SOURCE_DIR})

add_notices(dxcompiler
	READABLE_NAME DirectXShaderCompiler 
	LICENSE_FILE ${shadergenext_SOURCE_DIR}/DXCompiler-LICENSE.txt )