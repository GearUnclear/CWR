// Showcase alert chapter: the stand-down wait and the verdict (issue #120).
//
// Runs the real tail of showcase/chapters/alert.sqs, from the stand-down wait to
// the end. SqsRunner does not advance time, so every "~1" is replaced with a
// counter that turns the zone GREEN or clears the QRF during a chosen wait.
// gmZoneAlert needs a world, so the zone alert is read from a variable instead.

#include <catch2/catch_test_macros.hpp>
#include "eval_fixture.hpp"
#include <Evaluator/SqsRunner.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace
{

constexpr int kWaits = 60;
constexpr int kNever = -1;

// Everything from the counter reset before #cwait to the end of the chapter.
std::string StandDownAndVerdict()
{
    const std::filesystem::path script = std::filesystem::path(TESTS_ROOT_DIR).parent_path() / "guerrilla-mode" /
                                         "mission" / "Showcase.Abel" / "showcase" / "chapters" / "alert.sqs";
    std::ifstream in(script);
    REQUIRE(in.good());

    const std::string alertCall = "(gmZoneAlert SC_OUT)";
    std::string block;
    std::string line;
    bool cleanup = false;
    bool inside = false;
    bool sawWait = false;
    bool sawAlert = false;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        cleanup = cleanup || line == "#cleanup";
        inside = inside || (cleanup && line == "SC_cW = 0");
        if (!inside)
        {
            continue;
        }
        if (line == "~1")
        {
            sawWait = true;
            block += "TST_waits = TST_waits + 1\n"
                     "? TST_waits == TST_greenAt : TST_alert = 0\n"
                     "? TST_waits == TST_qrfGoneAt : GM_QRF_ACTIVE = false\n";
            continue;
        }
        for (size_t at = line.find(alertCall); at != std::string::npos; at = line.find(alertCall))
        {
            sawAlert = true;
            line.replace(at, alertCall.size(), "TST_alert");
        }
        block += line + "\n";
    }
    REQUIRE(sawWait);
    REQUIRE(sawAlert);
    return block;
}

// greenAt / qrfGoneAt: 0 = already so before the first check, N = during wait N,
// kNever = not within the wait.
struct Stage
{
    bool red = true;
    bool qrf = true;
    int greenAt = 0;
    int qrfGoneAt = 0;
};

struct Outcome
{
    std::string result;
    int reports = 0;
    int waits = 0;
};

Outcome RunTail(const Stage& stage)
{
    EvalFixture f;
    std::ostringstream script;
    script << std::boolalpha << "SC_cRed = " << stage.red << "\n"
           << "SC_cQrf = " << stage.qrf << "\n"
           << "TST_alert = " << (stage.greenAt == 0 ? 0 : 2) << "\n"
           << "GM_QRF_ACTIVE = " << (stage.qrfGoneAt != 0) << "\n"
           << "TST_greenAt = " << stage.greenAt << "\n"
           << "TST_qrfGoneAt = " << stage.qrfGoneAt << "\n"
           << "TST_waits = 0\n"
           << "TST_reports = 0\n"
           << "TST_result = \"NONE\"\n"
           << "SC_fnSay = {}\n"
           << "SC_fnShield = {}\n"
           << "SC_fnDone = {TST_result = _this select 0; TST_reports = TST_reports + 1}\n"
           << StandDownAndVerdict();

    SqsRunner runner("alert_verdict");
    runner.parse(script.str());
    REQUIRE(runner.run(f.state(), GameValue()) == 0);

    Outcome out;
    const GameValue result = f.state().VarGet("TST_result");
    const GameValue reports = f.state().VarGet("TST_reports");
    const GameValue waits = f.state().VarGet("TST_waits");
    out.result = static_cast<const char*>(static_cast<GameStringType>(result));
    out.reports = static_cast<int>(static_cast<float>(reports));
    out.waits = static_cast<int>(static_cast<float>(waits));
    return out;
}

} // namespace

TEST_CASE("Showcase alert: RED and a QRF without a stand-down is a FAIL", "[sqs][showcase]")
{
    Stage stage;
    SECTION("the zone never gets back to GREEN")
    {
        stage.greenAt = kNever;
    }
    SECTION("the QRF never stands down")
    {
        stage.qrfGoneAt = kNever;
    }
    SECTION("neither happens")
    {
        stage.greenAt = kNever;
        stage.qrfGoneAt = kNever;
    }
    const Outcome out = RunTail(stage);
    CHECK(out.result == "FAIL");
    CHECK(out.reports == 1);
    CHECK(out.waits == kWaits);
}

TEST_CASE("Showcase alert: the full lifecycle is a PASS", "[sqs][showcase]")
{
    Stage stage;
    SECTION("calm before the first check") {}
    SECTION("GREEN first, the QRF a little later")
    {
        stage.greenAt = 2;
        stage.qrfGoneAt = 7;
    }
    SECTION("calm during the last wait")
    {
        stage.greenAt = kWaits;
        stage.qrfGoneAt = kWaits;
    }
    const Outcome out = RunTail(stage);
    CHECK(out.result == "PASS");
    CHECK(out.reports == 1);
    CHECK(out.waits == stage.qrfGoneAt);
}

TEST_CASE("Showcase alert: a clean stand-down does not hide an earlier miss", "[sqs][showcase]")
{
    Stage stage;
    stage.qrf = false;
    SECTION("RED without a QRF") {}
    SECTION("RED never reached")
    {
        stage.red = false;
    }
    const Outcome out = RunTail(stage);
    CHECK(out.result == "FAIL");
    CHECK(out.reports == 1);
}
