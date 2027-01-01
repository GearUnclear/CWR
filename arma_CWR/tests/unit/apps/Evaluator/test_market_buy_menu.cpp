// market.sqs buy menu vs. headquarters availability (issue #161).
//
// The delivery row ("Delivery: here / to HQ") is only mounted while an HQ
// stands. The poll used to remount the buy menu only when the dealer changed
// or gmMktBuyDirty was set, and nothing set that flag when the first HQ went
// up, so a player who stayed beside the same dealer never got the row.
//
// These cases run the dealer poll and the mount / unmount blocks of the SHIPPED
// script (cut out by label, no copy). addAction, removeAction and the dealer
// reads are stubs that keep the action menu in a map.

#include <catch2/catch_test_macros.hpp>

#include <Evaluator/EvaluatorHost.hpp>
#include <Evaluator/SqsRunner.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

namespace
{

// The player's action menu: id -> label. Ids are never reused, as in the engine.
std::map<int, std::string> g_menu;
int g_nextActionId = 0;

GameValue MakeArray(std::initializer_list<GameValue> values)
{
    GameArrayType array;
    for (const GameValue& value : values)
    {
        array.Add(value);
    }
    return GameValue(array);
}

GameValue StubAddAction(const GameState*, GameValuePar, GameValuePar rhs)
{
    const GameArrayType& args = rhs;
    const int id = g_nextActionId++;
    const GameStringType label = args[0];
    g_menu[id] = static_cast<const char*>(label);
    return GameValue(static_cast<float>(id));
}

GameValue StubRemoveAction(const GameState*, GameValuePar, GameValuePar rhs)
{
    g_menu.erase(static_cast<int>(static_cast<float>(rhs)));
    return GameValue();
}

// [town, kind, pos, npc, lot]: the menu only reads the kind
GameValue StubDealer(const GameState*, GameValuePar)
{
    return MakeArray({GameValue("Town"), GameValue("WEAPON")});
}

GameValue StubDealerStock(const GameState*, GameValuePar)
{
    return MakeArray({MakeArray({GameValue("AK47"), GameValue("AK-47"), GameValue(40.0f)}),
                      MakeArray({GameValue("M16"), GameValue("M16A2"), GameValue(60.0f)})});
}

// Its own state, so the stubs never leak into the other evaluator suites. The
// player is a plain number here, which keeps clear of the mock object commands.
EvalState& MarketState()
{
    static EvaluatorHost host;
    static bool registered = false;
    EvalState& state = host.State();
    if (!registered)
    {
        state.NewOperator(GameOperator(GameScalar, "addAction", function, StubAddAction, GameScalar, GameArray));
        state.NewOperator(
            GameOperator(GameNothing, "removeAction", function, StubRemoveAction, GameScalar, GameScalar));
        state.NewFunction(GameFunction(GameArray, "gmDealer", StubDealer, GameScalar));
        state.NewFunction(GameFunction(GameArray, "gmDealerStock", StubDealerStock, GameString));
        registered = true;
    }
    return state;
}

std::string ReadMarketScript()
{
    const std::filesystem::path path =
        std::filesystem::path(TESTS_ROOT_DIR).parent_path() / "guerrilla-mode" / "core" / "scripts" / "market.sqs";
    INFO("script: " << path.string());
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// The text between two markers, both of which must exist.
std::string Cut(const std::string& text, const std::string& from, const std::string& to)
{
    INFO("from: " << from << " to: " << to);
    const size_t begin = text.find(from);
    REQUIRE(begin != std::string::npos);
    const size_t end = text.find(to, begin);
    REQUIRE(end != std::string::npos);
    return text.substr(begin, end - begin);
}

struct BuyMenu
{
    EvalState& state = MarketState();
    SqsRunner poll{"market.sqs buy menu"};

    BuyMenu()
    {
        g_menu.clear();
        g_nextActionId = 0;

        const std::string script = ReadMarketScript();
        // the dealer section of the poll, after the line that looks for a dealer
        const std::string section = Cut(script, "call GM_MKT_fnNearDealer\n", "#buyDone");
        poll.parse(section.substr(section.find('\n') + 1));
        poll.parse("#buyDone\nexit\n");
        poll.parse(Cut(script, "#addBuy\n", "#request\n"));

        for (const char* line : {"aP = 1", "gmMktBuyActs = []", "gmMktBuyActive = false", "gmMktBuyDirty = false",
                                 "gmMktDealer = -1", "gmMktDelivAct = -1", "gmMktDelivHq = false",
                                 "GM_MKT_MAX_STOCK = 8", "gmHqEstablished = false", "gmMktD = -1"})
        {
            Execute(line);
        }
    }

    void Execute(const char* statement)
    {
        INFO("statement: " << statement);
        state.Execute(statement);
        REQUIRE(state.GetLastError() == EvalOK);
    }

    void Poll() { REQUIRE(poll.run(state, GameValue(0.0f)) == 0); }

    int Rows(const std::string& prefix) const
    {
        int rows = 0;
        for (const auto& [id, label] : g_menu)
        {
            rows += label.rfind(prefix, 0) == 0 ? 1 : 0;
        }
        return rows;
    }
};

} // namespace

TEST_CASE("Buy menu gains the delivery row when the first HQ goes up beside the same dealer",
          "[sqs][guerrilla][market]")
{
    BuyMenu menu;
    menu.Execute("gmMktD = 3");
    menu.Poll();
    REQUIRE(menu.Rows("Buy ") == 2);
    REQUIRE(menu.Rows("Delivery: ") == 0);

    menu.Execute("gmHqEstablished = true");
    menu.Poll();
    REQUIRE(menu.Rows("Buy ") == 2);
    REQUIRE(menu.Rows("Delivery: here") == 1);
    REQUIRE(menu.Rows("Delivery: ") == 1);
}

TEST_CASE("Buy menu is not rebuilt while nothing changed", "[sqs][guerrilla][market]")
{
    BuyMenu menu;
    menu.Execute("gmMktD = 3");

    SECTION("no HQ") {}
    SECTION("HQ established")
    {
        menu.Execute("gmHqEstablished = true");
    }

    menu.Poll();
    const std::map<int, std::string> mounted = g_menu;
    REQUIRE_FALSE(mounted.empty());
    menu.Poll();
    menu.Poll();
    REQUIRE(g_menu == mounted);
}

TEST_CASE("Buy menu unmounts every row when the player walks away from the dealer", "[sqs][guerrilla][market]")
{
    BuyMenu menu;
    menu.Execute("gmMktD = 3");
    menu.Poll();
    menu.Execute("gmHqEstablished = true");
    menu.Poll();
    menu.Execute("gmMktD = -1");
    menu.Poll();
    REQUIRE(g_menu.empty());
}
