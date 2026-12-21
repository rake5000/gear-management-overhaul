// Small text helpers shared by the equipment grid and the portrait picker. ASCII only: game names, keys and file
// names are ASCII, and other bytes (UTF-8 in localized text) are left as they are.
#pragma once

#include <string>

namespace text {

inline std::string Upper(std::string s)
{
    for (char& c : s)
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
    return s;
}

inline std::string Lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return s;
}

// The file name in a path ("gui/portraits/ranger2.tga" -> "ranger2.tga"); either slash.
inline const char* FileName(const char* path)
{
    const char* name = path;
    for (const char* c = path; *c; c++)
        if (*c == '/' || *c == '\\')
            name = c + 1;
    return name;
}

} // namespace text
