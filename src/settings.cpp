#include "settings.hpp"

#include <cstdlib>
#include <windows.h>

Settings settings;
Settings state;

constexpr DWORD SETTINGS_SIZE_MAX = 1 << 16;
constexpr char KEY_END[] = " \t=";
constexpr char VALUE_GAP[] = " \t=";
constexpr char VALUE_END[] = " \t\r;#";
constexpr char COMMENT_STARTS[] = ";#[";
constexpr const char* OFF_VALUES[] = { "0", "false", "no", "off" };

void Settings::load(const std::wstring& settingsPath)
{
    path = settingsPath;

    auto file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;

    std::string text(SETTINGS_SIZE_MAX, '\0');
    DWORD length = 0;
    ReadFile(file, text.data(), SETTINGS_SIZE_MAX, &length, nullptr);
    CloseHandle(file);
    text.resize(length);

    size_t at = 0;
    while (at < text.size())
    {
        auto lineEnd = text.find('\n', at);
        if (lineEnd == std::string::npos) lineEnd = text.size();

        auto line = text.substr(at, lineEnd - at);
        auto keyEnd = line.find_first_of(KEY_END);
        auto valueBegin = keyEnd == std::string::npos ? std::string::npos : line.find_first_not_of(VALUE_GAP, keyEnd);
        auto isEntry = keyEnd > 0 && line.find_first_of(COMMENT_STARTS) != 0 && line.rfind("//", 0) != 0 && valueBegin != std::string::npos;
        if (isEntry) values[line.substr(0, keyEnd)] = line.substr(valueBegin, line.find_first_of(VALUE_END, valueBegin) - valueBegin);

        at = lineEnd + 1;
    }
}

void Settings::save()
{
    std::string text;
    for (auto& [key, value] : values)
        text += key + " " + value + "\n";

    auto file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;

    DWORD written = 0;
    WriteFile(file, text.data(), (DWORD)text.size(), &written, nullptr);
    CloseHandle(file);
}

bool Settings::is_enabled(const char* key)
{
    auto found = values.find(key);
    if (found == values.end()) return true;

    for (auto off : OFF_VALUES)
        if (found->second == off) return false;

    return true;
}

int Settings::number_get(const char* key, int fallback)
{
    auto found = values.find(key);
    return found == values.end() ? fallback : atoi(found->second.c_str());
}

void Settings::number_set(const char* key, int value)
{
    values[key] = std::to_string(value);
}
