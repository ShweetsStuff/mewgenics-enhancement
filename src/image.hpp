#pragma once

#include <cstddef>
#include <cstdint>

enum class CallSide
{
    BEFORE,
    AFTER
};

// Locates game functions and data by stable anchors (strings, RTTI) instead of hard-coded offsets.
class Image
{
public:
    void load();

    uintptr_t string_find(const char* text);
    uintptr_t function_find(const char* anchorText, const char* callerAnchorText = nullptr);
    uintptr_t function_find_immediate(const char* immediateText, const char* callerAnchorText);
    uintptr_t function_find_code(const char* codeText);
    uintptr_t immediate_find_in(const char* immediateText, void* function);
    uintptr_t function_find_calling(const char* anchorText, uintptr_t callee);
    uintptr_t function_find_containing(uintptr_t address);
    uintptr_t vtable_find(const char* rttiName);
    void* vtable_slot_get(const char* rttiName, int slot);
    uintptr_t global_find(uintptr_t function, uint32_t fieldOffset);
    uintptr_t reference_find(const char* anchorText);
    uintptr_t reference_find_in(const char* anchorText, void* function);
    uintptr_t global_store_find(uintptr_t function);
    uintptr_t call_find(uintptr_t at, CallSide side, int index = 0);
    uintptr_t call_site_find(uintptr_t function, uintptr_t target);
    uintptr_t jump_find(uintptr_t from);
    uintptr_t lea_rcx_find(uintptr_t from);
    uintptr_t callee_common_find(uintptr_t function, const char* anchorText);
    const char* rtti_name_get(uintptr_t object);

private:
    struct Section
    {
        uintptr_t begin;
        uintptr_t end;
    };

    uintptr_t bytes_find(Section section, const char* text);
    Section function_bounds_get(uintptr_t address);
    size_t entry_index_find(uint32_t rva);
    uint32_t entry_root_get(uintptr_t entryAddress);
    bool is_called_by(uintptr_t function, uintptr_t caller);
    bool is_candidate_added(uintptr_t at, uintptr_t caller, uintptr_t& found);
    bool is_rip_reference(uintptr_t at, uintptr_t target);

    Section data;
    Section pdata;
    Section rdata;
    Section text;
    uintptr_t base;
};

extern Image image;
