#pragma once
#include <Windows.h>
#include <filesystem>

inline std::filesystem::path RuntimeDirectory()
{
    wchar_t path[32768] = {};
    const DWORD length = GetModuleFileNameW(nullptr, path, 32768);
    if (length > 0 && length < 32768)
    {
        return std::filesystem::path(path).parent_path();
    }
    return std::filesystem::path(L".");
}
