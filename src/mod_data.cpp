#include "mod_data.hpp"
#include "game.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <cstring>
#include <vector>
#include <windows.h>

ModData modData;

struct DataPath
{
    const char* key;
    const char* prefix;
};

constexpr char FILE_LOAD_ANCHOR[] = "modinfo.gon";
constexpr int FILE_LOAD_CALL = 1;
constexpr int FILE_BUILD_CALL = 7;
constexpr uintptr_t FILE_DATA_OFFSET = 0x20;
constexpr uintptr_t FILE_SIZE_OFFSET = 0x28;
constexpr DataPath DATA_PATHS[] = {
    { "rewritten_descriptions", "data\\abilities\\" },
    { "rewritten_descriptions", "data\\characters\\" },
    { "rewritten_descriptions", "data\\items\\" },
    { "rewritten_descriptions", "data\\keyword_tooltips.gon" },
    { "rewritten_descriptions", "data\\passives\\" },
    { "rewritten_descriptions", "data\\text\\descriptions_" },
    { "steven_dialogue", "data\\npc_scripts\\" },
};

using FileBuild = uintptr_t (*)(uintptr_t file, MsvcString* name, MsvcString* directory);

static FileBuild file_build_original;
static std::string modDirectory;
static std::vector<const char*> blockedPrefixes;

// A file of a feature that is off is read as usual and then left empty. A patch or a text table with nothing in it
// changes nothing, while a missing text table would crash the game's text loader.
static uintptr_t file_build_hook(uintptr_t file, MsvcString* name, MsvcString* directory)
{
    char path[MAX_PATH];
    auto joined = std::string(game::text_get(*directory)) + game::text_get(*name);
    auto length = GetFullPathNameA(joined.c_str(), MAX_PATH, path, nullptr);
    auto isOwn = length && length < MAX_PATH && !_strnicmp(path, modDirectory.c_str(), modDirectory.size());
    auto relative = path + modDirectory.size();
    auto isBlocked = false;

    for (auto prefix : blockedPrefixes)
        isBlocked = isBlocked || (isOwn && !_strnicmp(relative, prefix, strlen(prefix)));

    file_build_original(file, name, directory);

    auto data = *(char**)(file + FILE_DATA_OFFSET);
    if (!isBlocked || !data) return file;

    *data = '\0';
    *(int*)(file + FILE_SIZE_OFFSET) = 0;
    return file;
}

void ModData::load(const std::wstring& directory)
{
    for (auto& dataPath : DATA_PATHS)
        if (!settings.is_enabled(dataPath.key)) blockedPrefixes.push_back(dataPath.prefix);
    if (blockedPrefixes.empty()) return;

    modDirectory.resize(WideCharToMultiByte(CP_ACP, 0, directory.c_str(), (int)directory.size(), nullptr, 0, nullptr, nullptr));
    WideCharToMultiByte(CP_ACP, 0, directory.c_str(), (int)directory.size(), modDirectory.data(), (int)modDirectory.size(), nullptr, nullptr);

    auto reference = image.reference_find(FILE_LOAD_ANCHOR);
    auto fileLoad = reference ? image.call_find(reference, CallSide::AFTER, FILE_LOAD_CALL) : 0;
    auto fileBuild = fileLoad ? image.call_find(fileLoad, CallSide::AFTER, FILE_BUILD_CALL) : 0;
    auto status = fileBuild ? MH_CreateHook((void*)fileBuild, (void*)file_build_hook, (void**)&file_build_original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("mod_data: file constructor at %p, %s, %d paths off", (void*)fileBuild, MH_StatusToString(status), (int)blockedPrefixes.size());
}
