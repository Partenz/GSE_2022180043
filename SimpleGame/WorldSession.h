#pragma once
#include <cstdint>
#include <random>
#include <string>

struct WorldSession
{
    std::uint32_t seed = 0;
    std::mt19937 random;
    int generation = 1;
    float noticeTimer = 0.0f;
    std::wstring notice;
    bool showRange = true;
};
