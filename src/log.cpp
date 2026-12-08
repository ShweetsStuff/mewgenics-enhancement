#include "log.hpp"

#include <cstdarg>
#include <cstdio>

Log logger;

constexpr int LOG_LINE_MAX = 512;

void Log::load(const std::wstring& logPath)
{
    path = logPath;

    auto file = _wfopen(path.c_str(), L"w");
    if (file) fclose(file);
}

void Log::write(const char* format, ...)
{
    char line[LOG_LINE_MAX];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);

    auto file = _wfopen(path.c_str(), L"a");
    if (!file) return;

    fprintf(file, "%s\n", line);
    fclose(file);
}
