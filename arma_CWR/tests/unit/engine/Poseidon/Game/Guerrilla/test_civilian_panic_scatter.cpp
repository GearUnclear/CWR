// Town-panic scatter pass of guerrilla-mode/core/scripts/civilians.sqs
// (issue #122).  The shipped script lines run in the script evaluator with
// mock units, so the test reads who gets a doMove and where to.

#include <catch2/catch_test_macros.hpp>

#include <Evaluator/EvaluatorHost.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace
{

struct MoveOrder
{
    int unit;
    float x;
    float y;
};

std::vector<MoveOrder> g_orders;

constexpr float kTownX = 1000.0f;
constexpr float kTownY = 2000.0f;

GameValue RecordDoMove(const GameState*, GameValuePar unit, GameValuePar pos)
{
    const GameArrayType& to = pos;
    g_orders.push_back({getObjectId(unit), static_cast<float>(to[0]), static_cast<float>(to[1])});
    return GameValue();
}

// The engine compares objects with ==; the evaluator's mocks do not.
GameValue MockObjectEquals(const GameState*, GameValuePar lhs, GameValuePar rhs)
{
    return GameValue(getObjectId(lhs) == getObjectId(rhs));
}

GameValue MockGmZoneIndex(const GameState*, GameValuePar)
{
    return GameValue(0.0f);
}

// A zone row cut down to its first field, the town centre.
GameValue MockGmZone(const GameState*, GameValuePar)
{
    GameArrayType pos;
    pos.Add(GameValue(kTownX));
    pos.Add(GameValue(kTownY));
    pos.Add(GameValue(0.0f));
    GameArrayType zone;
    zone.Add(GameValue(pos));
    return GameValue(zone);
}

// The code lines between the #panicscatter and #panicnext labels.
std::vector<std::string> ScatterLines()
{
    const std::filesystem::path script =
        std::filesystem::path(TESTS_ROOT_DIR).parent_path() / "guerrilla-mode" / "core" / "scripts" / "civilians.sqs";
    std::ifstream in(script);
    REQUIRE(in.good());

    std::vector<std::string> lines;
    bool inside = false;
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        if (line == "#panicscatter")
        {
            inside = true;
        }
        else if (line == "#panicnext")
        {
            break;
        }
        else if (inside && !line.empty() && line[0] != ';')
        {
            lines.push_back(line);
        }
    }
    return lines;
}

} // namespace

TEST_CASE("The town panic scatters every civilian, not only the group leaders", "[guerrilla][missions][panic]")
{
    const std::vector<std::string> pass = ScatterLines();
    REQUIRE(!pass.empty());

    EvaluatorHost host;
    EvalState& state = host.State();
    state.NewOperator(GameOperator(GameNothing, "doMove", function, RecordDoMove, MockGameObject, GameArray));
    state.NewOperator(GameOperator(GameBool, "==", function, MockObjectEquals, MockGameObject, MockGameObject));
    state.NewFunction(GameFunction(GameScalar, "gmZoneIndex", MockGmZoneIndex, GameString));
    state.NewFunction(GameFunction(GameArray, "gmZone", MockGmZone, GameScalar));

    const auto run = [&state](const std::string& line)
    {
        INFO("script line: " << line);
        state.Execute(line.c_str());
        REQUIRE(state.GetLastError() == EvalOK);
    };

    // Two groups in the panicked Village (the second one intact, the first
    // down to two) and one group in a calm town.
    run("GM_PANIC_RUN_R = 200; GM_Z_POS = 0; GM_cvPn = \"Village\"");
    run("cvG1 = createGroup civilian; cvG2 = createGroup civilian; cvG3 = createGroup civilian");
    const std::vector<std::pair<std::string, std::string>> cast = {{"cva", "cvG1"}, {"cvb", "cvG1"}, {"cvc", "cvG2"},
                                                                   {"cvd", "cvG2"}, {"cve", "cvG2"}, {"cvf", "cvG3"}};
    for (const auto& [name, group] : cast)
    {
        run(name + " = createUnit [\"Civilian\", [0, 0, 0], " + group + "]");
    }
    run("GM_CIV_GROUPS = [cvG1, cvG2, cvG3]; GM_CIV_GROUP_ZONE = [\"Village\", \"Village\", \"Town\"]");
    const auto id = [&state](const char* name) { return getObjectId(state.VarGet(name)); };

    const auto scatter = [&]
    {
        g_orders.clear();
        for (const std::string& line : pass)
        {
            run(line);
        }
        std::vector<int> units;
        for (const MoveOrder& order : g_orders)
        {
            units.push_back(order.unit);
        }
        return units;
    };

    const std::vector<int> everyone = {id("cva"), id("cvb"), id("cvc"), id("cvd"), id("cve")};

    // shakedown.sqs has not run yet (exec order is not a dependency)
    REQUIRE(scatter() == everyone);

    // the run-points lie on the panic circle, one shared by each whole group
    for (const MoveOrder& order : g_orders)
    {
        const float radius = std::hypot(order.x - kTownX, order.y - kTownY);
        INFO("unit " << order.unit << " sent " << radius << " m from the town centre");
        REQUIRE(std::fabs(radius - 200.0f) < 1.0f);
    }
    REQUIRE(g_orders[0].x == g_orders[1].x);
    REQUIRE(g_orders[0].y == g_orders[1].y);
    for (size_t i = 3; i < 5; ++i)
    {
        REQUIRE(g_orders[2].x == g_orders[i].x);
        REQUIRE(g_orders[2].y == g_orders[i].y);
    }

    // seeded, no scene running
    run("GM_SHK_VICTIM = objNull");
    REQUIRE(scatter() == everyone);

    // a shakedown holds one civilian: he stays put, his neighbours run
    run("GM_SHK_VICTIM = cvd");
    REQUIRE(scatter() == std::vector<int>{id("cva"), id("cvb"), id("cvc"), id("cve")});
}
