// triLBSetCurSel must report what the list really did (issue #144). Both list
// widgets clamp a negative row to row 0, so a "clear" request with row -1 used
// to select the first row and still return true.

#include <Poseidon/UI/Controls/UIControls.hpp>
#include <Poseidon/Core/resincl.hpp>
#include <Poseidon/IO/ParamFile/ParamFile.hpp>
#include <Poseidon/IO/Streams/QStream.hpp>
#include <catch2/catch_test_macros.hpp>
#include <string.h>
#include <vector>

// GameStateExtTest.cpp: the selection half of the triLBSetCurSel verb.
bool TriSetListBoxCurSel(CListBoxContainer& box, int idc, int row);

namespace
{
constexpr int kIdc = 101;

// Numbers only: no evaluator is needed to read the class.
const char* const kListResource = "class List\n"
                                  "{\n"
                                  "    style = 0;\n"
                                  "    x = 0; y = 0; w = 1; h = 1;\n"
                                  "    angle = 0;\n"
                                  "    font = \"tahomaB24\";\n"
                                  "    size = 0.1;\n"
                                  "    sizeEx = 0.1;\n"
                                  "    rowHeight = 0.1;\n"
                                  "    rows = 10;\n"
                                  "    colorText[] = {1, 1, 1, 1};\n"
                                  "    colorSelect[] = {1, 1, 1, 1};\n"
                                  "    colorSelectBackground[] = {0, 0, 0, 1};\n"
                                  "};\n";

class RecordingDisplay : public ControlsContainer
{
  public:
    RecordingDisplay() : ControlsContainer(nullptr) {}
    void OnLBSelChanged(int idc, int curSel) override
    {
        REQUIRE(idc == kIdc);
        events.push_back(curSel);
    }
    std::vector<int> events;
};

template <class ListBox>
void CheckSetCurSel()
{
    Poseidon::ParamFile pf;
    QIStream in(kListResource, static_cast<int>(strlen(kListResource)));
    pf.Parse(in);

    RecordingDisplay display;
    ListBox list(&display, kIdc, pf >> "List");

    list.AddString("first");
    list.AddString("second");
    list.AddString("third");

    REQUIRE(TriSetListBoxCurSel(list, kIdc, 2));
    REQUIRE(list.GetCurSel() == 2);
    REQUIRE(display.events == std::vector<int>{2});

    // rows that do not exist: refused, selection kept, display not told
    for (int row : {-1, -2, 3})
    {
        CAPTURE(row);
        CHECK_FALSE(TriSetListBoxCurSel(list, kIdc, row));
        CHECK(list.GetCurSel() == 2);
        CHECK(display.events == std::vector<int>{2});
    }

    // row 0 stays reachable, by asking for it
    CHECK(TriSetListBoxCurSel(list, kIdc, 0));
    CHECK(list.GetCurSel() == 0);

    // an empty list has no row to select
    list.RemoveAll();
    display.events.clear();
    CHECK_FALSE(TriSetListBoxCurSel(list, kIdc, 0));
    CHECK_FALSE(TriSetListBoxCurSel(list, kIdc, -1));
    CHECK(display.events.empty());
}
} // namespace

TEST_CASE("triLBSetCurSel refuses rows a 2D list box does not have", "[ui][controls][tri][triLBSetCurSel]")
{
    CheckSetCurSel<CListBox>();
}

TEST_CASE("triLBSetCurSel refuses rows a 3D list box does not have", "[ui][controls][tri][triLBSetCurSel]")
{
    CheckSetCurSel<C3DListBox>();
}
