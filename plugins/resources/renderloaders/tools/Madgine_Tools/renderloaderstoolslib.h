#pragma once

#include "Madgine/renderloaderslib.h"
#include "Madgine_Tools/toolslib.h"

#if defined(RenderLoadersTools_EXPORTS)
#    define MADGINE_RENDERLOADERS_TOOLS_EXPORT DLL_EXPORT
#else
#    define MADGINE_RENDERLOADERS_TOOLS_EXPORT DLL_IMPORT
#endif

#include "renderloaderstoolsforward.h"