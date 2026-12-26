// The three "select storage device" prompts are hidden, and their button does nothing.
//
// WHY. On the console a save could go to the hard disk or to a memory unit, so the file
// selection screen and Help & Options (from the main menu and from the pause menu) each offer Y
// to choose between them. Here there is one place for saves, and XamShowDeviceSelectorUI
// answers with it at once, without a dialog (kernel/imports.cpp). Y had nothing to choose.
//
// From Case Zero 9ed4b20. The addresses and the pause menu's offset are this title's own: the
// two button functions and two of the setups were matched by their class tables, the pause menu
// by its lookup of "button_changestorage".
//
// HOW. Bit 0x00800000 of the word at +16 of a widget is "visible". The title clears it for the
// first two prompts itself, each in one case, and this repeats what it does there:
//   - the file selection screen (setup sub_824C8588, buttons sub_824F8720) has a mode number
//     at +1340. In mode 10 the setup hides the child "w_button_device", and
//     the button function ignores Y.
//   - the Options screen (setup sub_824C5C08, buttons sub_824E24A8) does it to
//     "button_select_storage_device" in the trial version, after putting it in state 8.
//   - the pause menu (setup sub_824C0128) draws Help & Options itself, with its own prompt,
//     "button_changestorage", kept at +456. The "Select" hint is a CHILD of that prompt, so
//     hiding the whole prompt loses the hint too. Its other children are hidden instead, and the
//     title's own messages "show_storage" and "hide_storage" still switch the whole. Its
//     buttons go to the Options screen above.
// Y reaches both button functions as code 23, and nothing else on either screen uses it.
//
// The selector itself is untouched: the title still calls it when it needs a device, and the
// error messages about a full or missing device can still ask for another one.
//
// CW_STORAGE_DEVICE_BUTTON=1 is the control: the prompts are back and work as before.
#include <cstdio>
#include <cstdlib>

#include "../kernel/memory.h"
#include "ppc_recomp_shared.h"

extern "C" PPC_FUNC(__imp__sub_824C8588);   // file selection: set up the widgets
extern "C" PPC_FUNC(__imp__sub_824C5C08);   // Options: set up the widgets
extern "C" PPC_FUNC(__imp__sub_824C0128);   // pause menu: find the widgets
extern "C" PPC_FUNC(__imp__sub_824F8720);   // file selection: (screen, button) -> handled
extern "C" PPC_FUNC(__imp__sub_824E24A8);   // Options: (screen, button) -> handled

namespace
{
constexpr uint32_t kButtonY = 23;
constexpr uint32_t kScreenRoot = 4;                // screen -> its root widget
constexpr uint32_t kVtFindChild = 0x48;            // (root, hash) -> child
constexpr uint32_t kVtSetState = 0x4C;             // (widget, state)
constexpr uint32_t kStateOff = 8;                  // what the title passes before hiding
constexpr uint32_t kWidgetFlags = 16;
constexpr uint32_t kFlagVisible = 0x00800000;
constexpr uint32_t kWidgetName = 4;                // the name's hash
constexpr uint32_t kWidgetFirstChild = 8;
constexpr uint32_t kWidgetNext = 12;
constexpr uint32_t kPauseStorageWidget = 456;      // pause screen -> its prompt

bool Hidden()
{
    static const bool hidden = [] {
        const char* e = getenv("CW_STORAGE_DEVICE_BUTTON");
        return !(e && *e && *e != '0');
    }();
    return hidden;
}

// object->vtable[slot](object, arg). 0 when the slot is not a function we know.
uint32_t CallMethod(PPCContext& ctx, uint8_t* base, uint32_t object, uint32_t slot, uint32_t arg)
{
    PPCFunc* fn = g_memory.FindFunction(PPC_LOAD_U32(PPC_LOAD_U32(object) + slot));
    if (!fn)
        return 0;
    ctx.r3.u64 = object;
    ctx.r4.u64 = arg;
    fn(ctx, base);
    return ctx.r3.u32;
}

// The frontend's name hash (sub_827815D0).
constexpr uint32_t NameHash(const char* name)
{
    uint32_t h = 0;
    for (; *name; name++)
        h = h * 33 ^ uint32_t(int32_t(int8_t(*name)));
    return h;
}

void ClearVisible(uint8_t* base, uint32_t widget)
{
    PPC_STORE_U32(widget + kWidgetFlags, PPC_LOAD_U32(widget + kWidgetFlags) & ~kFlagVisible);
}

void Hide(const PPCContext& ctx, uint8_t* base, uint32_t screen, const char* name, bool setState,
          const char* where)
{
    PPCContext call = ctx;   // the caller still needs its own registers
    const uint32_t root = PPC_LOAD_U32(screen + kScreenRoot);
    const uint32_t widget = root ? CallMethod(call, base, root, kVtFindChild, NameHash(name)) : 0;

    static bool said[2] = {};
    if (!said[setState])
    {
        said[setState] = true;
        fprintf(stderr, "[storage] %s: the storage device prompt %s\n", where,
                widget ? "is hidden (CW_STORAGE_DEVICE_BUTTON=1 shows it)" : "WAS NOT FOUND");
    }
    if (!widget)
        return;
    if (setState)
        CallMethod(call, base, widget, kVtSetState, kStateOff);
    ClearVisible(base, widget);
}
} // namespace

PPC_FUNC(sub_824C8588)
{
    const uint32_t screen = ctx.r3.u32;
    __imp__sub_824C8588(ctx, base);
    if (Hidden())
        Hide(ctx, base, screen, "w_button_device", false, "file selection");
}

PPC_FUNC(sub_824C0128)
{
    const uint32_t screen = ctx.r3.u32;
    __imp__sub_824C0128(ctx, base);
    if (!Hidden())
        return;
    const uint32_t prompt = PPC_LOAD_U32(screen + kPauseStorageWidget);
    uint32_t hidden = 0, kept = 0;
    for (uint32_t w = prompt ? PPC_LOAD_U32(prompt + kWidgetFirstChild) : 0; w;
         w = PPC_LOAD_U32(w + kWidgetNext))
    {
        if (PPC_LOAD_U32(w + kWidgetName) == NameHash("button_select"))
            kept++;
        else
            ClearVisible(base, w), hidden++;
    }
    static bool said = false;
    if (!said)
        fprintf(stderr, "[storage] pause menu: %u parts of the storage device prompt are hidden, "
                "%u kept (5 and 1 expected; CW_STORAGE_DEVICE_BUTTON=1 shows them)\n", hidden, kept);
    said = true;
}

PPC_FUNC(sub_824C5C08)
{
    const uint32_t screen = ctx.r3.u32;
    __imp__sub_824C5C08(ctx, base);
    if (Hidden())
        Hide(ctx, base, screen, "button_select_storage_device", true, "Options");
}

PPC_FUNC(sub_824F8720)
{
    if (ctx.r4.u32 == kButtonY && Hidden())
    {
        ctx.r3.u64 = 1;   // handled, as the title answers in mode 10
        return;
    }
    __imp__sub_824F8720(ctx, base);
}

PPC_FUNC(sub_824E24A8)
{
    if (ctx.r4.u32 == kButtonY && Hidden())
    {
        ctx.r3.u64 = 1;
        return;
    }
    __imp__sub_824E24A8(ctx, base);
}
