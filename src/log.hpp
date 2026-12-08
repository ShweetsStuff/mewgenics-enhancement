#pragma once

#include <string>

// Appends lines to mewgenics-enhancement.log beside the DLL, mostly to report anchors a game update broke.
class Log
{
public:
    void load(const std::wstring& path);
    void write(const char* format, ...);

private:
    std::wstring path;
};

extern Log logger;
