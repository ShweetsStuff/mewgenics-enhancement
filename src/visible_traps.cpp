#include "visible_traps.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>

VisibleTraps visibleTraps;

constexpr int TRAP_UPDATE_SLOT = 10;
constexpr char TRAP_RTTI[] = ".?AVTrap@glaiel@@";
constexpr uintptr_t TRAP_NODE_OFFSET = 0x48;
constexpr uintptr_t TRAP_FADE_OFFSET = 0x140;
constexpr uintptr_t NODE_ALPHA_OFFSET = 0x60;
constexpr double ALPHA_OPAQUE = 1.0;

using Update = void (*)(uintptr_t trap);
static Update trap_update_original;

// The game's trap update only fades traps not allied with the player. Holding them opaque, as its own reveal does,
// leaves triggering, stepping and the AI's trap knowledge untouched.
static void trap_update_hook(uintptr_t trap)
{
    *(double*)(trap + TRAP_FADE_OFFSET) = ALPHA_OPAQUE;

    auto node = *(uintptr_t*)(trap + TRAP_NODE_OFFSET);
    if (node) *(double*)(node + NODE_ALPHA_OFFSET) = ALPHA_OPAQUE;
}

void VisibleTraps::load()
{
    if (!settings.is_enabled("visible_traps")) return;

    auto update = image.vtable_slot_get(TRAP_RTTI, TRAP_UPDATE_SLOT);
    auto status = update ? MH_CreateHook(update, (void*)trap_update_hook, (void**)&trap_update_original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("visible_traps: Trap update at %p, %s", update, MH_StatusToString(status));
}
