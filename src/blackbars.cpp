// Photo mode, the crash camera and several menus frame the picture with black bars sized around a
// 16:9 box, which on an ultrawide screen covers both sides. The bars are skipped in photo mode and
// the crash camera when the screen is wider than 16:9; menus keep them.

#include "blackbars.h"
#include "gamemodule.h"
#include "log.h"

#include <libmem/libmem.h>
#include <windows.h>

#include <cstdint>
#include <cstring>

namespace blackbars {
namespace {

// bar draw: cmp byte [esi+3],0; je out; cmp byte [esp+0x13],0; je out; movss xmm5,[-5]
const char kBarsSig[] = "80 7E 03 00 0F 84 ?? ?? ?? ?? 80 7C 24 13 00 0F 84 ?? ?? ?? ?? F3 0F 10 2D";
// photo mode camera update, past its "is active" check: cmp byte [esi+0x1c4],0; je
const char kPhotoSig[] = "80 BE C4 01 00 00 00 0F 84 ?? ?? ?? ?? 8B 86 10 01 00 00 8B 40 34 83 F8 FF";
// the ui's per-frame update: mov ecx,[game]; push edi; call
const char kGameSig[] = "83 EC 08 53 56 8B F1 8B 0D ?? ?? ?? ?? 57 E8";

// [esi+0x38] and [esi+0x3c] are the screen's width and height in units of the 16:9 box
const float kWider = 1.02f;

uint8_t** g_game;            // ui state is [[g_game] + 4]
volatile uint8_t g_photo;    // bar draws left to skip since the photo camera last ran
void* g_draw;
void* g_skip;
void* g_photoBack;

__declspec(naked) void BarsStub()
{
    __asm {
        cmp byte ptr [esi + 3], 0
        je skip
        movss xmm5, dword ptr [esi + 0x3c]
        mulss xmm5, kWider
        comiss xmm5, dword ptr [esi + 0x38]
        jae draw
        cmp g_photo, 0
        je crash
        dec g_photo
        jmp skip
    crash:
        mov eax, g_game
        mov eax, [eax]
        test eax, eax
        jz draw
        mov eax, [eax + 4]
        test eax, eax
        jz draw
        cmp byte ptr [eax + 0x2e5d0], 1    // 0 menu, 1 crash camera, 3 driving
        je skip
    draw:
        jmp g_draw
    skip:
        jmp g_skip
    }
}

__declspec(naked) void PhotoStub()
{
    __asm {
        mov g_photo, 16
        cmp byte ptr [esi + 0x1c4], 0
        jmp g_photoBack
    }
}

void Jump(uint8_t* site, size_t len, const void* to)
{
    uint8_t jmp[16];
    memset(jmp, 0x90, sizeof(jmp));
    jmp[0] = 0xE9;
    const int32_t rel = static_cast<int32_t>(static_cast<const uint8_t*>(to) - (site + 5));
    memcpy(jmp + 1, &rel, 4);
    DWORD old;
    VirtualProtect(site, len, PAGE_EXECUTE_READWRITE, &old);
    memcpy(site, jmp, len);
    VirtualProtect(site, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, len);
}

bool TryInstall()
{
    lm_module_t mod;
    if (!FindGameModule(&mod))
        return false;
    const lm_address_t bars = LM_SigScan(kBarsSig, mod.base, mod.size);
    const lm_address_t photo = LM_SigScan(kPhotoSig, mod.base, mod.size);
    const lm_address_t game = LM_SigScan(kGameSig, mod.base, mod.size);
    if (bars == LM_ADDRESS_BAD || photo == LM_ADDRESS_BAD || game == LM_ADDRESS_BAD)
        return false;
    auto* const site = reinterpret_cast<uint8_t*>(bars);
    auto* const cam = reinterpret_cast<uint8_t*>(photo);
    g_game = *reinterpret_cast<uint8_t***>(game + 9);
    g_skip = site + 10 + *reinterpret_cast<int32_t*>(site + 6);
    g_draw = site + 10;
    g_photoBack = cam + 7;
    Jump(cam, 7, reinterpret_cast<const void*>(&PhotoStub));
    Jump(site, 10, reinterpret_cast<const void*>(&BarsStub));
    LOGF("[bars] no black bars in photo mode and the crash camera on screens wider than 16:9");
    return true;
}

DWORD WINAPI Waiter(LPVOID)
{
    // the game's code is decrypted after we load
    for (int i = 0; i < 120; ++i) {
        if (TryInstall())
            return 0;
        Sleep(500);
    }
    LOGF("[bars] black bar code not found - bars stay");
    return 0;
}

} // namespace

void Init()
{
    if (HANDLE t = CreateThread(nullptr, 0, Waiter, nullptr, 0, nullptr))
        CloseHandle(t);
}

} // namespace blackbars
