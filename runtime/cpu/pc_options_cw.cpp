// The PC graphics options panel — Case West's guest-side half.
//
// WHY THIS FILE EXISTS, AND WHY IT IS NOT CASE ZERO'S
// ---------------------------------------------------
// Case Zero's `cpu/pc_options.cpp` is 959 lines, and on its DEFAULT path about 120 of
// them run. The other ~840 are the part-60 "native screen resurrection" experiment —
// redirecting the transition to the shipped-but-hollow OptionsPC guest screen,
// hooking its descriptor's default verb handler, and rotating its spin widgets — plus
// the trace scaffolding that diagnosed it. That arm carries essentially all of the
// file's guest exposure: five hooked functions, three data addresses, ~15 structure
// offsets, and a hardcoded `.text` bound that is WRONG for this title in the safe
// direction (gotcha 3, the sibling-constants trap — Case Zero's `.text` starts at
// 0x82000000, ours at 0x82150000, so a range check copied over would quietly pass
// everything).
//
// So this port takes the default path only, and the guest surface collapses to ONE
// hook we already own and ONE string in our own image. Everything else the panel
// needs is host-side: its rows are the launcher's too (`host/settings_menu.cpp`), and
// `host/window.cpp` draws them and turns the mouse into actions. This file presses the
// panel's buttons and applies what they change.
//
// HOW IT IS REACHED. The title's own Help & Options hub already has a "Visuals" row.
// Selecting it asks the frontend to transition to the screen named "OptionsVisual";
// we intercept that request, open the host panel, and SWALLOW the transition, so the
// hub stays alive underneath as the backdrop and gets its input back untouched the
// moment the panel closes. No new screen, no repacked asset, no menu of our own to
// navigate to.
//
// THE HASH IS COMPUTED, NOT TRANSCRIBED. Case Zero compares against two interned
// name-hash globals it located by hand (0x82A58D20/0x82A58D28). We do not need them:
// the title's own name-hash function is `sub_827815D0(name, len)` — already used by
// the DebugJump port next door (finding 57) and by fe_probe's CONTROL A — so we hash
// our own image's "OptionsVisual" string with the guest's own code and compare that.
// Same answer, derived rather than inherited, and it cannot rot if a rebuild moves
// the interned table.
//
// CONTROL ARM: CW_NO_PC_OPTIONS=1 removes the whole feature — Visuals opens whatever
// the shipped screen is, exactly as before this file existed. CW_TEST_PANEL=1 (read
// in settings.cpp) opens the panel at boot with no input needed, which is the
// headless repro for anything about what the rows DISPLAY.

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>

#include "pc_options_cw.h"

#include <ppc_config.h>   // ppc_context.h #errors without it
#include <ppc_context.h>
#include "../gpu/vd.h"
#include "../gpu/vk_renderer.h"
#include "../host/settings.h"
#include "../host/settings_menu.h"
#include "../host/window.h"
#include "ppc_recomp_shared.h"

// The title's own name -> hash function. Declared here rather than included because
// `ppc_recomp_shared.h` only ever declares the WEAK alias; this is the real body, and
// calling it is how a hash we compute is the same hash the guest compares.
extern "C" PPC_FUNC(__imp__sub_827815D0);

namespace {

// "OptionsVisual", found in this image's own screen-name table at 0x8206D900 — four
// entries along from "DebugJump" (0x8206D8C0), which is the table the DebugJump port
// already drives. Length excludes the terminator, matching how the guest calls the
// hash function on its own literals.
constexpr uint32_t kOptionsVisualName = 0x8206D900;
constexpr uint32_t kOptionsVisualLen  = 13;

bool Disabled()
{
    static const bool off = getenv("CW_NO_PC_OPTIONS") != nullptr;
    return off;
}

// Held buttons into presses, and repeats while a direction stays down. The title polls this
// import many times per frame, so a level alone steps once per poll. 50 ms, because a
// polling glitch reads as a second press a few milliseconds after the first; it used to be
// 180 ms, which dropped the second of two quick taps.
SettingsMenu::Repeater g_panelKeys(50);

// The interned hash of "OptionsVisual", computed once with the guest's own function.
// Zero until the first transition gives us a context to call it on.
std::atomic<uint32_t> g_optionsVisualHash{ 0 };

uint32_t OptionsVisualHash(PPCContext& ctx, uint8_t* base)
{
    const uint32_t cached = g_optionsVisualHash.load(std::memory_order_acquire);
    if (cached)
        return cached;
    // Hash on a SAVED context. This runs inside another function's hook, so the
    // callee is free to clobber every volatile register; restoring them afterwards is
    // what keeps the real transition — which has not run yet — seeing its own
    // arguments.
    PPCContext saved = ctx;
    ctx.r3.u64 = kOptionsVisualName;
    ctx.r4.u64 = kOptionsVisualLen;
    __imp__sub_827815D0(ctx, base);
    const uint32_t h = ctx.r3.u32;
    ctx = saved;
    g_optionsVisualHash.store(h, std::memory_order_release);
    fprintf(stderr, "[pcopt] \"OptionsVisual\" hashes to %08X (computed with the "
                    "title's own sub_827815D0) — selecting Visuals now opens the "
                    "host settings panel; CW_NO_PC_OPTIONS=1 restores the shipped "
                    "screen\n", h);
    return h;
}

void ApplyPanelOutcome(const SettingsMenu::Outcome& o, const SettingsMenu::Machine& m,
                       const SettingsMenu::Cursor& c)
{
    using SettingsMenu::Row;
    if (o.changed == Row::VSync)
        VkRenderer_RequestSwapchainRebuild();   // the present mode is the swapchain's
    if (o.changed == Row::FrameCap)
        Vd_SetFpsCapLive(Settings_FpsCap());    // applies within one pump tick
    if (o.applyW)
        VkRenderer_RequestInternalRes(o.applyW, o.applyH);   // at the frame boundary
    // One line per change: a press that steps twice shows as two.
    if (o.changed != Row::Count)
        fprintf(stderr, "[pcopt] %s = %s\n", SettingsMenu::RowName(o.changed),
                SettingsMenu::Look(o.changed, m, c).value.c_str());
    if (o.close)
    {
        // The hub underneath never saw any of this input; it resumes untouched, and a
        // resolution that was not applied is discarded by SetOverlayVisible itself.
        Settings_SetOverlayVisible(false);
        fprintf(stderr, "[pcopt] settings panel closed\n");
    }
}

void PumpPanel(uint32_t buttons)
{
    using namespace SettingsMenu;
    // The title polls the pad from more than one thread.
    static std::mutex pumpMutex;
    std::lock_guard<std::mutex> lock(pumpMutex);
    const uint64_t nowMs = uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
    const Machine m = Host_PanelMachine();
    Cursor c = PanelCursor();
    const uint32_t pressed = g_panelKeys.Update(buttons, nowMs, Repeats(Selected(m, c), m));
    const std::vector<PanelInput> mouse = TakePanelInput();
    auto done = [&](const Outcome& o) {
        SetPanelCursor(c);       // before the outcome: closing resets it
        ApplyPanelOutcome(o, m, c);
        return o.close;
    };
    for (const PanelInput& in : mouse)
        if (done(in.kind == PanelInput::WheelNotch ? Wheel(in.action, in.notches, m, c)
                 : Point(in.action, in.kind == PanelInput::Click, m, c)))
            return;
    for (uint32_t bit = 1; bit <= kY; bit <<= 1)
        if ((pressed & bit) && done(Press(bit, m, c)))
            return;
}

} // namespace

bool PcOptions_FilterScreenTransition(PPCContext& ctx, uint8_t* base)
{
    if (Disabled())
        return false;
    const uint32_t want = OptionsVisualHash(ctx, base);
    if (!want || ctx.r4.u32 != want)
        return false;

    // Everything held AT THAT MOMENT, the A press that selected Visuals most of all, counts
    // as already pressed. Without it the panel's first poll reads that same A as a fresh
    // press and acts on it. Before the panel shows, because another thread may poll at once.
    g_panelKeys.Swallow();
    Settings_SetOverlayVisible(true);

    static uint64_t opens = 0;
    uint32_t rw = 0, rh = 0;
    Settings_InternalRes(rw, rh);
    // The values the panel is ABOUT TO SHOW, logged at every open. This is the
    // instrument for any "it forgot my setting" report: if this line says the store
    // is right while the panel shows something else, the defect is presentation-side;
    // if the store is already wrong, the writer is upstream of here.
    fprintf(stderr, "[pcopt] Visuals -> host settings panel (open %llu) — showing "
                    "res=%ux%u mode=%d vsync=%d tier=%d cap=%d fov=%+d\n",
            (unsigned long long)(++opens), rw, rh, int(Settings_DisplayMode()),
            Settings_VSync() ? 1 : 0, Settings_ShadowTier(), Settings_FpsCap(),
            Settings_Fov());
    return true;   // SWALLOW: the caller returns 0 and no guest screen change happens
}

void PcOptions_Pump(PPCContext& ctx, uint8_t* base, uint32_t buttons)
{
    (void)ctx;
    (void)base;
    if (Disabled() || !Settings_OverlayVisible())
        return;

    PumpPanel(buttons);
}
