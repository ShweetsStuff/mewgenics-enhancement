#include "image.hpp"

#include <cstring>
#include <windows.h>

Image image;

constexpr uint8_t CALL_OPCODE = 0xE8;
constexpr uint8_t MODRM_RIP_MASK = 0xC7;
constexpr uint8_t MODRM_RIP = 0x05;
constexpr int CALL_LENGTH = 5;
constexpr int RIP_OPERAND_LENGTH = 5;
constexpr int IMMEDIATE_LENGTH = 8;
constexpr int RTTI_LOCATOR_SIZE = 24;
constexpr int RTTI_NAME_OFFSET = 0x10;
constexpr uint8_t UNWIND_FLAG_CHAININFO = 0x4;
constexpr uint8_t MOV_LOAD_OPCODE = 0x8B;
constexpr uint8_t MOV_STORE_OPCODE = 0x89;
constexpr uint8_t CMP_BYTE_OPCODE = 0x38;
constexpr uint8_t CMP_BYTE_IMMEDIATE_OPCODE = 0x80;
constexpr uint8_t CMP_DWORD_OPCODE = 0x39;
constexpr uint8_t MODRM_MOD_DISP32 = 0x80;
constexpr uint8_t MODRM_MOD_MASK = 0xC0;
constexpr uint8_t MODRM_MOD_DISP8 = 0x40;
constexpr uint8_t REX_MASK = 0xF0;
constexpr uint8_t REX = 0x40;
constexpr int MOV_RIP_LENGTH = 7;
constexpr uint8_t LEA_RCX_REX = 0x48;
constexpr uint8_t LEA_OPCODE = 0x8D;
constexpr uint8_t LEA_RCX_RIP_MODRM = 0x0D;

// Caches section bounds of the game executable.
void Image::load()
{
    base = (uintptr_t)GetModuleHandleW(nullptr);
    auto dos = (IMAGE_DOS_HEADER*)base;
    auto nt = (IMAGE_NT_HEADERS64*)(base + dos->e_lfanew);
    auto section = IMAGE_FIRST_SECTION(nt);

    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++)
    {
        Section bounds = { base + section->VirtualAddress, base + section->VirtualAddress + section->Misc.VirtualSize };
        if (!strncmp((char*)section->Name, ".text", IMAGE_SIZEOF_SHORT_NAME)) text = bounds;
        if (!strncmp((char*)section->Name, ".rdata", IMAGE_SIZEOF_SHORT_NAME)) rdata = bounds;
        if (!strncmp((char*)section->Name, ".data", IMAGE_SIZEOF_SHORT_NAME)) data = bounds;
        if (!strncmp((char*)section->Name, ".pdata", IMAGE_SIZEOF_SHORT_NAME)) pdata = bounds;
    }
}

// Finds an exact, NUL-terminated string in a section.
uintptr_t Image::bytes_find(Section section, const char* textToFind)
{
    auto length = strlen(textToFind) + 1;

    for (auto at = section.begin + 1; at + length <= section.end; at++)
        if (*(char*)(at - 1) == 0 && !memcmp((void*)at, textToFind, length)) return at;

    return 0;
}

uintptr_t Image::string_find(const char* textToFind)
{
    return bytes_find(rdata, textToFind);
}

// Index of the .pdata entry holding an rva, or the entry count when none does.
size_t Image::entry_index_find(uint32_t rva)
{
    auto entries = (RUNTIME_FUNCTION*)pdata.begin;
    auto count = (pdata.end - pdata.begin) / sizeof(RUNTIME_FUNCTION);
    size_t low = 0;
    size_t high = count;

    while (low < high)
    {
        auto middle = (low + high) / 2;
        if (entries[middle].EndAddress <= rva) low = middle + 1;
        else high = middle;
    }

    return low < count && entries[low].BeginAddress <= rva ? low : count;
}

// Start rva of the primary entry a .pdata entry chains back to.
uint32_t Image::entry_root_get(uintptr_t entryAddress)
{
    auto entry = (RUNTIME_FUNCTION*)entryAddress;
    for (;;)
    {
        auto unwind = (uint8_t*)(base + entry->UnwindData);
        if (!((unwind[0] >> 3) & UNWIND_FLAG_CHAININFO)) return entry->BeginAddress;

        auto codeSlots = (unwind[2] + 1) & ~1;
        entry = (RUNTIME_FUNCTION*)(unwind + 4 + codeSlots * 2);
    }
}

// Resolves the function holding an address, from its primary .pdata entry through every contiguous chunk chained back
// to it. The compiler often splits a body off a tiny prologue chunk.
Image::Section Image::function_bounds_get(uintptr_t address)
{
    auto entries = (RUNTIME_FUNCTION*)pdata.begin;
    auto count = (pdata.end - pdata.begin) / sizeof(RUNTIME_FUNCTION);
    auto index = entry_index_find((uint32_t)(address - base));
    if (index == count) return {};

    auto begin = entry_root_get((uintptr_t)&entries[index]);
    auto last = entry_index_find(begin);
    while (last + 1 < count && entries[last + 1].BeginAddress == entries[last].EndAddress
        && entry_root_get((uintptr_t)&entries[last + 1]) == begin)
        last++;

    return { base + begin, base + entries[last].EndAddress };
}

uintptr_t Image::function_find_containing(uintptr_t address)
{
    return function_bounds_get(address).begin;
}

// Checks for a direct "call rel32" from the caller's body to the function.
bool Image::is_called_by(uintptr_t function, uintptr_t caller)
{
    auto bounds = function_bounds_get(caller);

    for (auto at = bounds.begin; at + CALL_LENGTH <= bounds.end; at++)
        if (*(uint8_t*)at == CALL_OPCODE && at + CALL_LENGTH + *(int32_t*)(at + 1) == function) return true;

    return false;
}

// An instruction operand at "at" is a RIP-relative disp32 that ends the instruction and resolves to target.
bool Image::is_rip_reference(uintptr_t at, uintptr_t target)
{
    return (*(uint8_t*)at & MODRM_RIP_MASK) == MODRM_RIP && at + RIP_OPERAND_LENGTH + *(int32_t*)(at + 1) == target;
}

// Finds the single instruction referencing an anchor string.
uintptr_t Image::reference_find(const char* anchorText)
{
    auto target = string_find(anchorText);
    uintptr_t found = 0;
    if (!target) return 0;

    for (auto at = text.begin; at + RIP_OPERAND_LENGTH <= text.end; at++)
    {
        if (!is_rip_reference(at, target)) continue;
        if (found) return 0;

        found = at;
    }

    return found;
}

// Finds the target of the Nth "call rel32" before (counting back from the nearest) or after an address, within its function.
uintptr_t Image::call_find(uintptr_t at, CallSide side, int index)
{
    constexpr int CALLS_BEFORE_MAX = 16;
    auto bounds = function_bounds_get(at);
    uintptr_t before[CALLS_BEFORE_MAX] = {};
    int beforeCount = 0;

    for (auto call = bounds.begin; call + CALL_LENGTH <= bounds.end; call++)
    {
        if (*(uint8_t*)call != CALL_OPCODE) continue;

        auto target = call + CALL_LENGTH + *(int32_t*)(call + 1);
        auto isValid = target >= text.begin && target < text.end;
        if (!isValid) continue;

        if (side == CallSide::BEFORE && call < at) before[beforeCount++ % CALLS_BEFORE_MAX] = target;
        if (side == CallSide::AFTER && call > at && index-- == 0) return target;
    }

    auto isInRange = side == CallSide::BEFORE && index < beforeCount && index < CALLS_BEFORE_MAX;
    return isInRange ? before[(beforeCount - 1 - index) % CALLS_BEFORE_MAX] : 0;
}

// Finds where a function directly calls a target.
uintptr_t Image::call_site_find(uintptr_t function, uintptr_t target)
{
    auto bounds = function_bounds_get(function);

    for (auto call = bounds.begin; call + CALL_LENGTH <= bounds.end; call++)
        if (*(uint8_t*)call == CALL_OPCODE && call + CALL_LENGTH + *(int32_t*)(call + 1) == target) return call;

    return 0;
}

// The target of the first near jump after an address, inside its function. A tail call ends a function this way.
uintptr_t Image::jump_find(uintptr_t from)
{
    constexpr uint8_t JUMP_OPCODE = 0xe9;
    auto bounds = function_bounds_get(from);

    for (auto jump = from + 1; jump + CALL_LENGTH <= bounds.end; jump++)
        if (*(uint8_t*)jump == JUMP_OPCODE) return jump + CALL_LENGTH + *(int32_t*)(jump + 1);

    return 0;
}

// Finds the one function that a function calls and that some function referencing the anchor string also calls.
uintptr_t Image::callee_common_find(uintptr_t function, const char* anchorText)
{
    constexpr int USERS_MAX = 8;
    auto target = string_find(anchorText);
    uintptr_t users[USERS_MAX];
    int userCount = 0;
    if (!target) return 0;

    for (auto at = text.begin; userCount < USERS_MAX && at + RIP_OPERAND_LENGTH <= text.end; at++)
        if (is_rip_reference(at, target)) users[userCount++] = function_find_containing(at);

    auto bounds = function_bounds_get(function);
    uintptr_t found = 0;

    for (auto call = bounds.begin; call + CALL_LENGTH <= bounds.end; call++)
    {
        if (*(uint8_t*)call != CALL_OPCODE) continue;

        auto callee = call + CALL_LENGTH + *(int32_t*)(call + 1);
        if (callee == found || callee < text.begin || callee >= text.end) continue;

        auto isShared = false;
        for (int i = 0; i < userCount && !isShared; i++)
            isShared = is_called_by(callee, users[i]);

        if (!isShared) continue;
        if (found) return 0;

        found = callee;
    }

    return found;
}

// Adds the function holding an address as the match. Fails when a different function already matched.
bool Image::is_candidate_added(uintptr_t at, uintptr_t caller, uintptr_t& found)
{
    auto function = function_find_containing(at);
    if (!function || function == found || (caller && !is_called_by(function, caller))) return true;
    if (found) return false;

    found = function;
    return true;
}

// Finds the one function referencing an anchor string through any RIP-relative operand.
// When several do, the caller anchor picks the one called directly by that function.
uintptr_t Image::function_find(const char* anchorText, const char* callerAnchorText)
{
    auto target = string_find(anchorText);
    auto caller = callerAnchorText ? function_find(callerAnchorText) : 0;
    uintptr_t found = 0;
    if (!target || (callerAnchorText && !caller)) return 0;

    for (auto at = text.begin; at + RIP_OPERAND_LENGTH <= text.end; at++)
    {
        if (is_rip_reference(at, target) && !is_candidate_added(at, caller, found)) return 0;
    }

    return found;
}

// Finds the one function, called by the caller anchor, that builds a short string inline from 8-byte immediates.
uintptr_t Image::function_find_immediate(const char* immediateText, const char* callerAnchorText)
{
    auto caller = function_find(callerAnchorText);
    uintptr_t found = 0;
    if (!caller) return 0;

    for (auto at = text.begin; at + IMMEDIATE_LENGTH <= text.end; at++)
        if (!memcmp((void*)at, immediateText, IMMEDIATE_LENGTH) && !is_candidate_added(at, caller, found)) return 0;

    return found;
}

// Finds the one function holding an 8-byte code sequence.
uintptr_t Image::function_find_code(const char* codeText)
{
    uintptr_t found = 0;

    for (auto at = text.begin; at + IMMEDIATE_LENGTH <= text.end; at++)
        if (!memcmp((void*)at, codeText, IMMEDIATE_LENGTH) && !is_candidate_added(at, 0, found)) return 0;

    return found;
}

// Finds where a function builds a short string inline from its first 8 bytes as an immediate.
uintptr_t Image::immediate_find_in(const char* immediateText, void* function)
{
    auto bounds = function_bounds_get((uintptr_t)function);
    if (!function) return 0;

    for (auto at = bounds.begin; at + IMMEDIATE_LENGTH <= bounds.end; at++)
        if (!memcmp((void*)at, immediateText, IMMEDIATE_LENGTH)) return at;

    return 0;
}

// Finds a class vtable from its RTTI type name, which MSVC keeps in .data.
uintptr_t Image::vtable_find(const char* rttiName)
{
    auto name = bytes_find(data, rttiName);
    if (!name) return 0;

    auto typeRva = (DWORD)(name - RTTI_NAME_OFFSET - base);
    for (auto at = rdata.begin; at + RTTI_LOCATOR_SIZE <= rdata.end; at += sizeof(DWORD))
    {
        auto locator = (DWORD*)at;
        auto isPrimaryLocator = locator[0] == 1 && locator[1] == 0 && locator[3] == typeRva;
        if (!isPrimaryLocator) continue;

        for (auto slot = rdata.begin; slot + sizeof(uintptr_t) <= rdata.end; slot += sizeof(uintptr_t))
            if (*(uintptr_t*)slot == at) return slot + sizeof(uintptr_t);
    }

    return 0;
}

void* Image::vtable_slot_get(const char* rttiName, int slot)
{
    auto vtable = vtable_find(rttiName);
    return vtable ? ((void**)vtable)[slot] : nullptr;
}

// Finds a global pointer that a function loads with "mov reg, [rip+X]" and then compares a field of with "cmp [reg+field]".
uintptr_t Image::global_find(uintptr_t function, uint32_t fieldOffset)
{
    auto bounds = function_bounds_get(function);

    for (auto at = bounds.begin; at + MOV_RIP_LENGTH + 8 <= bounds.end; at++)
    {
        auto bytes = (uint8_t*)at;
        auto isRipLoad = (bytes[0] & REX_MASK) == REX && bytes[1] == MOV_LOAD_OPCODE && (bytes[2] & MODRM_RIP_MASK) == MODRM_RIP;
        if (!isRipLoad) continue;

        auto next = bytes + MOV_RIP_LENGTH;
        if ((next[0] & REX_MASK) == REX) next++;

        auto isCompare = next[0] == CMP_BYTE_OPCODE || next[0] == CMP_DWORD_OPCODE || next[0] == CMP_BYTE_IMMEDIATE_OPCODE;
        auto mod = next[1] & MODRM_MOD_MASK;
        auto isField = (mod == MODRM_MOD_DISP8 && next[2] == fieldOffset) || (mod == MODRM_MOD_DISP32 && *(uint32_t*)(next + 2) == fieldOffset);
        if (isCompare && isField) return at + MOV_RIP_LENGTH + *(int32_t*)(bytes + 3);
    }

    return 0;
}

// Finds the address loaded by the first "lea rcx, [rip+X]" after an address in its function, such as a global about to be called on.
uintptr_t Image::lea_rcx_find(uintptr_t from)
{
    auto end = function_bounds_get(from).end;

    for (auto at = from; at + MOV_RIP_LENGTH <= end; at++)
    {
        auto bytes = (uint8_t*)at;
        if (bytes[0] == LEA_RCX_REX && bytes[1] == LEA_OPCODE && bytes[2] == LEA_RCX_RIP_MODRM) return at + MOV_RIP_LENGTH + *(int32_t*)(bytes + 3);
    }

    return 0;
}

// Finds the first instruction referencing an anchor string inside one function.
uintptr_t Image::reference_find_in(const char* anchorText, void* function)
{
    auto target = string_find(anchorText);
    auto bounds = function_bounds_get((uintptr_t)function);
    if (!target || !function) return 0;

    for (auto at = bounds.begin; at + RIP_OPERAND_LENGTH <= bounds.end; at++)
        if (is_rip_reference(at, target)) return at;

    return 0;
}

// Finds the global a function first stores to with "mov [rip+X], reg", such as an init publishing its singleton.
uintptr_t Image::global_store_find(uintptr_t function)
{
    auto bounds = function_bounds_get(function);

    for (auto at = bounds.begin; at + MOV_RIP_LENGTH <= bounds.end; at++)
    {
        auto bytes = (uint8_t*)at;
        if ((bytes[0] & REX_MASK) == REX && bytes[1] == MOV_STORE_OPCODE && (bytes[2] & MODRM_RIP_MASK) == MODRM_RIP)
            return at + MOV_RIP_LENGTH + *(int32_t*)(bytes + 3);
    }

    return 0;
}

// Finds the one function that references an anchor string and directly calls a given function.
uintptr_t Image::function_find_calling(const char* anchorText, uintptr_t callee)
{
    auto target = string_find(anchorText);
    uintptr_t found = 0;
    if (!target || !callee) return 0;

    for (auto at = text.begin; at + RIP_OPERAND_LENGTH <= text.end; at++)
    {
        if (!is_rip_reference(at, target)) continue;

        auto function = function_find_containing(at);
        if (!function || function == found || !is_called_by(callee, function)) continue;
        if (found) return 0;

        found = function;
    }

    return found;
}

// The RTTI type name of a polymorphic object, read through its vtable's complete object locator.
const char* Image::rtti_name_get(uintptr_t object)
{
    auto locator = object ? (uint32_t*)(*(uintptr_t**)object)[-1] : nullptr;
    return locator ? (const char*)(base + locator[3] + RTTI_NAME_OFFSET) : "";
}
