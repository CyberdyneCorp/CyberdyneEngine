// The module that owns Jolt, giving a Jolt type to everybody who includes its header.
//
// tools/layercheck/layercheck.py --check thirdparty must reject it: the owner may name its library
// in its own sources and never in a public header.
#pragma once

#include <Jolt/Jolt.h>

struct Solver {
    JPH::uint32 bodies = 0;
};
