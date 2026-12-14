#include "game.hpp"
#include "image.hpp"
#include "log.hpp"

#include <cstdio>
#include <cstring>
#include <intrin.h>
#include <cwchar>

namespace game
{
    constexpr char CURSED_ANCHOR[] = "ITEM_TOOLTIP_ADDITION_CURSED";
    constexpr char SOUND_ANCHOR[] = "Shop_CantAfford";
    constexpr char TOOLTIP_ANCHOR[] = "ObjectTooltip";
    constexpr char DIRECTOR_INIT_ANCHOR[] = "void __cdecl glaiel::MewDirector::init(class std::basic_string<char,struct std::char_traits<char>,class std::allocator<char> >)";
    constexpr char TOOLTIP_INIT_ANCHOR[] = "more than one tooltip created";
    constexpr char SUB_TOOLTIP_ANCHOR[] = "sb_";
    constexpr char KEYWORD_TOOLTIP_ANCHOR[] = "kw_tooltip_";
    constexpr char STATUS_ANCHOR[] = "status";
    constexpr char BANNER_ANCHOR[] = "CutsceneSkipBanner";
    constexpr char TEXT_SET_ANCHOR[] = "HOUSEBOSS_COUNTDOWN";
    constexpr char GON_LOAD_ANCHOR[] = "data/difficulties.gon";
    constexpr char LEVEL_INIT_ANCHOR[] = "void __cdecl glaiel::Level::init(class std::basic_string<char,struct std::char_traits<char>,class std::allocator<char> >)";
    constexpr uintptr_t GON_RESOURCE_ROOT_OFFSET = 0x28;
    constexpr char CURSOR_POINT_MODE[] = "btn_over";
    constexpr char CURSOR_ANCHOR_RTTI[] = ".?AVSaveSelection@glaiel@@";
    constexpr int CURSOR_PRIORITY = 1;
    constexpr int TEXT_SET_CALL = 1;
    constexpr char CHILD_BOUNDS_ANCHOR[] = "get_local_mouse_position on an object seen by no camera";
    constexpr uintptr_t TEB_TLS_OFFSET = 0x58;
    constexpr uintptr_t RNG_TLS_OFFSET = 0x178;
    constexpr int FRAME_SLOT_CALL = 1;
    constexpr int HOVERED_GET_CALL = 1;
    constexpr int COMPONENT_UPDATE_SLOT = 10;
    constexpr char ABILITY_TOOLTIP_RTTI[] = ".?AVAbilityTooltip@glaiel@@";
    constexpr uintptr_t COMPONENT_ENTITY_OFFSET = 0x18;
    constexpr uintptr_t SCENE_TYPE_LISTS_OFFSET = 0x18;
    constexpr uintptr_t TYPE_LIST_SIZE = 0x10;
    constexpr uintptr_t TYPE_LIST_COUNT_OFFSET = 0x4;
    constexpr uintptr_t TYPE_LIST_DATA_OFFSET = 0x8;
    constexpr uintptr_t GON_TYPE_OFFSET = 0xa8;
    constexpr uintptr_t GON_TEXT_OFFSET = 0x68;
    constexpr int GON_TYPE_STRING = 1;
    constexpr int GON_TYPE_NUMBER = 2;
    constexpr int GON_TYPE_BOOL = 5;
    constexpr int GON_TYPE_OBJECT = 3;
    constexpr int GON_TYPE_ARRAY = 4;
    constexpr uintptr_t GON_CHILDREN_BEGIN_OFFSET = 0x38;
    constexpr uintptr_t GON_CHILDREN_END_OFFSET = 0x40;
    constexpr uintptr_t GON_KEY_OFFSET = 0x88;
    constexpr uintptr_t GON_SIZE = 0xb0;
    constexpr uintptr_t TOOLTIP_INFO_FRAMES_OFFSET = 0x50;
    constexpr uintptr_t TOOLTIP_INFO_DELAY_OFFSET = 0xe8;
    constexpr size_t MSVC_STRING_INLINE_CAPACITY = 15;
    constexpr size_t MSVC_WIDE_INLINE_CAPACITY = 7;
    constexpr int FIELD_SLOT_CALL = 9;
    constexpr int SHOW_CALL = 35;
    constexpr int SHOW_SUB_CALL = 1;
    constexpr uintptr_t TOOLTIP_INFO_CLIP_OFFSET = 0x20;
    constexpr uintptr_t TOOLTIP_INFO_FIELDS_OFFSET = 0x40;
    constexpr char PORTRAIT_ANCHOR[] = "ChampionPortrait";
    constexpr char CHARACTER_INIT_ANCHOR[] = "void __cdecl glaiel::Character::init(class std::basic_string<char,struct std::char_traits<char>,class std::allocator<char> >,bool,bool)";
    constexpr char ADD_CHILD_ANCHOR[] = "void __cdecl glaiel::swf::DisplayObjectContainer::addChild(class glaiel::swf::DisplayObject *,bool)";
    constexpr int SYMBOL_CREATE_CALL = 1;
    constexpr int INIT_SLOT = 3;
    constexpr uintptr_t GON_INT_OFFSET = 0x50;
    constexpr uintptr_t GON_BOOL_OFFSET = 0x60;
    constexpr uintptr_t INFO_CALLBACK_STORAGE_OFFSET = 0x60;
    constexpr uintptr_t INFO_CALLBACK_OFFSET = 0x98;
    constexpr uintptr_t RENDERER_ROOT_OFFSET = 0x80;
    constexpr uintptr_t DISPLAY_FLAGS_OFFSET = 0x8;
    constexpr uintptr_t DISPLAY_PLAY_FLAGS_OFFSET = 0x9;
    constexpr uintptr_t DISPLAY_MATRIX_OFFSET = 0x60;
    constexpr uintptr_t CONTAINER_CAPACITY_OFFSET = 0xa8;
    constexpr uintptr_t CONTAINER_COUNT_OFFSET = 0xac;
    constexpr uintptr_t CONTAINER_CHILDREN_OFFSET = 0xb0;
    constexpr uint32_t CONTAINER_INLINE_CAPACITY = 4;
    constexpr uint8_t IS_MATRIX_LOCKED_BIT = 0x04;
    constexpr uint8_t IS_VISIBLE_BIT = 0x20;
    constexpr uint8_t IS_PLAYING_BIT = 0x02;
    constexpr double SOUND_VOLUME = 1.0;
    constexpr double SOUND_PITCH = 1.0;
    constexpr double SOUND_DELAY = 0.0;

    enum CursedCall
    {
        STRING_BUILD,
        LOCALIZE,
        JOIN,
        WIDE_MOVE,
        WIDE_DESTROY,
        STRING_DESTROY = 6
    };

    using StringBuild = void (*)(MsvcString* string, const char* text);
    using WideBuild = void (*)(MsvcString* wide, const wchar_t* text, size_t length);
    using Localize = void (*)(uintptr_t strings, MsvcString* out, const MsvcString* key);
    using Join = void (*)(MsvcString* out, MsvcString* first, MsvcString* second, MsvcString* separator);
    using Move = void (*)(MsvcString* target, MsvcString* source);
    using GonLoad = uintptr_t (*)(uintptr_t manager, MsvcString* path, bool isUnused, bool isCached);
    using Destroy = void (*)(MsvcString* string);
    using AudioGet = uintptr_t (*)(uintptr_t component);
    using SoundPlay = void (*)(uintptr_t audio, MsvcString* name, double volume, double pitch, double delay, bool isLooped);
    using InfoBuild = void (*)(uint8_t* info);
    using FieldSlot = MsvcString* (*)(uint8_t* fields, const MsvcString* name);
    using Show = void (*)(uintptr_t tooltip, MsvcString* id, uint8_t* info);
    using Free = void (*)(void* memory);
    using FrameSlot = int* (*)(uint8_t* frames, const MsvcString* name);
    using GonIndex = uintptr_t (*)(uintptr_t gon, const MsvcString* key);
    using ButtonsGet = uintptr_t (*)(uintptr_t entity);
    using HoveredGet = uintptr_t (*)(uintptr_t buttons, bool isAnyState, bool isUnused);
    using EntityCreate = uintptr_t (*)(uintptr_t scene);
    using CursorModeSet = void (*)(MsvcString* mode, int priority);
    using TextSet = void (*)(uintptr_t textBox, MsvcString* wide, bool isForced, bool isMarkup);
    using ChildBounds = bool (*)(uintptr_t renderer, MsvcString* child, uintptr_t camera);
    using RendererAdd = uintptr_t (*)(uintptr_t scene, uintptr_t entity, const char* symbol);
    using SymbolCreate = uintptr_t (*)(void* unused, MsvcString* symbol);
    using AddChild = void (*)(uintptr_t parent, uintptr_t child, bool isOwned);
    using Method = void (*)(uintptr_t object);

    // The callable half of an MSVC std::function<void(Renderer*, ToolTipInfo*)>, filling the inline storage of the tooltip
    // info, with the caller's data kept inline so every copy the game makes carries it.
    struct Callback
    {
        const void* const* vtable;
        TooltipRun run;
        char data[TOOLTIP_CALLBACK_DATA_SIZE];
    };

    static_assert(sizeof(Callback) == INFO_CALLBACK_OFFSET - INFO_CALLBACK_STORAGE_OFFSET);

    static StringBuild string_build_native;
    static StringBuild string_assign_native;
    static WideBuild wide_build_native;
    static Localize localize;
    static Join join;
    static Move move;
    static Destroy wide_destroy_native;
    static Destroy string_destroy_native;
    static AudioGet audio_get;
    static SoundPlay sound_play_native;
    static InfoBuild info_build;
    static FieldSlot field_slot;
    static Show show;
    static Show show_sub;
    static Free free_native;
    static FrameSlot frame_slot;
    static GonIndex gon_index;
    static ButtonsGet buttons_get;
    static HoveredGet hovered_get;
    static EntityCreate entity_create_native;
    static ChildBounds child_bounds;
    static TextSet text_set_native;
    static CursorModeSet cursor_mode_set;
    static RendererAdd renderer_add_native;
    static SymbolCreate symbol_create;
    static AddChild add_child;
    static uintptr_t* databaseHolder;
    static GonLoad gon_load;
    static uintptr_t resourceManager;
    static uintptr_t* tooltipGlobal;
    static uintptr_t strings;
    static uintptr_t* director;

    void load()
    {
        auto cursed = image.reference_find(CURSED_ANCHOR);
        auto sound = image.reference_find(SOUND_ANCHOR);
        auto tooltip = image.reference_find_in(TOOLTIP_ANCHOR, image.vtable_slot_get(".?AVMapScreen@glaiel@@", 10));
        auto directorInit = image.function_find(DIRECTOR_INIT_ANCHOR);
        auto tooltipInit = image.function_find(TOOLTIP_INIT_ANCHOR);
        auto subTooltip = image.reference_find(SUB_TOOLTIP_ANCHOR);
        auto keywordTooltip = image.function_find(KEYWORD_TOOLTIP_ANCHOR);
        auto status = keywordTooltip ? image.reference_find_in(STATUS_ANCHOR, (void*)keywordTooltip) : 0;
        auto banner = image.reference_find(BANNER_ANCHOR);

        wide_build_native = cursed ? (WideBuild)image.call_find(cursed, CallSide::BEFORE) : nullptr;
        string_build_native = cursed ? (StringBuild)image.call_find(cursed, CallSide::AFTER, STRING_BUILD) : nullptr;
        localize = cursed ? (Localize)image.call_find(cursed, CallSide::AFTER, LOCALIZE) : nullptr;
        join = cursed ? (Join)image.call_find(cursed, CallSide::AFTER, JOIN) : nullptr;
        move = cursed ? (Move)image.call_find(cursed, CallSide::AFTER, WIDE_MOVE) : nullptr;
        wide_destroy_native = cursed ? (Destroy)image.call_find(cursed, CallSide::AFTER, WIDE_DESTROY) : nullptr;
        string_destroy_native = cursed ? (Destroy)image.call_find(cursed, CallSide::AFTER, STRING_DESTROY) : nullptr;
        strings = cursed ? image.lea_rcx_find(cursed) : 0;
        string_assign_native = tooltip ? (StringBuild)image.call_find(tooltip, CallSide::AFTER) : nullptr;
        audio_get = sound ? (AudioGet)image.call_find(sound, CallSide::BEFORE) : nullptr;
        sound_play_native = sound ? (SoundPlay)image.call_find(sound, CallSide::AFTER) : nullptr;
        director = directorInit ? (uintptr_t*)image.global_store_find(directorInit) : nullptr;
        info_build = tooltip ? (InfoBuild)image.call_find(tooltip, CallSide::BEFORE) : nullptr;
        field_slot = tooltip ? (FieldSlot)image.call_find(tooltip, CallSide::AFTER, FIELD_SLOT_CALL) : nullptr;
        show = tooltip ? (Show)image.call_find(tooltip, CallSide::AFTER, SHOW_CALL) : nullptr;
        show_sub = subTooltip ? (Show)image.call_find(subTooltip, CallSide::AFTER, SHOW_SUB_CALL) : nullptr;
        tooltipGlobal = tooltipInit ? (uintptr_t*)image.global_store_find(tooltipInit) : nullptr;
        auto abilityTooltip = (uintptr_t)image.vtable_slot_get(ABILITY_TOOLTIP_RTTI, COMPONENT_UPDATE_SLOT);
        buttons_get = abilityTooltip ? (ButtonsGet)image.call_find(abilityTooltip, CallSide::AFTER) : nullptr;
        hovered_get = abilityTooltip ? (HoveredGet)image.call_find(abilityTooltip, CallSide::AFTER, HOVERED_GET_CALL) : nullptr;
        gon_index = cursed ? (GonIndex)image.call_find(image.function_find_containing(cursed), CallSide::AFTER) : nullptr;
        frame_slot = status ? (FrameSlot)image.call_find(status, CallSide::AFTER, FRAME_SLOT_CALL) : nullptr;
        child_bounds = (ChildBounds)image.function_find(CHILD_BOUNDS_ANCHOR);
        auto pointRequest = image.immediate_find_in(CURSOR_POINT_MODE, image.vtable_slot_get(CURSOR_ANCHOR_RTTI, COMPONENT_UPDATE_SLOT));
        cursor_mode_set = pointRequest ? (CursorModeSet)image.call_find(pointRequest, CallSide::AFTER) : nullptr;
        auto countdown = image.reference_find(TEXT_SET_ANCHOR);
        text_set_native = countdown ? (TextSet)image.call_find(countdown, CallSide::AFTER, TEXT_SET_CALL) : nullptr;
        entity_create_native = banner ? (EntityCreate)image.call_find(banner, CallSide::BEFORE) : nullptr;
        renderer_add_native = banner ? (RendererAdd)image.call_find(banner, CallSide::AFTER) : nullptr;
        free_native = string_destroy_native ? (Free)image.call_find((uintptr_t)string_destroy_native, CallSide::AFTER) : nullptr;
        auto portrait = image.reference_find_in(PORTRAIT_ANCHOR, (void*)image.function_find(PORTRAIT_ANCHOR));
        auto characterInit = image.function_find(CHARACTER_INIT_ANCHOR);
        symbol_create = portrait ? (SymbolCreate)image.call_find(portrait, CallSide::AFTER, SYMBOL_CREATE_CALL) : nullptr;
        add_child = (AddChild)image.function_find(ADD_CHILD_ANCHOR);
        databaseHolder = characterInit ? (uintptr_t*)image.lea_rcx_find(characterInit) : nullptr;
        auto gonLoad = image.reference_find_in(GON_LOAD_ANCHOR, (void*)image.function_find(GON_LOAD_ANCHOR, LEVEL_INIT_ANCHOR));
        gon_load = gonLoad ? (GonLoad)image.call_find(gonLoad, CallSide::AFTER) : nullptr;
        resourceManager = gonLoad ? image.lea_rcx_find(gonLoad) : 0;

        logger.write("game: strings %p, localize %p, assign %p, sound %p, director %p, show %p, show_sub %p, free %p", (void*)strings,
            (void*)localize, (void*)string_assign_native, (void*)sound_play_native, (void*)director, (void*)show, (void*)show_sub,
            (void*)free_native);
        logger.write("game: symbol %p, add child %p, database %p, gon load %p", (void*)symbol_create, (void*)add_child, (void*)databaseHolder,
            (void*)gon_load);
    }

    bool is_loaded()
    {
        return strings && localize && join && move && wide_build_native && string_build_native && string_assign_native
            && wide_destroy_native && string_destroy_native && gon_index;
    }

    const char* text_get(const MsvcString& string)
    {
        return string.capacity > MSVC_STRING_INLINE_CAPACITY ? string.heapText : string.inlineText;
    }

    void string_build(MsvcString& string, const char* text)
    {
        string = {};
        string_build_native(&string, text);
    }

    void string_assign(MsvcString& string, const char* text)
    {
        string_assign_native(&string, text);
    }

    void string_destroy(MsvcString& string)
    {
        string_destroy_native(&string);
    }

    void wide_build(MsvcString& wide, const wchar_t* text)
    {
        wide = {};
        wide_build_native(&wide, text, wcslen(text));
    }

    void wide_localize(MsvcString& wide, const char* key)
    {
        MsvcString keyString;
        string_build(keyString, key);
        wide = {};
        localize(strings, &wide, &keyString);
        string_destroy(keyString);
    }

    void wide_join(MsvcString& out, MsvcString& first, MsvcString& second, MsvcString& separator)
    {
        out = {};
        join(&out, &first, &second, &separator);
    }

    void wide_move(MsvcString& target, MsvcString& source)
    {
        move(&target, &source);
    }

    void wide_destroy(MsvcString& wide)
    {
        wide_destroy_native(&wide);
    }

    // Plays a named sound through the audio source on a component's entity. The name is built on the game's heap, since
    // the callee destroys it.
    void sound_play(uintptr_t component, const char* name)
    {
        if (!audio_get || !sound_play_native || !component) return;

        MsvcString nameString;
        string_build(nameString, name);
        sound_play_native(audio_get(component), &nameString, SOUND_VOLUME, SOUND_PITCH, SOUND_DELAY, false);
    }

    uintptr_t gon_child(uintptr_t gon, const char* key)
    {
        MsvcString keyString;
        string_build(keyString, key);
        auto child = gon_index(gon, &keyString);
        string_destroy(keyString);
        return child;
    }

    int gon_type(uintptr_t gon)
    {
        return *(int*)(gon + GON_TYPE_OFFSET);
    }

    // Number of children of a gon object or array, 0 for anything else.
    int gon_count(uintptr_t gon)
    {
        auto type = gon ? gon_type(gon) : 0;
        if (type != GON_TYPE_OBJECT && type != GON_TYPE_ARRAY) return 0;
        return (int)((*(uintptr_t*)(gon + GON_CHILDREN_END_OFFSET) - *(uintptr_t*)(gon + GON_CHILDREN_BEGIN_OFFSET)) / GON_SIZE);
    }

    uintptr_t gon_at(uintptr_t gon, int index)
    {
        return *(uintptr_t*)(gon + GON_CHILDREN_BEGIN_OFFSET) + index * GON_SIZE;
    }

    const char* gon_key(uintptr_t gon)
    {
        return text_get(*(MsvcString*)(gon + GON_KEY_OFFSET));
    }

    int gon_int(uintptr_t gon, int fallback)
    {
        return gon && gon_type(gon) == GON_TYPE_NUMBER ? *(int*)(gon + GON_INT_OFFSET) : fallback;
    }

    bool is_gon_true(uintptr_t gon)
    {
        return gon && gon_type(gon) == GON_TYPE_BOOL && *(uint8_t*)(gon + GON_BOOL_OFFSET);
    }

    // The source text of a string, number or bool gon value, or null for anything else.
    const char* gon_text(uintptr_t gon)
    {
        auto type = gon ? gon_type(gon) : 0;
        auto isText = type == GON_TYPE_STRING || type == GON_TYPE_NUMBER || type == GON_TYPE_BOOL;
        return isText ? text_get(*(MsvcString*)(gon + GON_TEXT_OFFSET)) : nullptr;
    }

    // Topmost button under the mouse in the component's scene. Disabled buttons count only when isAnyState is set.
    uintptr_t button_hovered_get(uintptr_t component, bool isAnyState)
    {
        if (!buttons_get || !hovered_get) return 0;

        auto buttons = buttons_get(*(uintptr_t*)(component + COMPONENT_ENTITY_OFFSET));
        return buttons ? hovered_get(buttons, isAnyState, false) : 0;
    }

    bool is_entity_ready()
    {
        return entity_create_native && renderer_add_native;
    }

    uintptr_t entity_create(uintptr_t scene)
    {
        return entity_create_native && scene ? entity_create_native(scene) : 0;
    }

    // Whether the mouse is over a named child of a renderer's clip, as the game's own hit tests see it.
    bool is_child_hovered(uintptr_t renderer, const char* child)
    {
        if (!child_bounds || !renderer) return false;

        MsvcString childString;
        string_build(childString, child);
        return child_bounds(renderer, &childString, 0);
    }

    // Shows the pointing hand cursor this frame, as the game does over a clickable button.
    void cursor_point()
    {
        if (!cursor_mode_set) return;

        MsvcString mode;
        string_build(mode, CURSOR_POINT_MODE);
        cursor_mode_set(&mode, CURSOR_PRIORITY);
    }

    // Puts localized text, markup included, into one of a clip's dynamic text boxes.
    void text_set(uintptr_t textBox, const char* key)
    {
        MsvcString wide;
        wide_localize(wide, key);
        text_set(textBox, wide);
        wide_destroy(wide);
    }

    void text_set(uintptr_t textBox, MsvcString& wide)
    {
        if (text_set_native && textBox) text_set_native(textBox, &wide, false, true);
    }

    // Adds a swf renderer showing a library symbol to an entity. Its root display object sits at +0x80.
    uintptr_t renderer_add(uintptr_t scene, uintptr_t entity, const char* symbol)
    {
        return renderer_add_native && entity ? renderer_add_native(scene, entity, symbol) : 0;
    }

    // The game's thread-local xoshiro256+ state that every gameplay roll draws from.
    uint8_t* rng_get()
    {
        auto tlsSlots = (uintptr_t*)__readgsqword(TEB_TLS_OFFSET);
        return (uint8_t*)(tlsSlots[0] + RNG_TLS_OFFSET);
    }

    ComponentList components_get(uintptr_t scene, uint64_t type)
    {
        auto lists = *(uintptr_t*)(scene + SCENE_TYPE_LISTS_OFFSET);
        if (!lists || type >= *(uint64_t*)(lists - sizeof(uint64_t))) return {};

        auto list = lists + type * TYPE_LIST_SIZE;
        return { *(uintptr_t**)(list + TYPE_LIST_DATA_OFFSET), *(uint32_t*)(list + TYPE_LIST_COUNT_OFFSET) };
    }

    uintptr_t director_get()
    {
        return director ? *director : 0;
    }

    const wchar_t* wide_text_get(const MsvcString& wide)
    {
        return wide.capacity > MSVC_WIDE_INLINE_CAPACITY ? wide.heapWide : wide.inlineWide;
    }

    void memory_free(void* memory)
    {
        if (memory && free_native) free_native(memory);
    }

    // The tooltip singleton is valid only while its handle id still matches the one published beside it.
    bool is_tooltip_ready()
    {
        if (!tooltipGlobal || !info_build || !field_slot || !frame_slot || !show || !show_sub) return false;

        auto tooltip = *tooltipGlobal;
        return tooltip && *(uint64_t*)(tooltip - sizeof(uint64_t)) == tooltipGlobal[1];
    }

    void tooltip_build(uint8_t* info, const char* clip)
    {
        info_build(info);
        string_assign(*(MsvcString*)(info + TOOLTIP_INFO_CLIP_OFFSET), clip);
    }

    // Moves the text into the named text field of the tooltip clip. The text is left empty.
    void tooltip_field_set(uint8_t* info, const char* field, MsvcString& text)
    {
        MsvcString name;
        string_build(name, field);
        wide_move(*field_slot(info + TOOLTIP_INFO_FIELDS_OFFSET, &name), text);
        string_destroy(name);
    }

    void tooltip_field_localize(uint8_t* info, const char* field, const char* key)
    {
        MsvcString text;
        wide_localize(text, key);
        tooltip_field_set(info, field, text);
        wide_destroy(text);
    }

    void tooltip_field_clear(uint8_t* info, const char* field)
    {
        MsvcString text;
        wide_build(text, L"");
        tooltip_field_set(info, field, text);
        wide_destroy(text);
    }

    // Sends a child clip of the tooltip to a frame, e.g. the status icon of a gray keyword tooltip.
    void tooltip_frame_set(uint8_t* info, const char* child, int frame)
    {
        MsvcString name;
        string_build(name, child);
        *frame_slot(info + TOOLTIP_INFO_FRAMES_OFFSET, &name) = frame;
        string_destroy(name);
    }

    // Seconds of hover before the tooltip appears. The game's gray side tooltips use half a second.
    void tooltip_delay_set(uint8_t* info, double seconds)
    {
        *(double*)(info + TOOLTIP_INFO_DELAY_OFFSET) = seconds;
    }

    // Shows the tooltip this tick. The game's tooltip is immediate mode and fades once calls stop.
    // A sub tooltip attaches to the main tooltip shown earlier this tick. Both the id and the info are consumed.
    void tooltip_show(const char* id, uint8_t* info, TooltipLevel level)
    {
        MsvcString idString;
        string_build(idString, id);
        (level == TooltipLevel::MAIN ? show : show_sub)(*tooltipGlobal, &idString, info);
    }

    static void* callback_copy(Callback* callback, void* where)
    {
        *(Callback*)where = *callback;
        return where;
    }

    static void callback_call(Callback* callback, uintptr_t* renderer, uint8_t**)
    {
        callback->run(*renderer, callback->data);
    }

    static const void* callback_type(Callback*)
    {
        return nullptr;
    }

    static void callback_delete(Callback*, bool)
    {
    }

    static const void* callback_get(Callback* callback)
    {
        return callback;
    }

    static const void* const CALLBACK_VTABLE[] = { (void*)callback_copy, (void*)callback_copy, (void*)callback_call, (void*)callback_type,
        (void*)callback_delete, (void*)callback_get };

    // Has run called with the tooltip's renderer once its clip exists. The data is copied, cut to fit.
    void tooltip_callback_set(uint8_t* info, TooltipRun run, const char* data)
    {
        auto callback = (Callback*)(info + INFO_CALLBACK_STORAGE_OFFSET);
        *callback = { .vtable = CALLBACK_VTABLE, .run = run };
        snprintf(callback->data, sizeof(callback->data), "%s", data ? data : "");
        *(Callback**)(info + INFO_CALLBACK_OFFSET) = callback;
    }

    uintptr_t tooltip_root_get(uintptr_t renderer)
    {
        return renderer ? *(uintptr_t*)(renderer + RENDERER_ROOT_OFFSET) : 0;
    }

    bool is_display_ready()
    {
        return symbol_create && add_child;
    }

    // Instantiates a library symbol with its first frame built and its timeline stopped, or 0 when no swf has it.
    uintptr_t display_create(const char* symbol)
    {
        if (!symbol_create) return 0;

        MsvcString name;
        string_build(name, symbol);
        auto object = symbol_create(nullptr, &name);
        if (!object) return 0;

        ((Method)(*(void***)object)[INIT_SLOT])(object);
        *(uint8_t*)(object + DISPLAY_PLAY_FLAGS_OFFSET) &= ~IS_PLAYING_BIT;
        return object;
    }

    void display_hide(uintptr_t object)
    {
        if (object) *(uint8_t*)(object + DISPLAY_FLAGS_OFFSET) &= ~IS_VISIBLE_BIT;
    }

    void display_show(uintptr_t object)
    {
        if (object) *(uint8_t*)(object + DISPLAY_FLAGS_OFFSET) |= IS_VISIBLE_BIT;
    }

    bool is_visible(uintptr_t object)
    {
        return object && *(uint8_t*)(object + DISPLAY_FLAGS_OFFSET) & IS_VISIBLE_BIT;
    }

    uintptr_t* children_get(uintptr_t container)
    {
        auto isInline = *(uint32_t*)(container + CONTAINER_CAPACITY_OFFSET) <= CONTAINER_INLINE_CAPACITY;
        return isInline ? (uintptr_t*)(container + CONTAINER_CHILDREN_OFFSET) : *(uintptr_t**)(container + CONTAINER_CHILDREN_OFFSET);
    }

    // A container's child at a timeline depth, or 0.
    uintptr_t child_get(uintptr_t container, uint32_t depth)
    {
        return container && depth < *(uint32_t*)(container + CONTAINER_COUNT_OFFSET) ? children_get(container)[depth] : 0;
    }

    // Adds a child on top, owned by the parent from then on.
    void child_add(uintptr_t parent, uintptr_t child)
    {
        if (add_child && parent && child) add_child(parent, child, true);
    }

    Matrix matrix_get(uintptr_t object)
    {
        return *(Matrix*)(object + DISPLAY_MATRIX_OFFSET);
    }

    // Sets the transform and unlocks it, so the timeline no longer overrides it.
    void matrix_set(uintptr_t object, const Matrix& matrix)
    {
        *(Matrix*)(object + DISPLAY_MATRIX_OFFSET) = matrix;
        *(uint8_t*)(object + DISPLAY_FLAGS_OFFSET) &= ~IS_MATRIX_LOCKED_BIT;
    }

    // The game's data database: item, character and keyword gons.
    uintptr_t database_get()
    {
        return databaseHolder ? *databaseHolder : 0;
    }

    bool is_gon_file_ready()
    {
        return gon_load && resourceManager;
    }

    // A data file's root gon object through the game's cached resource loader, which also applies mod overrides.
    uintptr_t gon_file_load(const char* path)
    {
        if (!is_gon_file_ready()) return 0;

        MsvcString pathString;
        string_build(pathString, path);
        auto resource = gon_load(resourceManager, &pathString, false, true);
        return resource ? resource + GON_RESOURCE_ROOT_OFFSET : 0;
    }
}
