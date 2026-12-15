#include "auto_continue.hpp"
#include "auto_equip.hpp"
#include "cat_select.hpp"
#include "clip.hpp"
#include "crash.hpp"
#include "dialogue_skip.hpp"
#include "encounter_preview.hpp"
#include "frame.hpp"
#include "free_camera.hpp"
#include "furniture_edit.hpp"
#include "furniture_grid.hpp"
#include "image.hpp"
#include "input.hpp"
#include "item_sets.hpp"
#include "log.hpp"
#include "game.hpp"
#include "house_select.hpp"
#include "map_screen.hpp"
#include "mod_data.hpp"
#include "path_drawing.hpp"
#include "sequences.hpp"
#include "settings.hpp"
#include "toadie_tell.hpp"
#include "treasure_room.hpp"
#include "upgrade_tooltips.hpp"
#include "visible_traps.hpp"
#include "world_event.hpp"

#include <MinHook.h>
#include <windows.h>

constexpr wchar_t LOG_FILE[] = L"mewgenics-enhancement.log";
constexpr wchar_t SETTINGS_FILE[] = L"settings.ini";
constexpr wchar_t STATE_FILE[] = L"last_save.gon";

// A loader and the game's own -loaddlls may both load the mod, from different paths. Only the first copy runs.
BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason != DLL_PROCESS_ATTACH) return TRUE;

    wchar_t buffer[MAX_PATH];
    GetModuleFileNameW(module, buffer, MAX_PATH);
    std::wstring path = buffer;
    auto nameBegin = path.find_last_of(L"\\/") + 1;
    if (GetModuleHandleW(path.c_str() + nameBegin) != module) return TRUE;

    auto directory = path.substr(0, nameBegin);
    logger.load(directory + LOG_FILE);
    settings.load(directory + SETTINGS_FILE);
    crash::load(module);
    state.load(directory + STATE_FILE);
    image.load();
    MH_Initialize();

    input::load();
    clip::load();
    frame.load();
    game::load();
    modData.load(directory);
    autoContinue.load();
    dialogueSkip.load();
    sequences.load();
    freeCamera.load();
    mapScreen.load();
    encounterPreview.load();
    worldEvent.load();
    treasureRoom.load();
    visibleTraps.load();
    toadieTell.load();
    pathDrawing.load();
    itemSets.load();
    upgradeTooltips.load();
    autoEquip.load();
    furnitureGrid.load();
    house_select::load();
    furnitureEdit.load();
    catSelect.load(directory);

    logger.write("hooks enabled: %s", MH_StatusToString(MH_EnableHook(MH_ALL_HOOKS)));
    return TRUE;
}
