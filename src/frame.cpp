#include "frame.hpp"
#include "auto_continue.hpp"
#include "encounter_preview.hpp"
#include "fast_forward.hpp"
#include "image.hpp"
#include "input.hpp"
#include "log.hpp"
#include "toadie_tell.hpp"

#include <MinHook.h>

Frame frame;

constexpr char PUMP_ANCHOR[] = "OnApplicationRequestQuit";
constexpr char APPMAIN_ANCHOR[] = "void __cdecl glaiel::ApplicationBase::appmain(int,char *[])";

using EventPump = void (*)(uintptr_t app);
static EventPump event_pump_original;

static void event_pump_hook(uintptr_t app)
{
    input::frame_begin();
    event_pump_original(app);
    fastForward.update(app);
    autoContinue.update(app);
    toadieTell.update(app);
    encounterPreview.update(app);
}

void Frame::load()
{
    auto pump = image.function_find(PUMP_ANCHOR, APPMAIN_ANCHOR);
    auto status = pump ? MH_CreateHook((void*)pump, (void*)event_pump_hook, (void**)&event_pump_original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("frame: event pump at %p, %s", (void*)pump, MH_StatusToString(status));
}
