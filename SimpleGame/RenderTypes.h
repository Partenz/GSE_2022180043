#pragma once

struct Point
{
    float x;
    float y;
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
