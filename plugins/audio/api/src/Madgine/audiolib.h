#pragma once

/// @cond

#include "Madgine/behaviorlib.h"
#include "Madgine/resourceslib.h"
#include "Madgine/rootlib.h"

#if defined(Audio_EXPORTS)
#    define MADGINE_AUDIO_EXPORT DLL_EXPORT
#else
#    define MADGINE_AUDIO_EXPORT DLL_IMPORT
#endif

#include "audioforward.h"

#include <numeric>

/// @endcond
