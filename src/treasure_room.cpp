#include "treasure_room.hpp"
#include "clip.hpp"
#include "fast_forward.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>

TreasureRoom treasureRoom;

constexpr int COMPONENT_UPDATE_SLOT = 10;
constexpr int SKIP_TAIL_FRAMES = 15;
constexpr int INTRO_STOP_FRAME = 29;
constexpr char SHOP_RTTI[] = ".?AVShop@glaiel@@";
constexpr char CLICK_ANCHOR[] = "_Click";
constexpr char CHEST_LAMBDA_RTTI[] = ".?AV?$_Func_impl_no_alloc@V<lambda_4>@?L@??init@Shop@glaiel@@QEAAXV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@V?$vector@UShopItem@glaiel@@V?$allocator@UShopItem@glaiel@@@std@@@6@_N@Z@X$$V@std@@";
constexpr uintptr_t SHOP_RENDERER_OFFSET = 0x38;
constexpr uintptr_t SHOP_IS_TREASURE_OFFSET = 0x79;
constexpr uintptr_t SHOP_IS_OPENED_OFFSET = 0x7a;
constexpr uintptr_t SHOP_IS_OPEN_QUEUED_OFFSET = 0x7d;
constexpr uintptr_t BUTTON_CALLBACK_OFFSET = 0xf0;
constexpr int LAMBDA_SHOP_INDEX = 1;

using Update = void (*)(uintptr_t component);
using Click = void (*)(uintptr_t button, bool isForced);

static Update shop_update_original;
static Click button_click_original;
static uintptr_t chestLambdaVtable;

static void shop_update_hook(uintptr_t shop)
{
    auto movieClip = *(uint8_t*)(shop + SHOP_IS_TREASURE_OFFSET) ? clip::from_renderer(*(uintptr_t*)(shop + SHOP_RENDERER_OFFSET)) : 0;
    if (movieClip && clip::is_playing(movieClip))
    {
        auto isOpenQueued = *(uint8_t*)(shop + SHOP_IS_OPEN_QUEUED_OFFSET);
        auto isOpening = *(uint8_t*)(shop + SHOP_IS_OPENED_OFFSET);

        if (isOpenQueued) clip::skip_to(movieClip, INTRO_STOP_FRAME);
        else if (isOpening && fastForward.is_skipped(shop) && fastForward.is_skip_fresh())
            clip::skip_to(movieClip, clip::frame_count_get(movieClip) - 1 - SKIP_TAIL_FRAMES);
    }

    shop_update_original(shop);
}

// Clicks on the chest after its open is queued would only replay the open and reveal sounds, so they are dropped.
static void button_click_hook(uintptr_t button, bool isForced)
{
    auto callback = *(uintptr_t**)(button + BUTTON_CALLBACK_OFFSET);
    auto isChest = callback && callback[0] == chestLambdaVtable;
    if (isChest && *(uint8_t*)(callback[LAMBDA_SHOP_INDEX] + SHOP_IS_OPEN_QUEUED_OFFSET)) return;

    button_click_original(button, isForced);
}

static void hook_create(const char* name, void* target, void* detour, void** original)
{
    auto status = target ? MH_CreateHook(target, detour, original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("treasure_room: %s at %p, %s", name, target, MH_StatusToString(status));
}

void TreasureRoom::load()
{
    if (!settings.is_enabled("treasure_room")) return;

    chestLambdaVtable = image.vtable_find(CHEST_LAMBDA_RTTI);
    hook_create("Shop update", image.vtable_slot_get(SHOP_RTTI, COMPONENT_UPDATE_SLOT), (void*)shop_update_hook, (void**)&shop_update_original);
    if (chestLambdaVtable)
        hook_create("Button click", (void*)image.function_find(CLICK_ANCHOR), (void*)button_click_hook, (void**)&button_click_original);
}
