#pragma once
#include <cstdint>
#include <map>
#include <utility>

// Shared navigation data; actors query the field without owning the world or each other.
struct NavigationField
{
    float timer = 0.0f;
    std::map<std::pair<std::int64_t, std::int64_t>, int> costs;
};
