#include <Poseidon/UI/Settings/ContextControlsConfig.hpp>

#include <Poseidon/Input/InputBinding.hpp>
#include <Poseidon/Input/InputCode.hpp>
#include <Poseidon/Input/InputDeviceConstants.hpp>
#include <Poseidon/Input/UserAction.hpp>
#include <SDL3/SDL_scancode.h>
#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "test_fixtures.hpp"

#include <array>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>

using namespace Poseidon;

TEST_CASE("Arma 3 Classic infantry reserves Q/E for lean without changing vehicle keys", "[Settings][lean]")
{
    ContextControlsConfig cfg;
    cfg.LoadDefaults();
    auto& foot = cfg.profiles[static_cast<int>(InputContext::Infantry)];
    const auto& pilot = cfg.profiles[static_cast<int>(InputContext::HeliPilot)];
    CHECK(foot.HasBinding(UALeanLeft, InputCode::Key(SDL_SCANCODE_Q)));
    CHECK(foot.HasBinding(UALeanRight, InputCode::Key(SDL_SCANCODE_E)));
    CHECK_FALSE(foot.HasBinding(UAMoveUp, InputCode::Key(SDL_SCANCODE_Q)));
    CHECK_FALSE(foot.HasBinding(UAMoveSlowForward, InputCode::Key(SDL_SCANCODE_Q)));
    CHECK_FALSE(foot.HasBinding(UAMoveFastForward, InputCode::Key(SDL_SCANCODE_E)));
    CHECK(pilot.HasBinding(UAMoveUp, InputCode::Key(SDL_SCANCODE_Q)));
    foot.Bind(UAReloadMagazine, InputCode::Key(SDL_SCANCODE_Q));
    foot.Bind(UAReloadMagazine, InputBinding(InputCode::Key(SDL_SCANCODE_E), InputCode::Key(SDL_SCANCODE_LCTRL)));
    cfg.ApplyArma3Preset();
    CHECK_FALSE(foot.HasBinding(UAReloadMagazine, InputCode::Key(SDL_SCANCODE_Q)));
    CHECK(foot.HasBinding(UAReloadMagazine, InputBinding(InputCode::Key(SDL_SCANCODE_E), InputCode::Key(SDL_SCANCODE_LCTRL))));
}

namespace
{
std::string TmpPath(const char* leaf)
{
    static std::random_device rd;
    static std::mt19937 rng(rd());
    std::uniform_int_distribution<unsigned> dist;
    auto root = std::filesystem::temp_directory_path() / ("context_controls_test_" + std::to_string(dist(rng)));
    std::filesystem::create_directories(root);
    return (root / leaf).string();
}
} // namespace

TEST_CASE("ContextControlsConfig: missing file returns false", "[Settings][ContextControlsConfig]")
{
    ContextControlsConfig cfg;
    CHECK_FALSE(cfg.Load(TmpPath("missing.cfg")));
}

TEST_CASE("Lean migration reserves bare Q/E once and preserves later remaps and clears", "[Settings][ContextControlsConfig][lean]")
{
    const int version = GENERATE(1, 2, 3, 4);
    CAPTURE(version);
    const std::string path = TmpPath("lean_migration.cfg");
    {
        std::ofstream out(path);
        out << "contextControlsVersion=" << version << ";\n"
               "ctxInfantryMoveUp[]={20};\nctxInfantryMoveSlowForward[]={20};\n"
               "ctxInfantryMoveFastForward[]={8};\nctxInfantryReloadMagazine[]={8,131078};\n"
               "ctxInfantryReloadMagazine_mod[]={224,-1};\n";
    }
    ContextControlsConfig cfg;
    REQUIRE(cfg.Load(path));
    REQUIRE(cfg.migratedOnLoad);
    auto& foot = cfg.profiles[static_cast<int>(InputContext::Infantry)];
    CHECK(foot.HasBinding(UALeanLeft, InputCode::Key(SDL_SCANCODE_Q)));
    CHECK(foot.HasBinding(UALeanRight, InputCode::Key(SDL_SCANCODE_E)));
    CHECK(foot.HasBinding(UAMoveUp, InputCode::Key(SDL_SCANCODE_PAGEUP)));
    CHECK(foot.BindingCount(UAMoveSlowForward) == 0);
    CHECK(foot.BindingCount(UAMoveFastForward) == 0);
    CHECK(foot.HasBinding(UAReloadMagazine, InputBinding(InputCode::Key(SDL_SCANCODE_E), InputCode::Key(SDL_SCANCODE_LCTRL))));
    CHECK(foot.HasBinding(UAReloadMagazine, InputCode::GamepadBtn(6)));
    foot.SetBindingEntries(UALeanLeft, {InputCode::Key(SDL_SCANCODE_H)});
    foot.ClearBindings(UALeanRight);
    REQUIRE(cfg.Save(path));
    ContextControlsConfig loaded;
    REQUIRE(loaded.Load(path));
    CHECK_FALSE(loaded.migratedOnLoad);
    CHECK(loaded.profiles[static_cast<int>(InputContext::Infantry)].GetBindingEntries(UALeanLeft) == foot.GetBindingEntries(UALeanLeft));
    CHECK(loaded.profiles[static_cast<int>(InputContext::Infantry)].BindingCount(UALeanRight) == 0);
    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: Arma 3 preset replaces customized rows and persists without losing other controls",
          "[Settings][ContextControlsConfig][Arma3Preset]")
{
    ContextControlsConfig cfg;
    const InputCode tapRmb = InputCode::FromLegacy(InputBindingTapCode(INPUT_DEVICE_MOUSE + 1));
    const InputBinding pad(InputCode::GamepadBtn(6), InputCode::GamepadBtn(4), ActivationMode::OnHold, 0.5f);
    const InputBinding move(InputCode::Key(SDL_SCANCODE_H), InputCode::Key(SDL_SCANCODE_LCTRL));
    for (InputProfile& profile : cfg.profiles)
    {
        // The real saved-profile failure: V + Mouse 5 + controller LT, no tap RMB.
        profile.SetBindingEntries(UAOptics, {InputBinding(InputCode::Key(SDL_SCANCODE_V)),
                                             InputBinding(InputCode::MouseButton(4)), pad, pad});
        profile.Bind(UAZoomTemp, InputCode::Key(SDL_SCANCODE_G));
        profile.Bind(UALockTarget, InputCode::MouseButton(1));
        profile.Bind(UAWatch, InputCode::Key(SDL_SCANCODE_T));
        profile.Bind(UARevealTarget, InputCode::Key(SDL_SCANCODE_H));
        profile.Bind(UAWatch, InputCode::GamepadPov(2));
        profile.Bind(UAMoveForward, move);
        // Populate the cached code list before replacing it.
        REQUIRE_FALSE(profile.HasBinding(UAOptics, tapRmb));
        REQUIRE(profile.GetBindings(UAOptics).size() == 4);
    }

    cfg.ApplyArma3Preset();
    cfg.ApplyArma3Preset(); // Repeated selection must not duplicate bindings.
    const std::vector<InputBinding> expectedOptics{InputBinding(tapRmb), InputBinding(InputCode::Key(SDL_SCANCODE_V)),
                                                   pad, pad};
    for (const InputProfile& profile : cfg.profiles)
    {
        CHECK(profile.GetBindingEntries(UAOptics) == expectedOptics);
        CHECK(profile.GetBindings(UAOptics)[0] == tapRmb);
        CHECK(profile.GetBindingEntries(UAZoomTemp) ==
              std::vector<InputBinding>{InputBinding(InputCode::MouseButton(1))});
        CHECK(profile.GetBindingEntries(UALockTarget) ==
              std::vector<InputBinding>{InputBinding(InputCode::Key(SDL_SCANCODE_T))});
        CHECK(profile.GetBindingEntries(UAWatch) ==
              std::vector<InputBinding>{InputBinding(InputCode::Key(SDL_SCANCODE_O)),
                                        InputBinding(InputCode::GamepadPov(2))});
        CHECK(profile.GetBindingEntries(UARevealTarget) ==
              std::vector<InputBinding>{InputBinding(InputCode::MouseButton(1))});
        CHECK(profile.GetBindingEntries(UAMoveForward) == std::vector<InputBinding>{move});
    }

    const std::string path = TmpPath("arma3_preset.cfg");
    REQUIRE(cfg.Save(path));
    ContextControlsConfig loaded;
    REQUIRE(loaded.Load(path));
    for (int c = 0; c < ContextControlsConfig::ContextCount; ++c)
        for (int a = 0; a < UAN; ++a)
            CHECK(loaded.profiles[c].GetBindingEntries(static_cast<UserAction>(a)) ==
                  cfg.profiles[c].GetBindingEntries(static_cast<UserAction>(a)));
    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: Save then Load round-trips separate context profiles",
          "[Settings][ContextControlsConfig]")
{
    const std::string path = TmpPath("context_controls.cfg");
    std::filesystem::remove(path);

    ContextControlsConfig src;
    src.profiles[(int)InputContext::Infantry].Bind(
        UAMoveForward, InputBinding(InputCode::GamepadAx(1), {}, ActivationMode::OnHold, -1.0f));
    src.profiles[(int)InputContext::CarDriver].Bind(
        UAMoveForward, InputBinding(InputCode::GamepadAx(2), InputCode::GamepadBtn(6), ActivationMode::OnHold, 0.5f));
    src.profiles[(int)InputContext::Infantry].Bind(UAFire, InputCode::Key(SDL_SCANCODE_SPACE));

    REQUIRE(src.Save(path));

    ContextControlsConfig dst;
    REQUIRE(dst.Load(path));

    const auto& infantryMove = dst.profiles[(int)InputContext::Infantry].GetBindingEntries(UAMoveForward);
    REQUIRE(infantryMove.size() == 1);
    CHECK(infantryMove[0].code == InputCode::GamepadAx(1));
    CHECK_FALSE(infantryMove[0].modifier.valid());
    CHECK(infantryMove[0].scale == -1.0f);

    const auto& carMove = dst.profiles[(int)InputContext::CarDriver].GetBindingEntries(UAMoveForward);
    REQUIRE(carMove.size() == 1);
    CHECK(carMove[0].code == InputCode::GamepadAx(2));
    CHECK(carMove[0].modifier == InputCode::GamepadBtn(6));
    CHECK(carMove[0].scale == 0.5f);

    CHECK(dst.profiles[(int)InputContext::Infantry].HasBinding(UAFire, InputCode::Key(SDL_SCANCODE_SPACE)));
    CHECK_FALSE(dst.profiles[(int)InputContext::CarDriver].HasBinding(UAFire, InputCode::Key(SDL_SCANCODE_SPACE)));

    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: Save then Load preserves an empty positional slot",
          "[Settings][ContextControlsConfig]")
{
    const std::string path = TmpPath("context_controls_empty_slot.cfg");
    std::filesystem::remove(path);

    // A cleared primary that keeps its alt: empty slot 0, a real binding in slot 1.
    // The empty placeholder must survive the round-trip so the alt does not shift
    // up into the primary on reload.
    ContextControlsConfig src;
    src.profiles[(int)InputContext::Infantry].Bind(UAMoveForward, InputBinding{});
    src.profiles[(int)InputContext::Infantry].Bind(UAMoveForward, InputCode::Key(SDL_SCANCODE_UP));

    REQUIRE(src.Save(path));

    ContextControlsConfig dst;
    REQUIRE(dst.Load(path));

    const auto& move = dst.profiles[(int)InputContext::Infantry].GetBindingEntries(UAMoveForward);
    REQUIRE(move.size() == 2);
    CHECK_FALSE(move[0].code.valid());                      // empty primary slot kept
    CHECK(move[1].code == InputCode::Key(SDL_SCANCODE_UP)); // alt still in slot 1

    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: a cleared gamepad primary survives save, reload and the Arma 3 preset",
          "[Settings][ContextControlsConfig]")
{
    const std::string path = TmpPath("context_controls_empty_gamepad_slot.cfg");
    std::filesystem::remove(path);

    const std::vector<InputBinding> cleared{InputBinding(InputCode::GamepadEmptySlot()),
                                            InputBinding(InputCode::GamepadBtn(1))};
    ContextControlsConfig src;
    src.profiles[(int)InputContext::Infantry].SetBindingEntries(UAOptics, cleared);
    REQUIRE(src.Save(path));

    ContextControlsConfig dst;
    REQUIRE(dst.Load(path));
    CHECK(dst.profiles[(int)InputContext::Infantry].GetBindingEntries(UAOptics) == cleared);

    // The preset replaces keyboard and mouse cells only.
    dst.ApplyArma3Preset();
    std::vector<InputBinding> pad;
    for (const InputBinding& binding : dst.profiles[(int)InputContext::Infantry].GetBindingEntries(UAOptics))
        if (binding.code.toLegacy() >= INPUT_DEVICE_STICK)
            pad.push_back(binding);
    CHECK(pad == cleared);

    std::filesystem::remove(path);
}

// A real, full contextControls.cfg captured from a version-2 user profile, from
// before several actions existed. Loading and copying the profiles is the path
// InputSubsystem::LoadKeys runs: listed bindings are preserved, and actions the
// file lacks are seeded with their defaults.
TEST_CASE("ContextControlsConfig: an older config keeps its bindings and defaults new actions",
          "[Settings][ContextControlsConfig]")
{
    REQUIRE_FIXTURE("cfg/contextControls_prior.cfg");

    ContextControlsConfig cfg;
    REQUIRE(cfg.Load(GET_FIXTURE("cfg/contextControls_prior.cfg")));
    CHECK(cfg.migratedOnLoad);

    // The array copy that used to fault when object files disagreed on UAN.
    std::array<InputProfile, ContextControlsConfig::ContextCount> copy = cfg.profiles;

    // Single keyboard binding.
    const auto& von = copy[(int)InputContext::Infantry].GetBindingEntries(UAVoiceOverNet);
    REQUIRE(von.size() == 1);
    CHECK(von[0].code.toLegacy() == 57);

    // Multi-binding action (keyboard + gamepad) round-trips both codes in order.
    const auto& fire = copy[(int)InputContext::Infantry].GetBindingEntries(UAFire);
    REQUIRE(fire.size() == 2);
    CHECK(fire[0].code.toLegacy() == 224);
    CHECK(fire[1].code.toLegacy() == 131079);

    // A binding in a different context, to prove per-context separation held.
    const auto& chat = copy[(int)InputContext::Chat].GetBindingEntries(UAChat);
    REQUIRE(chat.size() == 1);
    CHECK(chat[0].code.toLegacy() == 56);

    // Push-to-talk was absent from the file; migration seeds its CapsLock default.
    CHECK(
        copy[(int)InputContext::Infantry].HasBinding(UAVoiceOverNetPushToTalk, InputCode::Key(SDL_SCANCODE_CAPSLOCK)));
}

// A complete version-2 config, as the current engine writes it minus the actions
// added since (map zoom, cheat entry). It parses across every context; the actions
// it lists are kept, the ones it predates are seeded to their defaults, and a save
// then reload comes up current with the fill persisted.
TEST_CASE("ContextControlsConfig: a full version-2 config parses and migrates to 3",
          "[Settings][ContextControlsConfig]")
{
    REQUIRE_FIXTURE("cfg/contextControls_v2_full.cfg");
    const int inf = (int)InputContext::Infantry;

    ContextControlsConfig migrated;
    REQUIRE(migrated.Load(GET_FIXTURE("cfg/contextControls_v2_full.cfg")));
    CHECK(migrated.migratedOnLoad);

    // Listed v2 actions parse and keep their values.
    CHECK(migrated.profiles[inf].BindingCount(UAFire) > 0);
    CHECK(migrated.profiles[inf].HasBinding(UAVoiceOverNetPushToTalk, InputCode::Key(SDL_SCANCODE_CAPSLOCK)));
    // The Map-context optics ZoomIn (ctxMapZoomIn) is name-adjacent to the new
    // MapZoomIn action but stays its own binding.
    CHECK(migrated.profiles[(int)InputContext::Map].BindingCount(UAZoomIn) > 0);

    // Actions the file predates are seeded to their defaults, including the cheat
    // trigger's Shift + Numpad-Minus combo.
    CHECK(migrated.profiles[inf].HasBinding(UAMapZoomIn, InputCode::Key(SDL_SCANCODE_KP_PLUS)));
    CHECK(migrated.profiles[inf].HasBinding(UAMapZoomOut, InputCode::Key(SDL_SCANCODE_KP_MINUS)));
    const auto& cheat = migrated.profiles[inf].GetBindingEntries(UACheatEntry);
    REQUIRE(cheat.size() == 1);
    CHECK(cheat[0].code == InputCode::Key(SDL_SCANCODE_KP_MINUS));
    CHECK(cheat[0].modifier == InputCode::Key(SDL_SCANCODE_LSHIFT));

    // Save the modernized config and reload it: now current, no second migration,
    // seeded defaults still present.
    const std::string path = TmpPath("context_controls_v2_full_migrated.cfg");
    std::filesystem::remove(path);
    REQUIRE(migrated.Save(path));

    ContextControlsConfig reloaded;
    REQUIRE(reloaded.Load(path));
    CHECK_FALSE(reloaded.migratedOnLoad);
    CHECK(reloaded.profiles[inf].HasBinding(UAMapZoomIn, InputCode::Key(SDL_SCANCODE_KP_PLUS)));
    CHECK(reloaded.profiles[inf].HasBinding(UAVoiceOverNetPushToTalk, InputCode::Key(SDL_SCANCODE_CAPSLOCK)));

    std::filesystem::remove(path);
}

// A version-1 config, older still: it predates push-to-talk as well as the newest
// actions. Loading migrates it across the two-version gap, keeping its bindings and
// seeding every action it lacks - push-to-talk, map zoom, and cheat entry.
TEST_CASE("ContextControlsConfig: a full version-1 config parses and migrates", "[Settings][ContextControlsConfig]")
{
    REQUIRE_FIXTURE("cfg/contextControls_v1_full.cfg");
    const int inf = (int)InputContext::Infantry;

    ContextControlsConfig migrated;
    REQUIRE(migrated.Load(GET_FIXTURE("cfg/contextControls_v1_full.cfg")));
    CHECK(migrated.migratedOnLoad);

    // A listed binding is kept.
    CHECK(migrated.profiles[inf].BindingCount(UAFire) > 0);

    // Every action the file predates is seeded to its default.
    CHECK(migrated.profiles[inf].HasBinding(UAVoiceOverNetPushToTalk, InputCode::Key(SDL_SCANCODE_CAPSLOCK)));
    CHECK(migrated.profiles[inf].HasBinding(UAMapZoomIn, InputCode::Key(SDL_SCANCODE_KP_PLUS)));
    CHECK(migrated.profiles[inf].HasBinding(UAMapZoomOut, InputCode::Key(SDL_SCANCODE_KP_MINUS)));
    CHECK(migrated.profiles[inf].BindingCount(UACheatEntry) == 1);

    // Save and reload comes up current with the fill persisted.
    const std::string path = TmpPath("context_controls_v1_full_migrated.cfg");
    std::filesystem::remove(path);
    REQUIRE(migrated.Save(path));

    ContextControlsConfig reloaded;
    REQUIRE(reloaded.Load(path));
    CHECK_FALSE(reloaded.migratedOnLoad);
    CHECK(reloaded.profiles[inf].HasBinding(UAVoiceOverNetPushToTalk, InputCode::Key(SDL_SCANCODE_CAPSLOCK)));
    CHECK(reloaded.profiles[inf].HasBinding(UAMapZoomIn, InputCode::Key(SDL_SCANCODE_KP_PLUS)));

    std::filesystem::remove(path);
}

#include <Poseidon/Input/InputDeviceConstants.hpp>
#include <sstream>

namespace
{
std::string ReadAll(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

void ReplaceLine(std::string& text, const std::string& from, const std::string& to)
{
    const size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    text.replace(at, from.size(), to);
}

// Hand-write the row so duplicate codes and empty cells reach the loader
// exactly as a profile file stores them, without passing through Bind().
std::string WriteProfileRow(int version, const char* action, const std::vector<InputBinding>& bindings)
{
    const std::string path = TmpPath("serialized_row.cfg");
    std::ofstream out(path, std::ios::binary);
    out << "contextControlsVersion=" << version << ";\n";
    const std::string row = std::string("ctxInfantry") + action;
    for (int field = 0; field < 3; ++field)
    {
        out << row << (field == 1 ? "_mod" : field == 2 ? "_scale" : "") << "[]={";
        for (size_t i = 0; i < bindings.size(); ++i)
        {
            if (i > 0)
                out << ',';
            const auto& binding = bindings[i];
            if (field == 0)
                out << binding.code.toLegacy();
            else if (field == 1)
                out << (binding.modifier.valid() ? binding.modifier.toLegacy() : -1);
            else
                out << binding.scale;
        }
        out << "};\n";
    }
    out.close();
    REQUIRE(out.good());
    return path;
}
} // namespace

TEST_CASE("ContextControlsConfig: saved clears survive migration and its automatic resave",
          "[Settings][ContextControlsConfig]")
{
    const int version = GENERATE(4, 99);
    CAPTURE(version);
    const std::string path = TmpPath("cleared_bindings_migration.cfg");
    ContextControlsConfig src;
    src.LoadDefaults();
    for (auto& profile : src.profiles)
    {
        // Clearing the last visible slot in the controls UI leaves an empty
        // vector after TrimTrailingEmptySlots/RebindProfile.
        profile.ClearBindings(UAFire);
        profile.ClearBindings(UAMoveUp);
        profile.ClearBindings(UAMapZoomIn);
    }
    REQUIRE(src.Save(path));

    // Exercise both the old-version and unknown-version migration paths with
    // exactly the rows Save wrote, including its representation of clears.
    std::string text = ReadAll(path);
    ReplaceLine(text, "contextControlsVersion=5;", "contextControlsVersion=" + std::to_string(version) + ";");
    {
        std::ofstream out(path, std::ios::binary);
        out << text;
    }
    ContextControlsConfig migrated;
    REQUIRE(migrated.Load(path));
    REQUIRE(migrated.migratedOnLoad);
    for (int c = 0; c < ContextControlsConfig::ContextCount; ++c)
    {
        CAPTURE(c);
        CHECK(migrated.profiles[c].BindingCount(UAFire) == 0);
        CHECK(migrated.profiles[c].BindingCount(UAMoveUp) == 0);
        CHECK(migrated.profiles[c].BindingCount(UAMapZoomIn) == 0);
        CHECK(migrated.profiles[c].GetBindingEntries(UAMoveForward) ==
              src.profiles[c].GetBindingEntries(UAMoveForward));
    }

    // InputSubsystem::LoadKeys immediately persists a migrated profile.
    REQUIRE(migrated.Save(path));
    ContextControlsConfig reloaded;
    REQUIRE(reloaded.Load(path));
    CHECK_FALSE(reloaded.migratedOnLoad);
    for (const auto& profile : reloaded.profiles)
    {
        CHECK(profile.BindingCount(UAFire) == 0);
        CHECK(profile.BindingCount(UAMoveUp) == 0);
        CHECK(profile.BindingCount(UAMapZoomIn) == 0);
    }
    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: lean migration preserves an explicitly cleared stand-up action",
          "[Settings][ContextControlsConfig][lean]")
{
    const int version = GENERATE(1, 2, 3, 4);
    CAPTURE(version);
    const std::string path = WriteProfileRow(version, "MoveUp", {});
    ContextControlsConfig cfg;
    REQUIRE(cfg.Load(path));
    REQUIRE(cfg.migratedOnLoad);
    const auto& foot = cfg.profiles[(int)InputContext::Infantry];
    CHECK(foot.BindingCount(UAMoveUp) == 0);
    CHECK(foot.HasBinding(UALeanLeft, InputCode::Key(SDL_SCANCODE_Q)));
    CHECK(foot.HasBinding(UALeanRight, InputCode::Key(SDL_SCANCODE_E)));
    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: known legacy layouts keep omitted existing actions cleared",
          "[Settings][ContextControlsConfig]")
{
    REQUIRE_FIXTURE("cfg/contextControls_v3_full.cfg");
    const int version = GENERATE(3, 4);
    CAPTURE(version);
    // Start with the old writer's full v3 fixture, not a file produced by the
    // new Save implementation. Removing all three rows is how that writer
    // serialized an action after the user cleared its last binding.
    std::string text = ReadAll(GET_FIXTURE("cfg/contextControls_v3_full.cfg"));
    ReplaceLine(text, "contextControlsVersion=3;", "contextControlsVersion=" + std::to_string(version) + ";");
    for (const char* row : {"ctxInfantryFire", "ctxInfantryMoveUp", "ctxInfantryMapZoomIn", "ctxCarDriverFire"})
    {
        for (const char* suffix : {"[]=", "_mod[]=", "_scale[]="})
        {
            const size_t begin = text.find(std::string(row) + suffix);
            REQUIRE(begin != std::string::npos);
            const size_t end = text.find(';', begin);
            REQUIRE(end != std::string::npos);
            text.erase(begin, end - begin + 1);
        }
    }
    // The v4 variant deliberately keeps the old optics keys as a custom layout
    // and clears ZoomTemp too. Unlike v3, v4 already knew that action.
    const std::string path = TmpPath("legacy_omitted_clears.cfg");
    {
        std::ofstream out(path, std::ios::binary);
        out << text;
    }
    ContextControlsConfig migrated;
    REQUIRE(migrated.Load(path));
    REQUIRE(migrated.migratedOnLoad);
    const auto& foot = migrated.profiles[(int)InputContext::Infantry];
    CHECK(foot.BindingCount(UAFire) == 0);
    CHECK(foot.BindingCount(UAMoveUp) == 0);
    CHECK(foot.BindingCount(UAMapZoomIn) == 0);
    CHECK(migrated.profiles[(int)InputContext::CarDriver].BindingCount(UAFire) == 0);
    CHECK(migrated.profiles[(int)InputContext::Gunner].HasBinding(UAFire, InputCode::Key(SDL_SCANCODE_LCTRL)));
    CHECK(foot.HasBinding(UALeanLeft, InputCode::Key(SDL_SCANCODE_Q)));
    CHECK(foot.HasBinding(UALeanRight, InputCode::Key(SDL_SCANCODE_E)));
    CHECK(foot.HasBinding(UAZoomTemp, InputCode::MouseButton(1)) == (version == 3));
    REQUIRE(migrated.Save(path));
    ContextControlsConfig reloaded;
    REQUIRE(reloaded.Load(path));
    CHECK_FALSE(reloaded.migratedOnLoad);
    for (int c = 0; c < ContextControlsConfig::ContextCount; ++c)
        for (int a = 0; a < UAN; ++a)
        {
            CAPTURE(c, a);
            CHECK(reloaded.profiles[c].GetBindingEntries(static_cast<UserAction>(a)) ==
                  migrated.profiles[c].GetBindingEntries(static_cast<UserAction>(a)));
        }
    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: lean fallback counts live bindings rather than positional slots",
          "[Settings][ContextControlsConfig][lean]")
{
    const int version = GENERATE(1, 2, 3, 4);
    CAPTURE(version);
    const InputBinding empty;
    const InputBinding q(InputCode::Key(SDL_SCANCODE_Q));
    const InputBinding custom(InputCode::Key(SDL_SCANCODE_H));
    const InputBinding modified(InputCode::Key(SDL_SCANCODE_Q), InputCode::Key(SDL_SCANCODE_LCTRL));
    const InputBinding pad(InputCode::GamepadBtn(6), InputCode::GamepadBtn(4), ActivationMode::OnHold, 0.5f);
    std::vector<InputBinding> bindings;
    std::vector<InputBinding> expected;
    SECTION("empty primary with Q alternate needs PageUp")
    {
        bindings = {empty, q};
        expected = {empty, InputCode::Key(SDL_SCANCODE_PAGEUP)};
    }
    SECTION("empty slot alone stays cleared") { bindings = expected = {empty}; }
    SECTION("custom keyboard binding stays unchanged") { bindings = expected = {empty, custom}; }
    SECTION("modified Q stays unchanged") { bindings = expected = {empty, modified}; }
    SECTION("controller binding stays unchanged") { bindings = expected = {empty, pad}; }
    SECTION("surviving keyboard alternate prevents fallback")
    {
        bindings = {empty, q, custom};
        expected = {empty, custom};
    }
    SECTION("surviving controller alternate prevents fallback")
    {
        bindings = {empty, q, pad};
        expected = {empty, pad};
    }
    const std::string path = WriteProfileRow(version, "MoveUp", bindings);
    ContextControlsConfig cfg;
    REQUIRE(cfg.Load(path));
    CHECK(cfg.profiles[(int)InputContext::Infantry].GetBindingEntries(UAMoveUp) == expected);
    std::filesystem::remove(path);
}

// A version-3 file written by the pre-Arma-3-right-mouse build: Optics = V +
// Numpad 0, LockTarget = RMB, Watch = T, no ZoomTemp.  Loading must rewrite the
// three pristine KB&M defaults to their v4 values (keeping the gamepad entries
// that share the same array), seed ZoomTemp, and leave everything else alone.
TEST_CASE("ContextControlsConfig: a full version-3 config migrates to 4", "[Settings][ContextControlsConfig]")
{
    REQUIRE_FIXTURE("cfg/contextControls_v3_full.cfg");
    const int inf = (int)InputContext::Infantry;
    const InputCode tapRmb = InputCode::FromLegacy(InputBindingTapCode(INPUT_DEVICE_MOUSE + 1));
    const InputCode rmb = InputCode::MouseButton(1);

    ContextControlsConfig migrated;
    REQUIRE(migrated.Load(GET_FIXTURE("cfg/contextControls_v3_full.cfg")));
    CHECK(migrated.migratedOnLoad);

    const auto& optics = migrated.profiles[inf].GetBindingEntries(UAOptics);
    REQUIRE(optics.size() == 3);
    CHECK(optics[0].code == tapRmb);
    CHECK(optics[1].code == InputCode::Key(SDL_SCANCODE_V));
    CHECK(optics[2].code == InputCode::GamepadBtn(6)); // LT, preserved from the v3 array
    CHECK_FALSE(migrated.profiles[inf].HasBinding(UAOptics, InputCode::Key(SDL_SCANCODE_KP_0)));

    const auto& lock = migrated.profiles[inf].GetBindingEntries(UALockTarget);
    REQUIRE(lock.size() == 1);
    CHECK(lock[0].code == InputCode::Key(SDL_SCANCODE_T));

    const auto& reveal = migrated.profiles[inf].GetBindingEntries(UARevealTarget);
    REQUIRE(reveal.size() == 1);
    CHECK(reveal[0].code == rmb);

    const auto& watch = migrated.profiles[inf].GetBindingEntries(UAWatch);
    REQUIRE(watch.size() == 2);
    CHECK(watch[0].code == InputCode::Key(SDL_SCANCODE_O));
    CHECK(watch[1].code == InputCode::GamepadPov(2));

    const auto& zoomTemp = migrated.profiles[inf].GetBindingEntries(UAZoomTemp);
    REQUIRE(zoomTemp.size() == 1);
    CHECK(zoomTemp[0].code == rmb);

    // A context without the gamepad entries migrates to the bare KB&M list.
    const auto& carOptics = migrated.profiles[(int)InputContext::CarDriver].GetBindingEntries(UAOptics);
    REQUIRE(carOptics.size() == 2);
    CHECK(carOptics[0].code == tapRmb);
    CHECK(carOptics[1].code == InputCode::Key(SDL_SCANCODE_V));

    // Untouched v3 rows keep their values.
    CHECK(migrated.profiles[inf].HasBinding(UAFire, InputCode::Key(SDL_SCANCODE_LCTRL)));
    CHECK(migrated.profiles[inf].HasBinding(UAVoiceOverNetPushToTalk, InputCode::Key(SDL_SCANCODE_CAPSLOCK)));

    // Save, reload: now current, no second migration, the tap flag persisted.
    const std::string path = TmpPath("context_controls_v3_full_migrated.cfg");
    std::filesystem::remove(path);
    REQUIRE(migrated.Save(path));
    const std::string saved = ReadAll(path);
    CHECK(saved.find("contextControlsVersion=5;") != std::string::npos);
    CHECK(saved.find("ctxInfantryOptics[]={81921,25,131078};") != std::string::npos);
    CHECK(saved.find("ctxInfantryLockTarget[]={23};") != std::string::npos);
    CHECK(saved.find("ctxInfantryWatch[]={18,262146};") != std::string::npos);
    CHECK(saved.find("ctxInfantryZoomTemp[]={65537};") != std::string::npos);

    ContextControlsConfig reloaded;
    REQUIRE(reloaded.Load(path));
    CHECK_FALSE(reloaded.migratedOnLoad);
    const auto& reOptics = reloaded.profiles[inf].GetBindingEntries(UAOptics);
    REQUIRE(reOptics.size() == 3);
    CHECK(reOptics[0].code == tapRmb);
    CHECK(reloaded.profiles[inf].HasBinding(UALockTarget, InputCode::Key(SDL_SCANCODE_T)));
    CHECK(reloaded.profiles[inf].HasBinding(UAWatch, InputCode::Key(SDL_SCANCODE_O)));
    CHECK(reloaded.profiles[inf].HasBinding(UAZoomTemp, rmb));

    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: customized v3 rows are left alone by the v4 rewrite",
          "[Settings][ContextControlsConfig]")
{
    REQUIRE_FIXTURE("cfg/contextControls_v3_full.cfg");
    const int inf = (int)InputContext::Infantry;

    // The user had rebound Infantry Optics to C (+ Numpad 0, + LT) and
    // Infantry LockTarget to H; both are non-default and must survive.
    std::string text = ReadAll(GET_FIXTURE("cfg/contextControls_v3_full.cfg"));
    ReplaceLine(text, "ctxInfantryOptics[]={25,98,131078};", "ctxInfantryOptics[]={6,98,131078};");
    ReplaceLine(text, "ctxInfantryLockTarget[]={65537};", "ctxInfantryLockTarget[]={11};");

    const std::string path = TmpPath("context_controls_v3_customized.cfg");
    {
        std::ofstream out(path, std::ios::binary);
        out << text;
    }

    ContextControlsConfig cfg;
    REQUIRE(cfg.Load(path));
    CHECK(cfg.migratedOnLoad);

    const auto& optics = cfg.profiles[inf].GetBindingEntries(UAOptics);
    REQUIRE(optics.size() == 3);
    CHECK(optics[0].code == InputCode::Key(SDL_SCANCODE_C));
    CHECK(optics[1].code == InputCode::Key(SDL_SCANCODE_KP_0));
    CHECK(optics[2].code == InputCode::GamepadBtn(6));

    const auto& lock = cfg.profiles[inf].GetBindingEntries(UALockTarget);
    REQUIRE(lock.size() == 1);
    CHECK(lock[0].code == InputCode::Key(SDL_SCANCODE_H));

    // Pristine rows elsewhere still migrate, and ZoomTemp is still seeded.
    CHECK(cfg.profiles[inf].HasBinding(UAWatch, InputCode::Key(SDL_SCANCODE_O)));
    const auto& carOptics = cfg.profiles[(int)InputContext::CarDriver].GetBindingEntries(UAOptics);
    REQUIRE(carOptics.size() == 2);
    CHECK(carOptics[0].code == InputCode::FromLegacy(InputBindingTapCode(INPUT_DEVICE_MOUSE + 1)));
    CHECK(cfg.profiles[inf].HasBinding(UAZoomTemp, InputCode::MouseButton(1)));

    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: a v3 row with a modifier or an empty slot counts as customized",
          "[Settings][ContextControlsConfig]")
{
    REQUIRE_FIXTURE("cfg/contextControls_v3_full.cfg");
    const int inf = (int)InputContext::Infantry;

    std::string text = ReadAll(GET_FIXTURE("cfg/contextControls_v3_full.cfg"));
    // Watch = Shift+T (modifier), LockTarget = [empty, RMB] (cleared primary).
    ReplaceLine(text, "ctxInfantryWatch_mod[]={-1,-1};", "ctxInfantryWatch_mod[]={225,-1};");
    ReplaceLine(text, "ctxInfantryLockTarget[]={65537};", "ctxInfantryLockTarget[]={0,65537};");
    ReplaceLine(text, "ctxInfantryLockTarget_mod[]={-1};", "ctxInfantryLockTarget_mod[]={-1,-1};");
    ReplaceLine(text, "ctxInfantryLockTarget_scale[]={1.000000};",
                "ctxInfantryLockTarget_scale[]={1.000000,1.000000};");

    const std::string path = TmpPath("context_controls_v3_modified.cfg");
    {
        std::ofstream out(path, std::ios::binary);
        out << text;
    }

    ContextControlsConfig cfg;
    REQUIRE(cfg.Load(path));

    const auto& watch = cfg.profiles[inf].GetBindingEntries(UAWatch);
    REQUIRE(watch.size() == 2);
    CHECK(watch[0].code == InputCode::Key(SDL_SCANCODE_T));
    CHECK(watch[0].modifier == InputCode::Key(SDL_SCANCODE_LSHIFT));

    const auto& lock = cfg.profiles[inf].GetBindingEntries(UALockTarget);
    REQUIRE(lock.size() == 2);
    CHECK_FALSE(lock[0].code.valid());
    CHECK(lock[1].code == InputCode::MouseButton(1));

    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: a file newer than the build is treated as unknown layout",
          "[Settings][ContextControlsConfig]")
{
    // An experimental build once wrote version 5 with a v3 layout to a real
    // profile.  A version above ours must not freeze that layout in place: seed
    // the missing actions, apply the equality-gated rewrite, and re-save at our
    // version so the next boot is a plain current-version load.
    REQUIRE_FIXTURE("cfg/contextControls_v3_full.cfg");
    const int inf = (int)InputContext::Infantry;

    std::string text = ReadAll(GET_FIXTURE("cfg/contextControls_v3_full.cfg"));
    ReplaceLine(text, "contextControlsVersion=3;", "contextControlsVersion=99;");
    // Keep one customised row to prove the gate still protects it.
    ReplaceLine(text, "ctxInfantryOptics[]={25,98,131078};", "ctxInfantryOptics[]={25,65540,131078};");

    const std::string path = TmpPath("context_controls_newer_than_build.cfg");
    {
        std::ofstream out(path, std::ios::binary);
        out << text;
    }

    ContextControlsConfig cfg;
    REQUIRE(cfg.Load(path));
    CHECK(cfg.migratedOnLoad);
    CHECK(cfg.profiles[inf].HasBinding(UALockTarget, InputCode::Key(SDL_SCANCODE_T)));
    CHECK(cfg.profiles[inf].HasBinding(UAWatch, InputCode::Key(SDL_SCANCODE_O)));
    CHECK(cfg.profiles[inf].HasBinding(UAZoomTemp, InputCode::MouseButton(1)));
    const auto& optics = cfg.profiles[inf].GetBindingEntries(UAOptics);
    REQUIRE(optics.size() == 3);
    CHECK(optics[0].code == InputCode::Key(SDL_SCANCODE_V));
    CHECK(optics[1].code == InputCode::MouseButton(4));

    REQUIRE(cfg.Save(path));
    CHECK(ReadAll(path).find("contextControlsVersion=5;") != std::string::npos);
    ContextControlsConfig reloaded;
    REQUIRE(reloaded.Load(path));
    CHECK_FALSE(reloaded.migratedOnLoad);
    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: migration preserves every customized serialized slot",
          "[Settings][ContextControlsConfig]")
{
    const int version = GENERATE(3, 99);
    CAPTURE(version);
    UserAction action = UAOptics;
    const char* name = "Optics";
    std::vector<InputBinding> bindings{InputCode::Key(SDL_SCANCODE_V), InputCode::Key(SDL_SCANCODE_KP_0)};

    SECTION("reordered defaults")
    {
        std::reverse(bindings.begin(), bindings.end());
    }
    SECTION("duplicate default key")
    {
        bindings.insert(bindings.begin(), bindings.front());
    }
    SECTION("additional key")
    {
        bindings.emplace_back(InputCode::Key(SDL_SCANCODE_C));
    }
    SECTION("missing secondary")
    {
        bindings.pop_back();
    }
    SECTION("modifier on a default key")
    {
        bindings[0].modifier = InputCode::Key(SDL_SCANCODE_LSHIFT);
    }
    SECTION("non-default scale")
    {
        bindings[1].scale = 0.5f;
    }
    SECTION("tap flag on a default key")
    {
        bindings[0].code = InputCode::FromLegacy(InputBindingTapCode(SDL_SCANCODE_V));
    }
    SECTION("cleared primary")
    {
        bindings[0] = InputBinding{};
    }
    SECTION("multiple empty positional cells")
    {
        bindings.insert(bindings.begin(), 2, InputBinding{});
    }
    SECTION("explicitly unbound row")
    {
        bindings.clear();
    }
    SECTION("duplicate watch key")
    {
        action = UAWatch;
        name = "Watch";
        bindings.assign(2, InputCode::Key(SDL_SCANCODE_T));
    }
    SECTION("duplicate lock target mouse button")
    {
        action = UALockTarget;
        name = "LockTarget";
        bindings.assign(2, InputCode::MouseButton(1));
    }

    const std::string path = WriteProfileRow(version, name, bindings);
    ContextControlsConfig cfg;
    REQUIRE(cfg.Load(path));
    CHECK(cfg.migratedOnLoad);
    CHECK(cfg.profiles[(int)InputContext::Infantry].GetBindingEntries(action) == bindings);
    CHECK(cfg.profiles[(int)InputContext::Infantry].HasBinding(UAZoomTemp, InputCode::MouseButton(1)));

    REQUIRE(cfg.Save(path));
    CHECK(ReadAll(path).find("contextControlsVersion=5;") != std::string::npos);
    ContextControlsConfig reloaded;
    REQUIRE(reloaded.Load(path));
    CHECK_FALSE(reloaded.migratedOnLoad);
    CHECK(reloaded.profiles[(int)InputContext::Infantry].GetBindingEntries(action) == bindings);
    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: migration preserves interleaved gamepad entries in order",
          "[Settings][ContextControlsConfig]")
{
    const int version = GENERATE(3, 99);
    CAPTURE(version);
    const std::vector<InputBinding> gamepad{
        InputBinding(InputCode::GamepadAx(1), InputCode::GamepadBtn(4), ActivationMode::OnHold, -0.5f),
        InputBinding(InputCode::GamepadBtn(6)),
        InputBinding(InputCode::GamepadBtn(6)), // Identical serialized entries must both survive.
        InputBinding(InputCode::GamepadPov(2), InputCode::Key(SDL_SCANCODE_LSHIFT))};
    const std::vector<InputBinding> original{gamepad[0], InputCode::Key(SDL_SCANCODE_V),
                                             gamepad[1], InputCode::Key(SDL_SCANCODE_KP_0),
                                             gamepad[2], gamepad[3]};
    std::vector<InputBinding> expected{InputCode::FromLegacy(InputBindingTapCode(INPUT_DEVICE_MOUSE + 1)),
                                       InputCode::Key(SDL_SCANCODE_V)};
    expected.insert(expected.end(), gamepad.begin(), gamepad.end());

    const std::string path = WriteProfileRow(version, "Optics", original);
    ContextControlsConfig cfg;
    REQUIRE(cfg.Load(path));
    CHECK(cfg.migratedOnLoad);
    CHECK(cfg.profiles[(int)InputContext::Infantry].GetBindingEntries(UAOptics) == expected);

    REQUIRE(cfg.Save(path));
    ContextControlsConfig reloaded;
    REQUIRE(reloaded.Load(path));
    CHECK_FALSE(reloaded.migratedOnLoad);
    CHECK(reloaded.profiles[(int)InputContext::Infantry].GetBindingEntries(UAOptics) == expected);
    std::filesystem::remove(path);
}

TEST_CASE("ContextControlsConfig: a current version never rewrites old defaults or seeds missing rows",
          "[Settings][ContextControlsConfig]")
{
    const std::vector<InputBinding> bindings{InputCode::Key(SDL_SCANCODE_V), InputCode::Key(SDL_SCANCODE_KP_0)};
    const std::string path = WriteProfileRow(5, "Optics", bindings);
    ContextControlsConfig cfg;
    REQUIRE(cfg.Load(path));
    CHECK_FALSE(cfg.migratedOnLoad);
    CHECK(cfg.profiles[(int)InputContext::Infantry].GetBindingEntries(UAOptics) == bindings);
    CHECK(cfg.profiles[(int)InputContext::Infantry].BindingCount(UAZoomTemp) == 0);
    std::filesystem::remove(path);
}
