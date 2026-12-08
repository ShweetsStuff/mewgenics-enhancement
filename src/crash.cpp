#include "crash.hpp"
#include "log.hpp"

#include <cstdint>

namespace crash
{
    constexpr int STACK_WORDS_SCANNED = 256;
    constexpr int CALLERS_LOGGED = 12;

    struct Module
    {
        uintptr_t begin;
        uintptr_t end;
        const char* name;
    };

    static Module modules[2];

    static Module module_get(HMODULE handle, const char* name)
    {
        auto base = (uintptr_t)handle;
        auto nt = (IMAGE_NT_HEADERS64*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
        return { base, base + nt->OptionalHeader.SizeOfImage, name };
    }

    static const Module* module_find(uintptr_t address)
    {
        for (auto& module : modules)
            if (address >= module.begin && address < module.end) return &module;

        return nullptr;
    }

    static void address_log(const char* label, uintptr_t address)
    {
        auto module = module_find(address);
        if (module) logger.write("crash: %s %s+0x%llx", label, module->name, (unsigned long long)(address - module->begin));
        else logger.write("crash: %s %p", label, (void*)address);
    }

    static bool is_fatal(DWORD code)
    {
        return code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_ILLEGAL_INSTRUCTION || code == EXCEPTION_STACK_OVERFLOW
            || code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_PRIV_INSTRUCTION;
    }

    static LONG CALLBACK fault_handle(EXCEPTION_POINTERS* info)
    {
        static bool isLogged;
        auto record = info->ExceptionRecord;
        if (isLogged || !is_fatal(record->ExceptionCode)) return EXCEPTION_CONTINUE_SEARCH;

        isLogged = true;
        logger.write("crash: code 0x%08lx, reading/writing %p", record->ExceptionCode, (void*)record->ExceptionInformation[1]);
        address_log("at", (uintptr_t)record->ExceptionAddress);

        auto stack = (uintptr_t*)info->ContextRecord->Rsp;
        auto callers = 0;
        for (int i = 0; i < STACK_WORDS_SCANNED && callers < CALLERS_LOGGED; i++)
        {
            if (!module_find(stack[i])) continue;

            address_log("caller?", stack[i]);
            callers++;
        }

        return EXCEPTION_CONTINUE_SEARCH;
    }

    void load(HMODULE mod)
    {
        modules[0] = module_get(GetModuleHandleW(nullptr), "game");
        modules[1] = module_get(mod, "mod");
        AddVectoredExceptionHandler(1, fault_handle);
    }
}
