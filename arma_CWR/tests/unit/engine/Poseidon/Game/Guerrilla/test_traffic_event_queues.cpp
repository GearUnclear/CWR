// The gmEvtTr* traffic event queues stay bounded (issue #155).
//
// Every other gmEvt* queue has a manager in core/scripts that drains it. The
// traffic queues have none: they are a record of recent events for tests and
// future managers, so the handlers themselves must cap them. A campaign that
// runs for hours fires these events for as long as there is road traffic, and
// the arrays are serialized into every save.
//
// The case runs the REAL handler text out of guerrilla-mode/core/init.sqs, the
// way Traffic::DispatchEvents runs it: one Execute per event with the event
// tuple in a local _this.

#include <catch2/catch_test_macros.hpp>

#include <Evaluator/express.hpp>

#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <string>
#include <vector>

namespace
{

struct CoreInit
{
    std::vector<std::string> setup;              // the queue and cap assignments
    std::map<std::string, std::string> handlers; // event name -> handler body
};

CoreInit ReadCoreInit()
{
    // TESTS_ROOT_DIR = <repo>/tests
    const std::filesystem::path path =
        std::filesystem::path(TESTS_ROOT_DIR).parent_path() / "guerrilla-mode" / "core" / "init.sqs";
    std::ifstream in(path);
    REQUIRE(in.good());

    static const std::regex kSetup(R"(^(gmEvtTr[A-Za-z]*|GM_TR_[A-Z_]+)\s*=.*)");
    static const std::regex kHandler(R"re(^gmTrafficOnEvent \["([A-Za-z]+)", \{(.*)\}\]\s*$)re");

    CoreInit init;
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        std::smatch m;
        if (std::regex_match(line, m, kHandler))
        {
            init.handlers[m[1].str()] = m[2].str();
        }
        else if (std::regex_match(line, kSetup))
        {
            init.setup.push_back(line);
        }
    }
    return init;
}

void Fire(GameState& state, const std::string& handler, int serial)
{
    GameArrayType pars;
    pars.Resize(1);
    pars[0] = static_cast<float>(serial);
    GameVarSpace local;
    state.BeginContext(&local);
    state.VarSetLocal("_this", GameValue(pars), true);
    state.Execute(handler.c_str());
    state.EndContext();
}

} // namespace

TEST_CASE("Traffic event queues stay bounded over a long campaign", "[guerrilla][missions][traffic]")
{
    const CoreInit init = ReadCoreInit();

    // event -> queue, for every traffic event that init.sqs records
    const std::map<std::string, std::string> queues = {
        {"spawned", "gmEvtTrSpawned"}, {"despawned", "gmEvtTrDespawned"}, {"commandeered", "gmEvtTrCommandeered"},
        {"arrived", "gmEvtTrArrived"}, {"parked", "gmEvtTrParked"},       {"departed", "gmEvtTrDeparted"},
        {"bailed", "gmEvtTrBailed"},   {"panicked", "gmEvtTrPanicked"},
    };
    // a ninth recording handler must be added above, and so be covered here
    // (driverKilled goes straight to the civilian ledger and records nothing)
    REQUIRE(init.handlers.size() == queues.size() + 1);
    REQUIRE(init.handlers.count("driverKilled") == 1);

    constexpr int kEvents = 1000;
    constexpr int kCeiling = 64; // generous: the point is that kEvents cannot pile up

    for (const auto& [event, queue] : queues)
    {
        INFO("event: " << event << ", queue: " << queue);
        REQUIRE(init.handlers.count(event) == 1);
        const std::string& handler = init.handlers.at(event);

        GameState state;
        state.Init();
        for (const std::string& line : init.setup)
        {
            state.Execute(line.c_str());
        }

        int largest = 0;
        for (int i = 1; i <= kEvents; ++i)
        {
            Fire(state, handler, i);

            GameValue value = state.VarGet(queue.c_str());
            REQUIRE(value.GetType() == GameArray);
            const GameArrayType& rows = value;
            // the event that just fired is always there, as the newest row
            REQUIRE(rows.Size() >= 1);
            const GameArrayType& newest = rows[rows.Size() - 1];
            REQUIRE(newest.Size() == 1);
            REQUIRE(static_cast<float>(newest[0]) == static_cast<float>(i));
            if (i <= 8)
            {
                // a short run loses nothing
                REQUIRE(rows.Size() == i);
            }
            largest = rows.Size() > largest ? rows.Size() : largest;
        }
        CHECK(largest <= kCeiling);
    }
}
