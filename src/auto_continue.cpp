#include "auto_continue.hpp"
#include "image.hpp"
#include "log.hpp"
#include "sequences.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <cstring>
#include <windows.h>

AutoContinue autoContinue;

constexpr int COMPONENT_UPDATE_SLOT = 10;
constexpr int SLOT_COUNT = 3;
constexpr char CONTINUE_FILE_ANCHOR[] = "amb_beanies_lab.ogg";
constexpr char OPEN_SAVE_SELECTION_ANCHOR[] = "SaveSelectionScreen";
constexpr char PLAY_CUTSCENE_IMMEDIATE[] = "Cutscene";
constexpr char GAME_INIT_ANCHOR[] = "game_intro";
constexpr char INTRO_NAME[] = "game_intro";
constexpr char STATE_SLOT_KEY[] = "slot";
constexpr char SWAP_WINDOW_EXPORT[] = "SDL_GL_SwapWindow";
constexpr ULONGLONG HOLD_MILLISECONDS_MAX = 3000;
constexpr uint8_t TRANSITION_SCENE_IS_RUNNING_OFFSET = 0x38;
constexpr uintptr_t APP_DIRECTOR_OFFSET = 0x180;
constexpr uintptr_t SCENE_SIZE = 0x500;
constexpr int COMPONENT_SCENE_INDEX = 4;
constexpr int COMPONENT_DIRECTOR_INDEX = 5;
constexpr uintptr_t SELECTION_SLOTS_OFFSET = 0x50;
constexpr uintptr_t SELECTION_IS_BUSY_OFFSET = 0x90;
constexpr uintptr_t COMPONENT_SCENE_OFFSET = 0x20;
constexpr uintptr_t SCENE_IS_HIDDEN_OFFSET = 0x4d9;
constexpr uintptr_t SLOT_INFO_SIZE = 0xcb8;
constexpr uintptr_t SLOT_INFO_IS_CORRUPTED_OFFSET = 0xc8c;
constexpr uintptr_t SLOT_INFO_WARNING_LENGTH_OFFSET = 0xca0;
constexpr uintptr_t MSVC_STRING_SIZE_OFFSET = 0x10;
constexpr uintptr_t MSVC_STRING_CAPACITY_OFFSET = 0x18;
constexpr size_t MSVC_STRING_INLINE_CAPACITY = 15;

using Update = void (*)(uintptr_t component);
using ContinueFile = void (*)(uintptr_t selection, int slot, bool isNewFile);
using PlayCutscene = void (*)(uintptr_t name, uintptr_t onFinish, uintptr_t onCreated, bool isTransitioned, bool isMusicKept);
using LambdaCall = void (*)(uintptr_t* lambda);
using SwapWindow = uintptr_t (*)(uintptr_t window);

static Update selection_update_original;
static ContinueFile continue_file_original;
static PlayCutscene play_cutscene_original;
static LambdaCall open_save_selection;
static SwapWindow swap_window_original;
static uintptr_t* transitionScene;
static bool isIntroReplaced;
static bool isSelectionSeen;
static bool isBypassed;

static bool is_transition_running()
{
    return *transitionScene && *(uint8_t*)(*transitionScene + TRANSITION_SCENE_IS_RUNNING_OFFSET);
}

static bool is_bypass_held()
{
    isBypassed = isBypassed || (GetAsyncKeyState(VK_SHIFT) & 0x8000);
    return isBypassed;
}

static bool is_string_equal(uintptr_t string, const char* other)
{
    auto size = *(size_t*)(string + MSVC_STRING_SIZE_OFFSET);
    auto isHeap = *(size_t*)(string + MSVC_STRING_CAPACITY_OFFSET) > MSVC_STRING_INLINE_CAPACITY;
    auto text = isHeap ? *(const char**)string : (const char*)string;
    return size == strlen(other) && !memcmp(text, other, size);
}

// Never creates the launch intro, so its music never starts. File select opens on the next frame instead.
// The skipped arguments are callee-destroyed by value, so they leak once, which is harmless.
static void play_cutscene_hook(uintptr_t name, uintptr_t onFinish, uintptr_t onCreated, bool isTransitioned, bool isMusicKept)
{
    auto isIntro = !isIntroReplaced && is_string_equal(name, INTRO_NAME);
    if (isIntro && !is_bypass_held())
    {
        isIntroReplaced = true;
        return;
    }

    play_cutscene_original(name, onFinish, onCreated, isTransitioned, isMusicKept);
}

// Keeps the load screen up until the continue's black cover is drawn, so no empty frame shows between them.
static uintptr_t swap_window_hook(uintptr_t window)
{
    static ULONGLONG holdStart;
    auto isHeld = isIntroReplaced && (!isSelectionSeen || sequences.is_cover_pending());
    if (isHeld && !holdStart) holdStart = GetTickCount64();
    if (!isHeld || GetTickCount64() - holdStart > HOLD_MILLISECONDS_MAX) return swap_window_original(window);

    return 1;
}

static bool is_slot_loadable(uintptr_t selection, int slot)
{
    if (slot < 0 || slot >= SLOT_COUNT) return false;

    auto info = *(uintptr_t*)(selection + SELECTION_SLOTS_OFFSET) + slot * SLOT_INFO_SIZE;
    auto isUsed = *(uint8_t*)info;
    auto isCorrupted = *(uint8_t*)(info + SLOT_INFO_IS_CORRUPTED_OFFSET);
    auto isWarned = *(size_t*)(info + SLOT_INFO_WARNING_LENGTH_OFFSET) != 0;
    return isUsed && !isCorrupted && !isWarned;
}

// Continues the remembered slot on the first file select tick, through the game's own continue. File select stays
// hidden and the continue circle starts fully closed, so the game opens out of black. Anything unusual shows the screen to the player.
static void selection_update_hook(uintptr_t selection)
{
    selection_update_original(selection);
    if (isSelectionSeen || !isIntroReplaced) return;

    isSelectionSeen = true;
    auto slot = state.number_get(STATE_SLOT_KEY, -1);
    auto scene = *(uintptr_t*)(selection + COMPONENT_SCENE_OFFSET);
    *(uint8_t*)(scene + SCENE_IS_HIDDEN_OFFSET) = !is_slot_loadable(selection, slot) ? 0 : 1;
    if (!*(uint8_t*)(scene + SCENE_IS_HIDDEN_OFFSET)) return;

    *(uint8_t*)(selection + SELECTION_IS_BUSY_OFFSET) = 1;
    sequences.transition_cover_next();
    continue_file_original(selection, slot, false);
    if (!is_transition_running()) *(uint8_t*)(scene + SCENE_IS_HIDDEN_OFFSET) = 0;
}

// Remembers every slot the player commits to, new or continued.
static void continue_file_hook(uintptr_t selection, int slot, bool isNewFile)
{
    if (!is_transition_running() && state.number_get(STATE_SLOT_KEY, -1) != slot)
    {
        state.number_set(STATE_SLOT_KEY, slot);
        state.save();
    }

    continue_file_original(selection, slot, isNewFile);
}

// Opens file select, hidden, once the replaced intro would have started. The opener closes its caller's scene,
// so it gets a stand-in component whose scene is a scratch buffer.
void AutoContinue::update(uintptr_t app)
{
    static bool isOpened;
    if (!isIntroReplaced || isOpened) return;

    isOpened = true;
    static uint8_t scratchScene[SCENE_SIZE];
    uintptr_t component[COMPONENT_DIRECTOR_INDEX + 1] = {};
    component[COMPONENT_SCENE_INDEX] = (uintptr_t)scratchScene;
    component[COMPONENT_DIRECTOR_INDEX] = app + APP_DIRECTOR_OFFSET;

    uintptr_t lambda[] = { 0, (uintptr_t)component };
    open_save_selection(lambda);

    auto scenes = (uintptr_t**)(app + APP_DIRECTOR_OFFSET);
    if (scenes[1] > scenes[0]) *(uint8_t*)(scenes[1][-1] + SCENE_IS_HIDDEN_OFFSET) = 1;
}

static void hook_create(const char* name, void* target, void* detour, void** original)
{
    auto status = target ? MH_CreateHook(target, detour, original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("auto_continue: %s at %p, %s", name, target, MH_StatusToString(status));
}

void AutoContinue::load()
{
    auto continueFile = image.function_find(CONTINUE_FILE_ANCHOR);
    transitionScene = continueFile ? (uintptr_t*)image.global_find(continueFile, TRANSITION_SCENE_IS_RUNNING_OFFSET) : nullptr;
    if (!transitionScene) return logger.write("auto_continue: transition scene not found");

    hook_create("ContinueFile", (void*)continueFile, (void*)continue_file_hook, (void**)&continue_file_original);
    if (!settings.is_enabled("auto_continue")) return;

    open_save_selection = (LambdaCall)image.function_find(OPEN_SAVE_SELECTION_ANCHOR);
    auto playCutscene = image.function_find_immediate(PLAY_CUTSCENE_IMMEDIATE, GAME_INIT_ANCHOR);
    logger.write("auto_continue: open save selection at %p", (void*)open_save_selection);
    if (!open_save_selection) return;

    hook_create("play_cutscene", (void*)playCutscene, (void*)play_cutscene_hook, (void**)&play_cutscene_original);
    hook_create("SDL_GL_SwapWindow", (void*)GetProcAddress(GetModuleHandleW(nullptr), SWAP_WINDOW_EXPORT), (void*)swap_window_hook,
        (void**)&swap_window_original);
    hook_create("SaveSelection", image.vtable_slot_get(".?AVSaveSelection@glaiel@@", COMPONENT_UPDATE_SLOT),
        (void*)selection_update_hook, (void**)&selection_update_original);
}
