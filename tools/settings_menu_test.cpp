// Checks runtime/host/settings_menu*.cpp, the rows shared by the launcher and the in-game
// settings panel, without a window.
//
// WHY THIS EXISTS. Every fault these menus have had was one nobody saw on their own screen:
// the launcher's drop hint cut off at the window's edge once a row was added, a French line
// too long for it, a step in one menu that the other one undid. The
// layout is plain rectangles, so all of it can be laid out here: each tab, in all six
// languages, for keys and for a pad, with every row selected and every tag showing.
//
// Build: the CMake target settings_menu_test (needs neither SDL nor Vulkan).
// Exit 1 if any prediction failed. `--dump DIR` also writes the pictures as PPM files.

#include "settings.h"
#include "settings_menu.h"
#include "ui_font.h"
#include "ui_strings.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace SettingsMenu;
namespace fs = std::filesystem;

static int g_fail = 0;

static void Check(bool ok, const std::string& what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    g_fail += !ok;
}

static void Env(const char* name, const char* value)
{
#if defined(_WIN32)
    _putenv_s(name, value ? value : "");
#else
    value ? setenv(name, value, 1) : unsetenv(name);
#endif
}

static std::string ReadAll(const fs::path& p)
{
    std::ifstream f(p, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

static fs::path g_file;

// Start from the defaults with these lines changed. A load keeps the current value of any
// key the file leaves out, so the defaults are written out in full.
static void Load(const std::string& lines)
{
    const CzSettingsDefaults d = Settings_Defaults();
    std::ofstream(g_file, std::ios::binary)
        << "display_mode=" << int(d.displayMode) << "\nres_w=" << d.resW << "\nres_h=" << d.resH
        << "\nvsync=" << d.vsync << "\nshadow_tier=" << d.shadowTier << "\nmsaa=" << d.msaa
        << "\nfps_cap=" << d.fpsCap << "\nfov=" << d.fov << "\nrt_shadows=0\ncrowd_lod_x10="
        << d.crowdLodX10 << "\nshadow_bias_x100=" << d.shadowBiasX100 << "\nmouse_sens="
        << d.mouseSens << "\nlanguage=" << d.language << "\ncontroller_layout="
        << int(d.padLayout) << "\n" << lines;
    Settings_Load(g_file.string());
}

static bool Saved(const std::string& line)
{
    const std::string all = "\n" + ReadAll(g_file);
    return all.find("\n" + line + "\n") != std::string::npos ||
           all.find("\n" + line + "\r\n") != std::string::npos;
}

static Machine Screen(uint32_t w, uint32_t h, bool inGame)
{
    Machine m;
    m.inGame = inGame;
    m.screenW = w;
    m.screenH = h;
    m.refreshNs = 1'000'000'000ull / 120;
    for (int i = 0; i < kStandardResCount; ++i)
        if (kStandardRes[i][0] <= w && kStandardRes[i][1] <= h)
            m.sizes.emplace_back(kStandardRes[i][0], kStandardRes[i][1]);
    if (inGame)
    {
        Settings_InternalRes(m.runningW, m.runningH);
        Settings_FitInternalRes(m.runningW, m.runningH, w, h);
        m.runningMsaa = std::max(1, Settings_Msaa());
    }
    return m;
}

static Cursor At(Row r, const Machine& m)
{
    Cursor c;
    for (int t = 0; t < int(Tab::Count); ++t)
    {
        const auto rows = Rows(Tab(t), m);
        for (int i = 0; i < int(rows.size()); ++i)
            if (rows[size_t(i)] == r)
            {
                c.tab = Tab(t);
                c.row = i;
            }
    }
    return c;
}

static std::string Value(Row r, const Machine& m, const Cursor& c = {}) { return Look(r, m, c).value; }

static bool Has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

static void Resolution()
{
    std::printf("Resolution\n");
    auto fit = [](uint32_t w, uint32_t h, uint32_t sw, uint32_t sh) {
        Settings_FitInternalRes(w, h, sw, sh);
        return std::to_string(w) + "x" + std::to_string(h);
    };
    Check(fit(3840, 2160, 1920, 1080) == "1280x720", "4K on a 1080p screen runs at 720p, as the renderer does");
    Check(fit(2560, 1080, 1920, 1080) == "1280x720", "and so does 21:9 on a 16:9 screen");
    Check(fit(1600, 900, 1920, 1080) == "1600x900", "a size that fits is left alone");
    Check(fit(3840, 2160, 0, 0) == "3840x2160", "an unknown screen changes nothing");

    Load("res_w=3840\nres_h=2160\n");
    for (const bool inGame : { false, true })
    {
        const Machine m = Screen(1920, 1080, inGame);
        const View v = Look(Row::Resolution, m, {});
        Check(v.value == "1280 X 720" && !v.tag && !v.canLeft && v.canRight,
              std::string(inGame ? "panel" : "launcher") + ": the row says what runs, " + v.value);
    }
    Check(Saved("res_w=3840"), "and the file keeps the saved size");

    Load("res_w=1920\nres_h=1080\n");
    const Machine m = Screen(2560, 1440, true);
    Cursor c = At(Row::Resolution, m);
    Outcome o = Press(kRight, m, c);
    View v = Look(Row::Resolution, m, c);
    Check(o.changed == Row::Count && v.value == "2560 X 1080" && v.tag && Saved("res_w=1920"),
          "a step in game only shows the next size");
    Check(Has(v.help, "ENTER") && Has(v.detail, "NOW RUNNING 1920 X 1080"), v.help + " / " + v.detail);
    o = Press(kA, m, c);
    Check(o.applyW == 2560 && o.applyH == 1080 && !c.pendingW && Saved("res_w=2560"),
          "Enter applies and saves it");
    Press(kLeft, m, c);
    o = Press(kX, m, c);
    Check(o.applyW == 1920 && Saved("res_w=1920"), "X still does too");
    Press(kRight, m, c);
    Press(kLeft, m, c);
    Check(!c.pendingW, "stepping back to the running size leaves nothing to apply");
    o = Press(kX, m, c);
    Check(!o.applyW, "and X then does nothing");
    Press(kRight, m, c);
    Press(kDown, m, c);
    o = Press(kA, m, c);
    Check(o.changed == Row::DisplayMode && c.pendingW, "Enter on another row leaves it waiting");
    SetPanelCursor(c);
    Settings_SetOverlayVisible(false);
    Check(!PanelCursor().pendingW && Saved("res_w=1920"), "closing discards it");

    Load("res_w=1700\nres_h=900\n");
    c = At(Row::Resolution, m);
    Press(kRight, m, c);
    Check(Value(Row::Resolution, m, c) == "1680 X 1050",
          "a size not in the list steps to its neighbour, not to the first entry");
}

static void Values()
{
    std::printf("Values\n");
    Load("fov=30\n");
    Machine m = Screen(1920, 1080, false);
    Cursor c = At(Row::FieldOfView, m);
    Press(kRight, m, c);
    Check(Settings_Fov() == 30 && !Look(Row::FieldOfView, m, c).canRight,
          "launcher: right at +30 stays +30");
    Press(kLeft, m, c);
    Check(Settings_Fov() == 29 && Value(Row::FieldOfView, m) == "+29", "launcher: left is one degree");

    Load("crowd_lod_x10=20\n");
    c = At(Row::ZombieDetail, m);
    Check(Value(Row::ZombieDetail, m) == "2.0", "crowd_lod_x10=20 reads ZOMBIE DETAIL 2.0");
    Press(kRight, m, c);
    Check(Saved("crowd_lod_x10=25") && Value(Row::ZombieDetail, m) == "2.5", "right is more: 25, 2.5");
    for (int i = 0; i < 20; ++i)
        Press(kRight, m, c);
    Check(Saved("crowd_lod_x10=50") && Value(Row::ZombieDetail, m) == "5.0", "it stops at 5.0");
    for (int i = 0; i < 20; ++i)
        Press(kLeft, m, c);
    Check(Saved("crowd_lod_x10=5") && Value(Row::ZombieDetail, m) == "0.5", "and at 0.5");
    Outcome o = Press(kY, m, c);
    Check(o.changed == Row::ZombieDetail && Saved("crowd_lod_x10=20"), "reset puts back the default");

    Load("fov=30\ncrowd_lod_x10=50\n");
    const Machine panel = Screen(1920, 1080, true);
    for (const Row r : { Row::FieldOfView, Row::ZombieDetail })
    {
        c = At(r, panel);
        const std::string top = Value(r, panel);
        o = Press(kA, panel, c);
        Check(o.changed == Row::Count && Value(r, panel) == top,
              std::string(RowName(r)) + ": Enter at the top stays at " + top);
    }

    // On 120 Hz: a saved cap reads as the nearest one the refresh divides (90 is
    // halfway, and a tie goes to the lower cap), and OFF stays OFF.
    std::string ladder;
    for (const char* cap : { "0", "30", "60", "90", "120", "240", "480" })
    {
        Load(std::string("fps_cap=") + cap + "\n");
        ladder += Value(Row::FrameCap, m) + " ";
    }
    Check(ladder == "OFF 30 60 60 120 120 120 ", "a saved cap reads as the screen can show it: " + ladder);

    // Every row, both directions, as far as it goes and one more.
    Load("");
    m = Screen(2560, 1440, false);
    for (int r = 0; r < int(Row::Count); ++r)
    {
        const Row row = Row(r);
        c = At(row, m);
        const std::string before = Value(row, m, c);
        bool honest = true;
        std::set<std::string> seen;
        for (const uint32_t b : { kRight, kLeft })
            for (int i = 0; i < 60; ++i)
            {
                const View was = Look(row, m, c);
                Press(b, m, c);
                const bool moved = Value(row, m, c) != was.value;
                honest &= moved == (b == kRight ? was.canRight : was.canLeft);
                seen.insert(Value(row, m, c));
            }
        Check(honest && seen.size() > 1, std::string(RowName(row)) + ": an arrow shows exactly when "
              "it leads somewhere (" + std::to_string(seen.size()) + " values)");
        Press(kY, m, c);
        Check(Value(row, m, c) == before && Has(Look(row, m, c).detail, before.c_str()),
              std::string(RowName(row)) + ": reset returns to " + before);
    }

    // macOS offers two display modes, so the third one in an old file is the second there.
    Load("display_mode=2\n");
    Check(int(Settings_DisplayMode()) == (Settings_DisplayModeCount() == 3 ? 2 : 1),
          "a saved Fullscreen loads as a mode this platform offers");
#if defined(__APPLE__)
    Check(Settings_DisplayModeCount() == 2 &&
              std::string(Settings_DisplayModeName(CzDisplayMode::Borderless)) == "FULLSCREEN",
          "macOS offers WINDOW and FULLSCREEN");
#endif

    // Looking changes nothing: not a value, not a byte, not the file's date. The file here is
    // one an older build wrote, with keys that are gone and one from a newer build.
    const std::string own =
        "# by hand\ndisplay_mode=1\nres_w=2560\nres_h=1080\nrender_scale=2\nvsync=1\n"
        "shadow_tier=1\nmsaa=4\nfps_cap=90\nfov=-3\naspect=1\nrt_shadows=1\n"
        "crowd_lod_x10=5\nshadow_bias_x100=100\nmouse_cam=0\nmouse_sens=8\nlanguage=5\n"
        "exposure_x10=10\n";
    std::ofstream(g_file, std::ios::binary) << own;
    Settings_Load(g_file.string());
    const auto kept = [] {
        uint32_t w = 0, h = 0;
        Settings_InternalRes(w, h);
        return int(Settings_DisplayMode()) == 1 && w == 2560 && h == 1080 && Settings_VSync() &&
               Settings_ShadowTier() == 1 && Settings_Msaa() == 4 && Settings_FpsCap() == 90 &&
               Settings_Fov() == -3 && Settings_CrowdLodX10() == 5 &&
               Settings_ShadowBiasX100() == 100 && Settings_MouseSens() == 8 &&
               Settings_Language() == 5 && Settings_PadLayout() == CzPadLayout::Auto;
    };
    Check(kept(), "an old settings file loads with every value kept");
    const auto written = fs::last_write_time(g_file);
    for (const bool inGame : { false, true })
        for (const uint32_t screen : { 1280u, 2560u })
        {
            m = Screen(screen, screen == 1280 ? 720 : 1080, inGame);
            Settings_SetOverlayVisible(inGame);
            c = {};
            for (int t = 0; t < int(Tab::Count); ++t, Press(kRB, m, c))
                for (int i = 0; i <= int(Rows(c.tab, m).size()); ++i, Press(kDown, m, c))
                    inGame ? DrawPanel(m, c, 1280, 720) : DrawLauncher(m, c, {});
            Settings_SetOverlayVisible(false);
        }
    Check(kept() && ReadAll(g_file) == own && fs::last_write_time(g_file) == written,
          "opening both menus and looking at every row leaves the file untouched");
    // One change writes the file anew, with everything else as it was.
    m = Screen(2560, 1080, false);
    c = At(Row::VSync, m);
    Press(kRight, m, c);
    Settings_SetVSync(true);
    Settings_Load(g_file.string());
    Check(kept(), "and changing one row keeps the other values");

    // A file from before the resolution was stored as a size.
    std::ofstream(g_file, std::ios::binary) << "render_scale=2\naspect=0\n";
    Settings_Load(g_file.string());
    Check(Value(Row::Resolution, m, {}) == "1280 X 720", "a render_scale=2 file is 2560x1440, "
          "too large for a 2560x1080 screen");
    m = Screen(2560, 1440, false);
    Check(Value(Row::Resolution, m, {}) == "2560 X 1440", "and reads so on one that fits it");
}

static void Pins()
{
    std::printf("Pinned rows\n");
    Load("fps_cap=30\n");
    const Machine m = Screen(1920, 1080, true);
    Cursor c = At(Row::FrameCap, m);
    Env("CW_FPS_CAP", "60");
    const Outcome o = Press(kRight, m, c);
    const View v = Look(Row::FrameCap, m, c);
    Check(o.changed == Row::Count && Settings_FpsCap() == 30, "CW_FPS_CAP: a step is refused");
    Check(v.value.empty() && v.tag && v.detail == "LOCKED BY CW_FPS_CAP=60" && !v.canLeft &&
          !v.canRight, v.detail);
    Env("CW_FPS_CAP", nullptr);
    Check(Look(Row::FrameCap, m, c).tag == nullptr, "and it is free again without it");
    Env("CW_NO_GAME_FOV", "1");
    Check(Look(Row::FieldOfView, m, c).tag != nullptr, "CW_NO_GAME_FOV locks FIELD OF VIEW");
    Env("CW_NO_GAME_FOV", nullptr);
    Env("CW_VK_RES", "banana");
    Check(Look(Row::Resolution, m, c).tag == nullptr, "a value the renderer ignores locks nothing");
    Env("CW_VK_RES", nullptr);
}

static void NextLaunch()
{
    std::printf("Next launch\n");
    const Machine m = [] { Load("msaa=2\nlanguage=1\n"); return Screen(1920, 1080, true); }();
    for (const Row r : { Row::Msaa, Row::Subtitles })
    {
        Load("msaa=2\nlanguage=1\n");
        Cursor c = At(r, m);
        const bool quiet = !Look(r, m, c).tag;
        Press(kRight, m, c);
        Check(quiet && Look(r, m, c).tag, std::string(RowName(r)) + ": tagged once it differs");
    }
    Load("msaa=2\n");
    Cursor c = At(Row::Msaa, m);
    Press(kRight, m, c);
    Check(Has(Look(Row::Msaa, m, c).detail, "NOW RUNNING 2X"), Look(Row::Msaa, m, c).detail);
}

// Hold a button for `ms` with polls 5 ms apart, the way the title polls its pad.
static int Hold(Row row, uint32_t button, int ms)
{
    const Machine m = Screen(2560, 1440, true);
    Cursor c = At(row, m);
    Repeater keys(50);
    int steps = 0;
    for (int t = 1000; t < 1000 + ms; t += 5)
        if (const uint32_t b = keys.Update(button, uint64_t(t), Repeats(Selected(m, c), m)))
            steps += Press(b, m, c).changed != Row::Count;
    return steps;
}

static void Holding()
{
    std::printf("Held keys\n");
    Load("");
    Check(Hold(Row::FieldOfView, kRight, 100) == 1, "a tap on FIELD OF VIEW is one degree");
    Load("");
    const int n = Hold(Row::FieldOfView, kRight, 2000);
    Check(n >= 10, "two seconds is " + std::to_string(n) + " degrees");
    Load("");
    Check(Hold(Row::DisplayMode, kRight, 2000) == 1, "DISPLAY MODE steps once however long it is held");
    Load("");
    Check(Hold(Row::FieldOfView, kA, 2000) == 1, "Enter does not repeat");
    Load("");
    Check(Hold(Row::Resolution, kDown | kRight, 2000) == 0, "a diagonal moves, and changes nothing");

    Repeater keys(50);
    keys.Swallow();
    int fired = 0;
    for (int t = 0; t < 2000; t += 5)
        fired += keys.Update(kA | kRight, uint64_t(t), true) != 0;
    Check(!fired, "what was held when the panel opened does nothing");
    keys.Update(0, 2000, true);
    Check(keys.Update(kRight, 2100, true) == kRight, "until it is released and pressed again");
}

// The tabs are a stop in the list, so nobody has to know about Q and E.
static void Tabs()
{
    std::printf("Tabs\n");
    Load("");
    const std::string file = ReadAll(g_file);
    for (const bool inGame : { false, true })
    {
        const std::string who = inGame ? "panel: " : "launcher: ";
        const Machine m = Screen(1920, 1080, inGame);
        Cursor c;
        auto at = [&](Tab t, int row) { return c.tab == t && c.row == row; };
        auto press = [&](std::initializer_list<uint32_t> keys) {
            for (const uint32_t k : keys)
                Press(k, m, c);
        };
        const int last = int(Rows(Tab::Display, m).size()) - 1;
        Check(at(Tab::Display, -1), who + "it opens on the tabs");
        press({ kRight });
        const bool one = at(Tab::Graphics, -1);
        press({ kRight, kRight });
        const bool round = at(Tab::Display, -1);
        press({ kLeft });
        Check(one && round && at(Tab::Game, -1), who + "left and right walk the tabs, and round");
        press({ kRight, kDown });
        const bool down = at(Tab::Display, 0);
        press({ kUp });
        Check(down && at(Tab::Display, -1), who + "down enters the rows, up from the first leaves");
        press({ kUp });
        const bool up = at(Tab::Display, last);
        press({ kDown });
        Check(up && at(Tab::Display, -1), who + "and the last row is next to the tabs too");
        press({ kRB });
        const bool stays = at(Tab::Graphics, -1);
        press({ kDown, kDown, kLB });
        Check(stays && at(Tab::Display, 0), who + "Q and E still work, from the tabs and from a row");
        press({ kUp });
        Check(Press(kY, m, c).changed == Row::Count, who + "reset on the tabs changes nothing");
        const Outcome o = Press(kA, m, c);
        Check(inGame ? at(Tab::Display, 0) && !o.primary : at(Tab::Display, -1) && o.primary,
              who + (inGame ? "Enter on the tabs goes to the first row" : "Enter on the tabs plays"));

        c = {};
        Repeater keys(50);
        for (int t = 1000; t < 3000; t += 5)
            if (const uint32_t b = keys.Update(kRight, uint64_t(t), Repeats(Selected(m, c), m)))
                Press(b, m, c);
        Check(at(Tab::Graphics, -1), who + "holding right turns one tab");
        c = At(Row::FieldOfView, m);
        for (int i = 0; i < 60; ++i)
            Press(kRight, m, c);
        Check(Selected(m, c) == Row::FieldOfView, who + "right at the end of a row stays on it");
        Load("");
    }
    Check(ReadAll(g_file) == file, "none of it is saved");
}

static void Mouse()
{
    std::printf("Mouse\n");
    Load("");
    Machine m = Screen(1920, 1080, true);
    Cursor c;
    auto find = [&](const Picture& p, auto match) {
        for (const Target& t : p.targets)
            if (match(t.action))
            {
                Action a;
                // Through Hit, so a target hidden under another one does not count.
                if (Hit(p, t.x + t.w / 2, t.y + t.h / 2, a) && match(a))
                    return a;
            }
        return Action{};
    };
    for (const bool inGame : { false, true })
    {
        const std::string who = inGame ? "panel: " : "launcher: ";
        m = Screen(1920, 1080, inGame);
        c = {};
        auto draw = [&] { return inGame ? DrawPanel(m, c, 1280, 720) : DrawLauncher(m, c, {}); };
        Action a = find(draw(), [](const Action& x) { return x.tab == 1; });
        Point(a, false, m, c);
        Check(c.tab == Tab::Display, who + "hovering a tab does not switch it");
        Point(a, true, m, c);
        Check(c.tab == Tab::Graphics && c.row == Cursor::kOnTabs, who + "clicking it does");
        a = find(draw(), [](const Action& x) { return x.row == 3 && !x.button; });
        Point(a, false, m, c);
        Check(Selected(m, c) == Row::ZombieDetail, who + "hovering a row selects it");
        a = find(draw(), [](const Action& x) { return x.row == 3 && x.button == kRight; });
        const int was = Settings_CrowdLodX10();
        Check(a.button == kRight && Point(a, true, m, c).changed == Row::ZombieDetail &&
              Settings_CrowdLodX10() == was + 5, who + "clicking its arrow steps it");
        Check(Wheel(a, -1, m, c).changed == Row::ZombieDetail && Settings_CrowdLodX10() == was,
              who + "the wheel steps it back");
        a = find(draw(), [](const Action& x) { return x.button == kB; });
        Check(a.button == kB && Point(a, true, m, c).close, who + "the last hint closes");
    }
    m = Screen(1920, 1080, false);
    c = {};
    Check(Press(kB, m, c).close, "launcher: Esc quits at once");
    m.padPrompts = true;
    Check(!Press(kB, m, c).close && c.quitAsked, "launcher: a pad's B asks first");
    Press(kDown, m, c);
    Check(!c.quitAsked && !Press(kB, m, c).close, "launcher: another button withdraws it");
    Check(Press(kB, m, c).close, "launcher: B again quits");
    m.padPrompts = true;
    Check(Has(Look(Row::Resolution, Screen(2560, 1440, true), { Tab::Display, 0, 2560, 1440 }).help,
              "ENTER"), "a button is named by what was used last");
    // Every name, in full: these five are all the menus print.
    const auto names = [](CzPadLayout l) {
        std::string s;
        for (const uint32_t b : { kA, kB, kY, kLB, kRB })
            s += std::string(PadButtonName(b, l)) + " ";
        return s;
    };
    const std::string shapes = std::string(kUiCross) + " " + kUiCircle + " " + kUiTriangle;
    Check(names(CzPadLayout::Xbox) == "A B Y LB RB " &&
              names(CzPadLayout::Nintendo) == "B A X L R " &&
              names(CzPadLayout::PlayStation) == shapes + " L1 R1 ",
          "a button is named by what the pad has in that place");
    Check(UiGlyph(kUiCross[0]) && UiGlyph(kUiCircle[0]) && UiGlyph(kUiTriangle[0]),
          "and the font draws PlayStation's shapes");
    {
        Machine pad = Screen(2560, 1440, true);
        pad.padPrompts = true;
        bool all = true;
        for (const CzPadLayout l : { CzPadLayout::Xbox, CzPadLayout::PlayStation, CzPadLayout::Nintendo })
        {
            pad.padLayout = l;
            const std::string help = Look(Row::Resolution, pad, { Tab::Display, 0, 2560, 1080 }).help;
            all &= Has(help, (std::string(" ") + PadButtonName(kA, l) + " ").c_str());
        }
        Check(all, "the panel's apply line names the pad's own button");
    }
    m.padPrompts = false;
    Check(Value(Row::PadLayout, m) == "AUTO", "controller layout: AUTO alone without a pad");
    m.padDetected = CzPadLayout::PlayStation;
    Check(Value(Row::PadLayout, m) == "AUTO (PLAYSTATION)", "and it names the pad it found");
    c = At(Row::PadLayout, m);
    Press(kRight, m, c);
    Check(Value(Row::PadLayout, m) == "XBOX" && Saved("controller_layout=1"), "a step is saved");
    Load("controller_layout=3\n");
    Check(Value(Row::PadLayout, m) == "NINTENDO", "a chosen layout stands alone");
    Load("controller_layout=9\n");
    Check(Settings_PadLayout() == CzPadLayout::Auto, "a layout that does not exist is ignored");
    m.inGame = true;
    c = {};
    Check(Press(kB, m, c).close, "panel: B closes at once");
    m = Screen(1920, 1080, false);
    c = {};
    Action a = find(DrawLauncher(m, c, {}), [](const Action& x) { return x.button == kA; });
    Check(Point(a, true, m, c).primary, "launcher: clicking PLAY plays");
    m = Screen(2560, 1440, true);
    c = At(Row::Resolution, m);
    Press(kRight, m, c);
    a = find(DrawPanel(m, c, 1280, 720), [](const Action& x) { return x.button == kX; });
    Check(Point(a, true, m, c).applyW, "panel: clicking NOT APPLIED applies");
}

static void Stick()
{
    std::printf("The left stick\n");
    const auto x = [](uint32_t held, int v) { return StickDirections(held, v, kLeft, kRight); };
    Check(x(0, 20000) == 0 && x(0, 32767) == kRight && x(0, -32768) == kLeft,
          "a direction needs most of the way over");
    Check(x(kRight, 12000) == kRight && x(kRight, 5000) == 0, "and stays until near the middle");
    Check(x(kRight, -32768) == kLeft, "flicked across, it is the other one alone");
    Check(x(kUp | kRight, 0) == kUp, "one axis leaves the other alone");
}

static void ClosingPress()
{
    std::printf("The press that closes the panel\n");
    HeldOver h;
    Check(h.Update(kB, false) == 0, "a press in the game is the game's");
    h.Update(0, true);
    h.Update(kB, true);
    Check(h.Update(kB, false) == kB && h.Update(kB, false) == kB,
          "B that closed the panel stays hidden while held");
    Check(h.Update(kB | kA, false) == kB, "another button gets through meanwhile");
    h.Update(0, false);
    Check(h.Update(kB, false) == 0, "and so does the next B, after letting go");
}

static void Dump(const Picture& p, int w, int h, const fs::path& file)
{
    std::vector<uint8_t> px(size_t(w) * h * 3, 60);
    for (const Fill& f : p.fills)
        for (int y = std::max(0, f.y); y < std::min(h, f.y + f.h); ++y)
            for (int x = std::max(0, f.x); x < std::min(w, f.x + f.w); ++x)
            {
                uint8_t* q = &px[(size_t(y) * w + x) * 3];
                q[0] = f.r;
                q[1] = f.g;
                q[2] = f.b;
            }
    std::ofstream o(file, std::ios::binary);
    o << "P6\n" << w << " " << h << "\n255\n";
    o.write(reinterpret_cast<const char*>(px.data()), std::streamsize(px.size()));
}

static void Layout(const char* dump)
{
    std::printf("Layout\n");
    int pictures = 0;
    std::set<std::string> bad;
    auto look = [&](const Picture& p, int w, int h, const std::string& name, bool keep) {
        ++pictures;
        for (const std::string& s : p.overflow)
            bad.insert(name + ": \"" + s + "\"");
        for (const Fill& f : p.fills)
            if (f.x < p.x || f.y < p.y || f.x + f.w > p.x + p.w || f.y + f.h > p.y + p.h)
                bad.insert(name + ": something is drawn outside it");
        if (p.x < 0 || p.y < 0 || p.x + p.w > w || p.y + p.h > h)
            bad.insert(name + ": it does not fit its canvas");
        if (dump && keep)
            Dump(p, w, h, fs::path(dump) / (name + ".ppm"));
    };
    static const struct { int id; const char* name; } kLanguages[] = {
        { 1, "en" }, { 4, "fr" }, { 6, "it" }, { 5, "es" }, { 2, "ja" }, { 7, "ko" } };
    // The widest values each row can hold, and the plain defaults.
    const std::string wide = "display_mode=2\nres_w=3840\nres_h=2160\nshadow_tier=1\nmsaa=4\n"
                             "fps_cap=480\nfov=-10\nmouse_sens=10\n";
    for (const auto& lang : kLanguages)
        for (const std::string& file : { std::string(), wide })
            for (int variant = 0; variant < 16; ++variant)
            for (int layout = 1; layout <= (variant & 2 ? 3 : 1); ++layout)
            {
                Load(file + "language=" + std::to_string(lang.id) + "\n");
                const bool inGame = variant & 1, pinned = variant & 4;
                Machine m = Screen(3840, 2160, inGame);
                m.padPrompts = variant & 2;
                m.padLayout = CzPadLayout(layout);
                m.padDetected = variant & 2 ? m.padLayout : CzPadLayout::Auto;
                if (variant & 8)     // everything differs from what is running
                {
                    m.runningW = inGame ? 2560 : 0;
                    m.runningH = inGame ? 1440 : 0;
                    m.runningMsaa = inGame ? 1 : 0;
                }
                if (pinned)
                    for (const char* n : { "CW_VK_RES_SCALE", "CW_VK_SWAPCHAIN_FIFO",
                                           "CW_VK_SHADOW_TIER", "CW_LANGUAGE", "CW_CROWD_LOD" })
                        Env(n, "1");
                for (int t = 0; t < int(Tab::Count); ++t)
                    for (int i = Cursor::kOnTabs; i < int(Rows(Tab(t), m).size()); ++i)
                    {
                        Cursor c;
                        c.tab = Tab(t);
                        c.row = i;
                        if ((variant & 8) && inGame)
                        {
                            c.pendingW = 3440;
                            c.pendingH = 1440;
                        }
                        c.quitAsked = (variant & 8) && !inGame && m.padPrompts;
                        const std::string name = std::string(inGame ? "panel" : "launcher") +
                            "_" + lang.name + "_tab" + std::to_string(t) +
                            (i < 0 ? "_top" : "_row" + std::to_string(i)) + "_v" + std::to_string(variant) +
                            (layout > 1 ? "_pad" + std::to_string(layout) : "") +
                            (file.empty() ? "" : "_wide");
                        if (inGame)
                            look(DrawPanel(m, c, 1280, 720), 1280, 720, name, i <= 0);
                        else
                            look(DrawLauncher(m, c, {}), kLauncherW, kLauncherH, name, i <= 0);
                    }
                for (const char* n : { "CW_VK_RES_SCALE", "CW_VK_SWAPCHAIN_FIFO",
                                       "CW_VK_SHADOW_TIER", "CW_LANGUAGE", "CW_CROWD_LOD" })
                    Env(n, nullptr);
                if (inGame)
                    continue;
                // The launcher's box in every state it can be in.
                using B = LauncherBox;
                std::vector<B> boxes = { { B::Install, "", "", "" } };
                for (const UiStr s : { UiStr::NotAPackage, UiStr::CouldNotCopy,
                                       UiStr::InstallFailed })
                    boxes.push_back({ B::Problem, UiText(s), UiText(UiStr::InstallHow),
                                      UiText(UiStr::InstallSize) });
                char line[64];
                std::snprintf(line, sizeof line, UiText(UiStr::Unpacking), 1000u, 1000u);
                for (const char* l : { UiText(UiStr::CopyingPackage), (const char*)line })
                    boxes.push_back({ B::Busy, UiText(UiStr::Installing), l, "", 0.6f });
                for (size_t b = 0; b < boxes.size(); ++b)
                    look(DrawLauncher(m, {}, boxes[b]), kLauncherW, kLauncherH,
                         std::string("box_") + lang.name + "_" + std::to_string(b) +
                             (m.padPrompts ? "_pad" + std::to_string(layout) : ""), !variant);
            }
    for (const std::string& s : bad)
        std::printf("       %s\n", s.c_str());
    // Japanese and Korean have no letters in this font, so the menus read as English.
    Load("language=2\n");
    const std::string ja = Look(Row::Subtitles, Screen(1920, 1080, false), {}).label;
    Load("language=7\n");
    Check(ja == "SUBTITLES" && ja == Look(Row::Subtitles, Screen(1920, 1080, false), {}).label,
          "Japanese and Korean fall back to English labels");
    Check(bad.empty(), std::to_string(pictures) + " pictures, " + std::to_string(bad.size()) +
          " with text or boxes that do not fit");
}

int main(int argc, char** argv)
{
    // The runtime's own log lines go to stderr; this program's results to stdout.
    g_file = fs::temp_directory_path() / "cw_settings_menu_test.txt";
    const char* dump = argc > 2 && std::string(argv[1]) == "--dump" ? argv[2] : nullptr;
    if (dump)
        fs::create_directories(dump);
    Resolution();
    Values();
    Pins();
    NextLaunch();
    Holding();
    Tabs();
    Mouse();
    Stick();
    ClosingPress();
    Layout(dump);
    std::error_code ec;
    fs::remove(g_file, ec);
    std::printf("%s (%d failed)\n", g_fail ? "FAIL" : "PASS", g_fail);
    return g_fail ? 1 : 0;
}
