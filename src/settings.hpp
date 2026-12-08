#pragma once

#include <string>
#include <unordered_map>

// Flat key/value file beside the DLL, read as INI ("key = value ; note") or GON ("key value").
// Used for feature toggles (missing keys default to enabled) and small saved state.
class Settings
{
public:
    void load(const std::wstring& path);
    void save();
    bool is_enabled(const char* key);
    int number_get(const char* key, int fallback);
    void number_set(const char* key, int value);

private:
    std::unordered_map<std::string, std::string> values;
    std::wstring path;
};

extern Settings settings;
extern Settings state;
