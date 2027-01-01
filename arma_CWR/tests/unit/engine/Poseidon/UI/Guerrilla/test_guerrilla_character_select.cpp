// The character-select list under the mouse (issue #143): the side header
// rows do nothing when they are pressed, held or double-clicked, while the
// arrow keys still step over them.

#include <Poseidon/UI/Guerrilla/GuerrillaCharacterSelect.hpp>
#include <Poseidon/Core/resincl.hpp>
#include <Poseidon/IO/ParamFileExt.hpp> // Res
#include <Poseidon/IO/Streams/QStream.hpp>
#include <Poseidon/Input/KeyInput.hpp>
#include <SDL3/SDL_keycode.h>
#include <catch2/catch_test_macros.hpp>
#include <string.h>
#include <vector>

namespace Poseidon
{
extern Input GInput;
}

using Poseidon::GInput;
using Poseidon::GuerrillaBodyChoice;
using Poseidon::GuerrillaCharacterSelect;

namespace
{
constexpr int kIdcCharList = 160; // GuerrillaCharacterSelect.cpp: kIdcCharList
constexpr float kRowHeight = 0.1f;

// The resource route of the display: one list, ten rows of 0.1 from the top.
const char* const kResource = "class RscDisplayGuerrillaCharacterSelect\n"
                              "{\n"
                              "    idd = 77;\n"
                              "    movingEnable = 0;\n"
                              "    class controls\n"
                              "    {\n"
                              "        class List\n"
                              "        {\n"
                              "            type = 5;\n"
                              "            idc = 160;\n"
                              "            style = 0;\n"
                              "            x = 0; y = 0; w = 1; h = 1;\n"
                              "            font = \"tahomaB24\";\n"
                              "            sizeEx = 0.05;\n"
                              "            rowHeight = 0.1;\n"
                              "            colorText[] = {1, 1, 1, 1};\n"
                              "            colorSelect[] = {1, 0, 0, 1};\n"
                              "        };\n"
                              "    };\n"
                              "};\n";

struct ResourceGuard
{
    ResourceGuard()
    {
        QIStream in(kResource, static_cast<int>(strlen(kResource)));
        Res.Parse(in);
    }
    ~ResourceGuard() { Res.Delete("RscDisplayGuerrillaCharacterSelect"); }
};

struct MouseLeftHeld
{
    MouseLeftHeld() : saved(GInput.mouse.left) { GInput.mouse.left = true; }
    ~MouseLeftHeld() { GInput.mouse.left = saved; }
    bool saved;
};

// Rows: 0 "(match outfit)", 1 WEST header, 2 and 3 WEST bodies, 4 EAST
// header, 5 EAST body.
std::vector<GuerrillaBodyChoice> Roster()
{
    return {{"SoldierWB", "WEST", "Soldier", ""},
            {"SoldierWMedic", "WEST", "Medic", ""},
            {"SoldierEB", "EAST", "Soldier", ""}};
}

float RowCentre(int row)
{
    return (row + 0.5f) * kRowHeight;
}
} // namespace

TEST_CASE("Character select: a side header is inert under the mouse", "[UI][Guerrilla][characterselect]")
{
    ResourceGuard resource;
    // currentSel: -1 opens on row 0, 1 on row 3
    for (int opening : {-1, 1})
    {
        CAPTURE(opening);
        GuerrillaCharacterSelect display(nullptr, Roster(), opening);
        auto* list = dynamic_cast<CListBox*>(display.GetCtrl(kIdcCharList));
        REQUIRE(list != nullptr);
        REQUIRE(list->GetSize() == 6);
        const int openRow = opening < 0 ? 0 : 3;
        REQUIRE(list->GetCurSel() == openRow);

        MouseLeftHeld held;
        for (int header : {1, 4})
        {
            CAPTURE(header);
            REQUIRE(list->GetValue(header) < -1);
            const float y = RowCentre(header);

            // one press, held for several frames
            list->OnLButtonDown(0.5f, y);
            for (int frame = 0; frame < 4; frame++)
            {
                CAPTURE(frame);
                list->OnMouseHold(0.5f, y);
                CHECK(list->GetCurSel() == openRow);
                CHECK(display.SelectedRosterIndex() == opening);
            }

            // the second press of a double-click, then the hold of that frame
            list->OnLButtonDblClick(0.5f, y);
            list->OnMouseHold(0.5f, y);
            CHECK(display.GetExitCode() == -1);
            CHECK(list->GetCurSel() == openRow);
            CHECK(display.SelectedRosterIndex() == opening);
        }
    }
}

TEST_CASE("Character select: body rows still select on press and confirm on double-click",
          "[UI][Guerrilla][characterselect]")
{
    ResourceGuard resource;
    GuerrillaCharacterSelect display(nullptr, Roster(), -1);
    auto* list = dynamic_cast<CListBox*>(display.GetCtrl(kIdcCharList));
    REQUIRE(list != nullptr);

    MouseLeftHeld held;
    const float y = RowCentre(5);
    list->OnLButtonDown(0.5f, y);
    list->OnMouseHold(0.5f, y);
    CHECK(list->GetCurSel() == 5);
    CHECK(display.SelectedRosterIndex() == 2);
    CHECK(display.GetExitCode() == -1);

    // dragging on over a header keeps the last body
    list->OnMouseMove(0.5f, RowCentre(4));
    CHECK(list->GetCurSel() == 5);

    list->OnLButtonDblClick(0.5f, y);
    CHECK(display.GetExitCode() == IDC_OK);
    CHECK(display.SelectedRosterIndex() == 2);
}

TEST_CASE("Character select: the arrow keys step over a side header", "[UI][Guerrilla][characterselect]")
{
    ResourceGuard resource;
    GuerrillaCharacterSelect display(nullptr, Roster(), -1);
    auto* list = dynamic_cast<CListBox*>(display.GetCtrl(kIdcCharList));
    REQUIRE(list != nullptr);

    for (int row : {2, 3, 5})
    {
        list->OnKeyDown(SDLK_DOWN, 1, 0);
        CHECK(list->GetCurSel() == row);
    }
    for (int row : {3, 2, 0})
    {
        list->OnKeyDown(SDLK_UP, 1, 0);
        CHECK(list->GetCurSel() == row);
    }
}
