#include "world_event.hpp"
#include "event_odds.hpp"
#include "image.hpp"
#include "log.hpp"
#include "sequences.hpp"

#include <MinHook.h>

WorldEvent worldEvent;

constexpr int COMPONENT_UPDATE_SLOT = 10;
constexpr char WORLD_EVENT_RTTI[] = ".?AVWorldEvent@glaiel@@";

using Update = void (*)(uintptr_t component);
static Update event_update_original;

static void event_update_hook(uintptr_t event)
{
    sequences.event_update(event);
    event_update_original(event);
    eventOdds.update(event);
}

void WorldEvent::load()
{
    eventOdds.load();

    auto update = image.vtable_slot_get(WORLD_EVENT_RTTI, COMPONENT_UPDATE_SLOT);
    auto status = update ? MH_CreateHook(update, (void*)event_update_hook, (void**)&event_update_original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("world_event: update at %p, %s", update, MH_StatusToString(status));
}
