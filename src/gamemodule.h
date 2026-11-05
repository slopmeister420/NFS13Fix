#pragma once
// the game's own image, from its pe header. LM_FindModule walks a module snapshot that fails at random while the
// game is still loading dlls, which silently disabled whatever looked the exe up at that moment
#include <cstring>
#include <windows.h>
#include <libmem/libmem.h>

inline bool FindGameModule(lm_module_t* m)
{
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    *m = {};
    m->base = base;
    m->size = nt->OptionalHeader.SizeOfImage;
    m->end = base + m->size;
    GetModuleFileNameA(nullptr, m->path, LM_PATH_MAX);
    const char* slash = strrchr(m->path, 0x5c);
    strcpy_s(m->name, slash ? slash + 1 : m->path);
    return true;
}
