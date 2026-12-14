#pragma once

#include "Madgine/resourceslib.h"

#include "Madgine/render/renderforward.h"

#if defined(RenderLoaders_EXPORTS)
#    define MADGINE_RENDERLOADERS_EXPORT DLL_EXPORT
#else
#    define MADGINE_RENDERLOADERS_EXPORT DLL_IMPORT
#endif

#include "renderloadersforward.h"
