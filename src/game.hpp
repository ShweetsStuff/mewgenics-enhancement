#pragma once

#include <cstddef>
#include <cstdint>

// MSVC std::string / std::wstring layout: inline buffer or heap pointer, then size and capacity.
struct MsvcString
{
    union
    {
        char inlineText[16];
        wchar_t inlineWide[8];
        char* heapText;
        wchar_t* heapWide;
    };
    size_t size;
    size_t capacity;
};

// One entry of the list glaiel::ShowSecondaryKeywordTooltips reads: a keyword with its stack count, a passive or an ability.
struct KeywordEntry
{
    MsvcString key;
    int stacks;
    bool isAbility;
    bool isPassive;
};

// A display object's 2D transform, as the swf runtime stores it.
struct Matrix
{
    float scaleX;
    float scaleY;
    float skewX;
    float skewY;
    float x;
    float y;
};

// A scene's components of one type: every component whose class chain holds that type.
struct ComponentList
{
    uintptr_t* components;
    uint32_t count;
};

// Runs once a tooltip's clip exists, with its renderer and the data handed to game::tooltip_callback_set.
using TooltipRun = void (*)(uintptr_t renderer, const char* data);

enum class TooltipLevel
{
    MAIN,
    SUB
};

// The game's own string, localization, sound and tooltip helpers. Strings they build live on the game's heap, so the mod
// never allocates or frees game memory itself. Text from a key comes back localized as a wide string.
namespace game
{
    constexpr size_t TOOLTIP_INFO_SIZE = 0x110;
    constexpr size_t RNG_SIZE = 32;
    constexpr size_t TOOLTIP_CALLBACK_DATA_SIZE = 40;

    void load();
    bool is_loaded();
    const char* text_get(const MsvcString& string);
    void string_build(MsvcString& string, const char* text);
    void string_assign(MsvcString& string, const char* text);
    void string_destroy(MsvcString& string);
    void wide_build(MsvcString& wide, const wchar_t* text);
    void wide_localize(MsvcString& wide, const char* key);
    void wide_join(MsvcString& out, MsvcString& first, MsvcString& second, MsvcString& separator);
    void wide_move(MsvcString& target, MsvcString& source);
    void wide_destroy(MsvcString& wide);
    const wchar_t* wide_text_get(const MsvcString& wide);
    void memory_free(void* memory);
    void sound_play(uintptr_t component, const char* name);
    bool is_tooltip_ready();
    void tooltip_build(uint8_t* info, const char* clip);
    void tooltip_field_set(uint8_t* info, const char* field, MsvcString& text);
    void tooltip_field_localize(uint8_t* info, const char* field, const char* key);
    void tooltip_field_clear(uint8_t* info, const char* field);
    void tooltip_frame_set(uint8_t* info, const char* child, int frame);
    void tooltip_delay_set(uint8_t* info, double seconds);
    void tooltip_show(const char* id, uint8_t* info, TooltipLevel level);
    void tooltip_callback_set(uint8_t* info, TooltipRun run, const char* data);
    uintptr_t tooltip_root_get(uintptr_t renderer);
    bool is_display_ready();
    uintptr_t display_create(const char* symbol);
    void display_hide(uintptr_t object);
    void display_show(uintptr_t object);
    bool is_visible(uintptr_t object);
    uintptr_t* children_get(uintptr_t container);
    uintptr_t child_get(uintptr_t container, uint32_t depth);
    void child_add(uintptr_t parent, uintptr_t child);
    Matrix matrix_get(uintptr_t object);
    void matrix_set(uintptr_t object, const Matrix& matrix);
    uintptr_t database_get();
    uintptr_t director_get();
    bool is_gon_file_ready();
    uintptr_t gon_file_load(const char* path);
    uintptr_t gon_child(uintptr_t gon, const char* key);
    int gon_type(uintptr_t gon);
    const char* gon_text(uintptr_t gon);
    int gon_count(uintptr_t gon);
    uintptr_t gon_at(uintptr_t gon, int index);
    const char* gon_key(uintptr_t gon);
    int gon_int(uintptr_t gon, int fallback);
    bool is_gon_true(uintptr_t gon);
    uintptr_t button_hovered_get(uintptr_t component, bool isAnyState);
    bool is_entity_ready();
    uintptr_t entity_create(uintptr_t scene);
    bool is_child_hovered(uintptr_t renderer, const char* child);
    void cursor_point();
    void text_set(uintptr_t textBox, const char* key);
    void text_set(uintptr_t textBox, MsvcString& wide);
    uintptr_t renderer_add(uintptr_t scene, uintptr_t entity, const char* symbol);
    uint8_t* rng_get();
    ComponentList components_get(uintptr_t scene, uint64_t type);
}
