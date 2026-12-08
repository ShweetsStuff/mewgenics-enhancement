#include "map_screen.hpp"
#include "image.hpp"
#include "log.hpp"
#include "free_camera.hpp"
#include "map_tooltips.hpp"

#include <MinHook.h>

MapScreen mapScreen;

constexpr int COMPONENT_UPDATE_SLOT = 10;
constexpr char MAP_SCREEN_RTTI[] = ".?AVMapScreen@glaiel@@";

using Update = void (*)(uintptr_t component);
static Update map_update_original;

static void map_update_hook(uintptr_t screen)
{
    freeCamera.map_update_before(screen);
    map_update_original(screen);
    freeCamera.map_update_after(screen);
    mapTooltips.update(screen);
}

void MapScreen::load()
{
    mapTooltips.load();

    auto update = image.vtable_slot_get(MAP_SCREEN_RTTI, COMPONENT_UPDATE_SLOT);
    auto status = update ? MH_CreateHook(update, (void*)map_update_hook, (void**)&map_update_original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("map_screen: update at %p, %s", update, MH_StatusToString(status));
}
