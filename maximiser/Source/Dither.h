#pragma once

#include "../../shared/Source/SongsmithDither.h"

// audio-plugins#386: the Maximiser's dither moved to the shared library, unchanged, so the Optical Leveller uses the same one.
namespace Max
{
    using Dither = Songsmith::Dither;
}
