#pragma once
#include <limits>

struct Point
{
    float x;
    float y;
    // Projected world elevation. Screen-facing 2.5D primitives inherit their actor's plane.
    float height = std::numeric_limits<float>::quiet_NaN();
};

// RGB is authored in sRGB. Emission multiplies linear radiance in the HDR world pass.
struct Color
{
    float r;
    float g;
    float b;
    float a = 1.0f;
    float emission = 1.0f;
};
