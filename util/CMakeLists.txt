include(ExternalProject)

add_executable(ShaderGen IMPORTED GLOBAL)

set(endpoint)

if (CMAKE_HOST_WIN32)
	set(endpoint windows-latest)
	set(hash SHA256=30847af458406efc735c6c04dbf5e624a58ac9ce23825657b81477ddbfe36553)
elseif ("${CMAKE_HOST_SYSTEM_NAME}" STREQUAL "Darwin")
	set(endpoint macos-latest)
	set(hash SHA256=4a7aaf835de4dd0bc2b3420c88e1dbe8c9f4217a4eddc00875d9d2d07937bcf4)
elseif ("${CMAKE_HOST_SYSTEM_NAME}" STREQUAL "Linux")
	set(endpoint ubuntu-latest)
	set(hash SHA256=a4a8115ad5b1e084e1220660fa15ab8ec35a91ffdc8420047c07fdec5330db78)
else()
	MESSAGE(FATAL_ERROR "Unknown host platform to fetch ShaderGen")
endif()

set(version v0.0.3)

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