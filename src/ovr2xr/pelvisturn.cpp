// The game can hold the pelvis while looking down, then animate a step
// at about 65 degrees of separation (INV-749, PelvisRotate_L / _R).
// Returning false from its stand-rotation check makes the pelvis follow
// the existing facing directly. The local player update decides when
// this is appropriate. Third-person visuals use a separate vtable.
#include "pelvisturn.h"

#include <windows.h>

#include <atomic>
#include <cstdint>

#include "../common/buildrva.h"
#include "rtti_vtable.h"
#include "../common/log.h"

#define LOG(...) ::dlvr::LogTo("dlvr_ovr2xr.log", __VA_ARGS__)

namespace dlvr {
namespace {

constexpr uintptr_t kSlotRva = 0x1705D08;   // PlayerFppVis vtable +1705498, slot 270 (+2160) - Steam
constexpr uintptr_t kGateRva = 0xC8ADE0;    // the stand-rotation gate the slot holds - Steam (Epic: +C8A280, allowlist family 16)
constexpr uintptr_t kSlotOff = 270 * 8;     // slot 270 in the vtable (+2160): Steam +1705498 + 2160 = kSlotRva; Epic by RTTI
                                            // (+17040D8 -> +1704948, read from the Epic file 2026-12-13, trace 20261213_1750_epic_six_port)

using GateFn = bool(__fastcall*)(void* vis);
std::atomic<GateFn> g_orig{nullptr};
bool g_done = false;
int  g_tries = 0;
constexpr int kMaxTries = 30;

uintptr_t ReadP(uintptr_t a)
{
    __try { return *reinterpret_cast<const volatile uintptr_t*>(a); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

bool __fastcall StandRotHook(void* vis)
{
    const auto original = g_orig.load(std::memory_order_acquire);
    return PelvisTurnScope::Filter(vis, original(vis));
}

}  // namespace

void PelvisTurnInstall()
{
    if (g_done) { return; }
    const uintptr_t gd = reinterpret_cast<uintptr_t>(GetModuleHandleA("gamedll_x64_rwdi.dll"));
    if (!gd) { return; }   // not mapped yet - the 1 Hz caller retries
    uintptr_t slot = gd + kSlotRva;
    uintptr_t want = gd + kGateRva;
    const ::dlvr::buildrva::Build b = ::dlvr::buildrva::ModuleBuild(::dlvr::buildrva::kGamedll);
    if (b == ::dlvr::buildrva::kNotLoaded) { return; }
    const char* build = ::dlvr::buildrva::BuildName(b);
    if (b != ::dlvr::buildrva::kSteam && b != ::dlvr::buildrva::kEgl) {
        g_done = true;
        // [PROBE: PELVISTURN] gate=none (always on)  site=FLAT  log-only=yes
        LOG("pelvisturn: [PELVISTURN] REFUSED - the gamedll is the %s build; only the Steam and Epic (EGL) builds are known. Looking "
            "down, the lower body keeps the game's delayed turn.", build);
        return;
    }
    if (b == ::dlvr::buildrva::kEgl) {
        // The Epic build: the slot is .rdata with no code reference, so it is found by the class's RTTI - ONCE (three scans of the
        // module's data; the 1 Hz retries reuse it). The gate it must hold comes from the allowlist; the check below compares them.
        static uintptr_t s_vt = 0;
        static int s_stage = -2;
        if (s_stage == -2) { s_vt = RttiFindVtable(gd, ".?AVPlayerFppVis@@", 0, &s_stage); }
        if (!s_vt) {
            g_done = true;
            // [PROBE: PELVISTURN] gate=none (always on)  site=FLAT  log-only=yes
            LOG("pelvisturn: [PELVISTURN] REFUSED - the EGL build's PlayerFppVis vtable was not found by RTTI (stage %d). Nothing "
                "written; looking down, the lower body keeps the game's delayed turn.", s_stage);
            return;
        }
        slot = s_vt + kSlotOff;
        want = gd + ::dlvr::buildrva::Gd(kGateRva);
    }
    ++g_tries;
    const uintptr_t have = ReadP(slot);
    if (have != want) {
        if (have == reinterpret_cast<uintptr_t>(&StandRotHook)) { g_done = true; return; }
        g_done = g_tries >= kMaxTries || have != 0;
        // [PROBE: PELVISTURN] gate=none (always on)  site=FLAT  log-only=yes
        LOG("pelvisturn: [PELVISTURN] REFUSED (try %d) - PlayerFppVis slot 270 gamedll+0x%zX holds %p, expected gamedll+0x%zX (%p) on the "
            "%s build. Nothing written; looking down the lower body keeps the game's delayed turn.%s", g_tries,
            static_cast<size_t>(slot - gd), reinterpret_cast<void*>(have), static_cast<size_t>(want - gd), reinterpret_cast<void*>(want),
            build, g_done ? "" : " Retried next second.");
        return;
    }
    DWORD old = 0;
    // [LOADBEARING: pelvisturn vtable slot] gamedll+0x1705D08 (PlayerFppVis slot 270) -> StandRotHook. INV-749 / ida/pelv3_out.txt.
    if (!VirtualProtect(reinterpret_cast<void*>(slot), sizeof(void*), PAGE_READWRITE, &old)) {
        g_done = true;
        // [PROBE: PELVISTURN] gate=none (always on)  site=FLAT  log-only=yes
        LOG("pelvisturn: [PELVISTURN] REFUSED - VirtualProtect on the slot failed (error %lu). Nothing written.", GetLastError());
        return;
    }
    // Publish the original before another thread can observe our gate.
    // Keep a replacement installed by anyone else after the initial check.
    g_orig.store(reinterpret_cast<GateFn>(want), std::memory_order_release);
    const auto hook = reinterpret_cast<PVOID>(&StandRotHook);
    const auto expected = reinterpret_cast<PVOID>(want);
    const auto prior = InterlockedCompareExchangePointer(reinterpret_cast<PVOID volatile*>(slot), hook, expected);
    DWORD unused = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(slot), sizeof(void*), old, &unused)) {
        LOG("pelvisturn: [PELVISTURN] Failed to restore slot protection (error %lu).", GetLastError());
    }
    g_done = true;
    if (prior != expected || ReadP(slot) != reinterpret_cast<uintptr_t>(hook)) {
        LOG("pelvisturn: [PELVISTURN] REFUSED - PlayerFppVis slot changed during installation on %s.", build);
        return;
    }
    LOG("pelvisturn: [PELVISTURN] ARMED - %s PlayerFppVis slot 270. Scoped local head-follow checks active.", build);
}

}  // namespace dlvr
