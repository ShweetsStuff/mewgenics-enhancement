#include "toadie_tell.hpp"
#include "game.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <cmath>
#include <cstring>
#include <unordered_map>

ToadieTell toadieTell;

constexpr char APPLY_STATUS_ANCHOR[] = "class glaiel::Status *__cdecl glaiel::apply_status(class std::basic_string<char,struct std::char_traits<char>,class std::allocator<char> >,class glaiel::Character *,int,const class GonObject *,class glaiel::Character *,struct glaiel::DamageInstance *,bool,bool)";
constexpr char DISGUISED_RTTI[] = ".?AVDisguised@glaiel@@";
constexpr char DISGUISED_NAME[] = "Disguised";
constexpr char BITMAP_ATLAS_ANCHOR[] = "bitmap_atlas";
constexpr char SHADER_SETUP_ANCHOR[] = "shadow_occluded";
constexpr char SHADER_NAME[] = "toadie_grey";
constexpr char SHADER_FILE[] = "toadie_grey.shader";
constexpr int DESTROY_SLOT = 5;
constexpr int LATE_UPDATE_SLOT = 11;
constexpr int REMOVE_SLOT = 45;
constexpr int SHADER_LOAD_CALL = 1;
constexpr int SHADER_BIND_CALL = 2;
constexpr int NAME_LENGTH_MAX = 64;
constexpr int LEA_RCX_LENGTH = 7;
constexpr int FIDGET_PERIOD_TICKS = 180;
constexpr int FIDGET_TICKS = 24;
constexpr int PHASE_SPREAD_SHIFT = 4;
constexpr double PI = 3.141592653589793;
constexpr double HOP_HEIGHT = 6.0;
constexpr double TILT_DEGREES = 6.0;
constexpr double TILT_WAVES = 2.0;
constexpr uint8_t LEA_RCX_BYTES[] = { 0x48, 0x8D, 0x0D };
constexpr uint8_t CMP_RCX_BYTES[] = { 0x48, 0x39, 0x0D };
constexpr int BIND_SCAN_BYTES = 0x40;
constexpr uintptr_t STATUS_IS_REMOVED_OFFSET = 0x75;
constexpr uintptr_t DISGUISE_PROP_OFFSET = 0xf0;
constexpr uintptr_t RENDERER_TRANSFORM_OFFSET = 0x40;
constexpr uintptr_t RENDERER_SHADER_OFFSET = 0x48;
constexpr uintptr_t TRANSFORM_Y_OFFSET = 0x88;
constexpr uintptr_t TRANSFORM_ROTATION_OFFSET = 0xa8;

using ApplyStatus = uintptr_t (*)(MsvcString* name, uintptr_t target, int stacks, uintptr_t config, uintptr_t source, uintptr_t damage,
    bool first, bool second);
using Passthrough = uintptr_t (*)(uintptr_t self, uintptr_t first, uintptr_t second, uintptr_t third);
using ShaderLoad = uintptr_t (*)(uintptr_t app, MsvcString* name, MsvcString* file);
using ShaderBind = void (*)(uintptr_t shader);
using AtlasSetup = void (*)(uintptr_t atlas);

static ApplyStatus apply_status_original;
static Passthrough late_update_original;
static Passthrough remove_original;
static Passthrough destroy_original;
static ShaderLoad shader_load;
static ShaderBind shader_bind;
static AtlasSetup bitmap_atlas_setup;
static AtlasSetup gradient_atlas_setup;
static uintptr_t bitmapAtlas;
static uintptr_t gradientAtlas;
static uintptr_t* currentShader;
static uintptr_t greyShader;
static bool isShaderTried;
static std::unordered_map<uintptr_t, int> tickCounts;

// Marks disguises cast during a battle. Toadies placed already disguised get theirs as a passive, not through here.
static uintptr_t apply_status_hook(MsvcString* name, uintptr_t target, int stacks, uintptr_t config, uintptr_t source, uintptr_t damage,
    bool first, bool second)
{
    char nameText[NAME_LENGTH_MAX] = {};
    strncpy(nameText, game::text_get(*name), NAME_LENGTH_MAX - 1);

    auto status = apply_status_original(name, target, stacks, config, source, damage, first, second);
    if (status && !strcmp(nameText, DISGUISED_NAME)) tickCounts.try_emplace(status, (int)(status >> PHASE_SPREAD_SHIFT) % FIDGET_PERIOD_TICKS);
    return status;
}

// Every few seconds the prop hops and wiggles, render-only. The game re-copies its position from the Toadie each tick.
static void fidget_apply(uintptr_t transform, int tick)
{
    auto phase = tick % FIDGET_PERIOD_TICKS;
    auto progress = phase < FIDGET_TICKS ? (double)phase / FIDGET_TICKS : 1.0;
    auto isFidgeting = progress < 1.0;

    *(double*)(transform + TRANSFORM_Y_OFFSET) += isFidgeting ? HOP_HEIGHT * sin(PI * progress) : 0.0;
    *(double*)(transform + TRANSFORM_ROTATION_OFFSET) = isFidgeting ? TILT_DEGREES * sin(2.0 * PI * TILT_WAVES * progress) * (1.0 - progress) : 0.0;
}

static uintptr_t late_update_hook(uintptr_t status, uintptr_t first, uintptr_t second, uintptr_t third)
{
    auto result = late_update_original(status, first, second, third);
    auto marked = tickCounts.find(status);
    auto prop = *(uintptr_t*)(status + DISGUISE_PROP_OFFSET);
    if (marked == tickCounts.end() || *(uint8_t*)(status + STATUS_IS_REMOVED_OFFSET) || !prop) return result;

    auto transform = *(uintptr_t*)(prop + RENDERER_TRANSFORM_OFFSET);
    if (transform) fidget_apply(transform, marked->second++);
    if (greyShader) *(uintptr_t*)(prop + RENDERER_SHADER_OFFSET) = greyShader;
    return result;
}

static uintptr_t remove_hook(uintptr_t status, uintptr_t first, uintptr_t second, uintptr_t third)
{
    tickCounts.erase(status);
    return remove_original(status, first, second, third);
}

static uintptr_t destroy_hook(uintptr_t status, uintptr_t first, uintptr_t second, uintptr_t third)
{
    tickCounts.erase(status);
    return destroy_original(status, first, second, third);
}

// Loads the mod's greyscale shader once on the main thread, then sets up its atlases the way the game does for its own.
void ToadieTell::update(uintptr_t app)
{
    if (isShaderTried || !shader_load || tickCounts.empty()) return;

    isShaderTried = true;
    MsvcString name;
    MsvcString file;
    game::string_build(name, SHADER_NAME);
    game::string_build(file, SHADER_FILE);
    greyShader = shader_load(app, &name, &file);
    if (!greyShader) return logger.write("toadie_tell: greyscale shader failed to load");

    auto previous = *currentShader;
    shader_bind(greyShader);
    bitmap_atlas_setup(bitmapAtlas);
    gradient_atlas_setup(gradientAtlas);
    if (previous) shader_bind(previous);
}

static uintptr_t lea_rcx_before(uintptr_t call)
{
    auto lea = call - LEA_RCX_LENGTH;
    return !memcmp((void*)lea, LEA_RCX_BYTES, sizeof(LEA_RCX_BYTES)) ? lea + LEA_RCX_LENGTH + *(int32_t*)(lea + 3) : 0;
}

static uintptr_t* current_shader_find(uintptr_t bind)
{
    for (auto at = bind; at < bind + BIND_SCAN_BYTES; at++)
        if (!memcmp((void*)at, CMP_RCX_BYTES, sizeof(CMP_RCX_BYTES))) return (uintptr_t*)(at + LEA_RCX_LENGTH + *(int32_t*)(at + 3));

    return nullptr;
}

// The game's shader setup loads, binds and gives each shader its atlases. The mod copies that sequence for its own.
static void shader_calls_find()
{
    auto bitmapSetup = image.function_find(BITMAP_ATLAS_ANCHOR);
    auto setup = image.function_find_calling(SHADER_SETUP_ANCHOR, bitmapSetup);
    auto reference = setup ? image.reference_find_in(SHADER_SETUP_ANCHOR, (void*)setup) : 0;
    auto bitmapCall = setup ? image.call_site_find(setup, bitmapSetup) : 0;
    if (!reference || !bitmapCall) return;

    auto gradientSetup = image.call_find(bitmapCall, CallSide::AFTER);
    auto gradientCall = image.call_site_find(setup, gradientSetup);
    auto bind = image.call_find(reference, CallSide::AFTER, SHADER_BIND_CALL);
    bitmapAtlas = lea_rcx_before(bitmapCall);
    gradientAtlas = gradientCall ? lea_rcx_before(gradientCall) : 0;
    currentShader = current_shader_find(bind);
    if (!bitmapAtlas || !gradientAtlas || !currentShader) return;

    shader_bind = (ShaderBind)bind;
    bitmap_atlas_setup = (AtlasSetup)bitmapSetup;
    gradient_atlas_setup = (AtlasSetup)gradientSetup;
    shader_load = (ShaderLoad)image.call_find(reference, CallSide::AFTER, SHADER_LOAD_CALL);
}

static void hook_create(const char* name, void* target, void* detour, void** original)
{
    auto status = target ? MH_CreateHook(target, detour, original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("toadie_tell: %s at %p, %s", name, target, MH_StatusToString(status));
}

void ToadieTell::load()
{
    if (!settings.is_enabled("toadie_tell") || !game::is_loaded()) return;

    shader_calls_find();
    logger.write("toadie_tell: shader load %p, bind %p, atlases %p %p, current %p", (void*)shader_load, (void*)shader_bind,
        (void*)bitmapAtlas, (void*)gradientAtlas, (void*)currentShader);

    hook_create("apply_status", (void*)image.function_find(APPLY_STATUS_ANCHOR), (void*)apply_status_hook, (void**)&apply_status_original);
    hook_create("Disguised late_update", image.vtable_slot_get(DISGUISED_RTTI, LATE_UPDATE_SLOT), (void*)late_update_hook, (void**)&late_update_original);
    hook_create("Disguised remove", image.vtable_slot_get(DISGUISED_RTTI, REMOVE_SLOT), (void*)remove_hook, (void**)&remove_original);
    hook_create("Status destroy", image.vtable_slot_get(DISGUISED_RTTI, DESTROY_SLOT), (void*)destroy_hook, (void**)&destroy_original);
}
