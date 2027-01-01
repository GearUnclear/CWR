// Qrf.Abel HUD vs. the core QRF manager: fallback or normal arrival (issue #154).
//
// hud.sqs used to guess the insertion fallback from how far the squad jumped
// between two polls (more than 160 m), while qrf.sqs fires it from anywhere
// outside the 100 m arrival radius. A squad stalled 100 to 160 m out was
// teleported in and then announced as a normal arrival. qrf.sqs now publishes
// GM_QRF_INSERTED and the HUD reads it.
//
// These cases run the decision lines of the two SHIPPED scripts (no copies).
// Only the lines that need a live squad are left out: the teleport itself is
// staged by giving the HUD the leader's distance before and after it.

#include <catch2/catch_test_macros.hpp>

#include "eval_fixture.hpp"
#include <Evaluator/SqsRunner.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace
{

SqsRunner LoadScript(const std::string& relative)
{
    const std::filesystem::path path =
        std::filesystem::path(TESTS_ROOT_DIR).parent_path() / "guerrilla-mode" / relative;
    INFO("script: " << path.string());
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    SqsRunner script(relative);
    script.parse(std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()));
    return script;
}

size_t LabelLine(const SqsRunner& script, const std::string& name)
{
    for (const SqsLabel& label : script.labels())
    {
        if (label.name == name)
        {
            return static_cast<size_t>(label.line);
        }
    }
    FAIL("label not found: " << name);
    return 0;
}

bool StartsWith(const std::string& text, const std::string& prefix)
{
    return text.rfind(prefix, 0) == 0;
}

// Plain state writes of the manager, e.g. "GM_QRF_TIMER = GM_QRF_TIMER + ...".
bool IsStateWrite(const SqsLine& line, const std::string& variable)
{
    return line.condition.empty() && StartsWith(line.statement, variable + " ");
}

struct QrfScripts
{
    EvalFixture fixture;
    SqsRunner qrf = LoadScript("core/scripts/qrf.sqs");
    SqsRunner hud = LoadScript("mission/Qrf.Abel/hud.sqs");

    EvalState& state() { return fixture.state(); }

    void Execute(const std::string& statement)
    {
        INFO("statement: " << statement);
        state().Execute(statement.c_str());
        REQUIRE(state().GetLastError() == EvalOK);
    }

    bool Check(const std::string& condition)
    {
        INFO("condition: " << condition);
        const bool result = state().EvaluateBool(condition.c_str());
        REQUIRE(state().GetLastError() == EvalOK);
        return result;
    }

    // The tunables and the state a launch leaves behind, from the script itself.
    void Launch()
    {
        for (const SqsLine& line : qrf.lines())
        {
            if (IsStateWrite(line, "GM_QRF_TICK") || IsStateWrite(line, "GM_QRF_MAXTRAVEL") ||
                IsStateWrite(line, "GM_QRF_ARRIVE"))
            {
                Execute(line.statement);
            }
        }
        const size_t end = LabelLine(qrf, "qrfManage");
        for (size_t i = LabelLine(qrf, "qrfLaunch"); i < end; ++i)
        {
            const SqsLine& line = qrf.lines()[i];
            if (IsStateWrite(line, "GM_QRF_TIMER") || IsStateWrite(line, "GM_QRF_INSERTED"))
            {
                Execute(line.statement);
            }
        }
        Execute("QRF_hArr = false");
        Execute("QRF_hPrevD = 99999");
    }

    // One #qrfManage pass with the leader `distance` metres from the zone.
    // True when the pass fell through to the insertion fallback.
    bool ManagerTick(float distance)
    {
        state().VarSet("GM_QRF_D", GameValue(distance));
        const size_t end = LabelLine(qrf, "qrfStandDown");
        bool sawArrivalCheck = false;
        for (size_t i = LabelLine(qrf, "qrfManage"); i < end; ++i)
        {
            const SqsLine& line = qrf.lines()[i];
            // everything above the arrival check needs the live zone table
            sawArrivalCheck = sawArrivalCheck || StartsWith(line.condition, "GM_QRF_D ");
            if (!sawArrivalCheck)
            {
                continue;
            }
            if (!line.condition.empty())
            {
                if (Check(line.condition))
                {
                    return false; // goto "loopTail"
                }
            }
            else if (IsStateWrite(line, "GM_QRF_TIMER") || IsStateWrite(line, "GM_QRF_INSERTED"))
            {
                Execute(line.statement);
            }
        }
        REQUIRE(sawArrivalCheck);
        return true;
    }

    // One HUD poll: the edge label it jumps to, or "" when it reports nothing.
    std::string HudPoll(float distance)
    {
        state().VarSet("QRF_hD", GameValue(distance));
        std::string edge;
        size_t edges = 0;
        for (const SqsLine& line : hud.lines())
        {
            for (const char* name : {"inserted", "arrived"})
            {
                if (line.statement.find(std::string("goto \"") + name + "\"") == std::string::npos)
                {
                    continue;
                }
                ++edges;
                if (edge.empty() && Check(line.condition))
                {
                    edge = name;
                }
            }
        }
        REQUIRE(edges == 2);
        if (!edge.empty())
        {
            Execute("QRF_hArr = true");
        }
        // what the pre-fix script remembered between polls; harmless otherwise
        Execute("QRF_hPrevD = QRF_hD");
        return edge;
    }

    // Hold the squad at `distance` until the manager gives up on pathing.
    void StallUntilFallback(float distance)
    {
        for (int tick = 0; tick < 1000; ++tick)
        {
            if (ManagerTick(distance))
            {
                return;
            }
            REQUIRE(HudPoll(distance).empty());
        }
        FAIL("the insertion fallback never fired");
    }
};

} // namespace

TEST_CASE("QRF HUD reports the insertion fallback from any stall distance", "[sqs][guerrilla][qrf]")
{
    // 101 to 160 m is the band the old distance-jump guess missed
    for (const float stalledAt : {101.0f, 130.0f, 160.0f, 161.0f, 600.0f})
    {
        INFO("stalled at " << stalledAt << " m");
        QrfScripts scripts;
        scripts.Launch();
        scripts.StallUntilFallback(stalledAt);
        REQUIRE(scripts.HudPoll(40.0f) == "inserted");
        // latched: the next poll does not report a second edge
        REQUIRE(scripts.HudPoll(40.0f).empty());
    }
}

TEST_CASE("QRF HUD reports a squad that made it on its own as arrived", "[sqs][guerrilla][qrf]")
{
    QrfScripts scripts;

    SECTION("well inside the travel budget")
    {
        scripts.Launch();
        REQUIRE_FALSE(scripts.ManagerTick(300.0f));
        REQUIRE(scripts.HudPoll(300.0f).empty());
        REQUIRE_FALSE(scripts.ManagerTick(95.0f));
        REQUIRE(scripts.HudPoll(95.0f) == "arrived");
    }

    SECTION("after an earlier QRF needed the fallback")
    {
        scripts.Launch();
        scripts.StallUntilFallback(130.0f);
        REQUIRE(scripts.HudPoll(40.0f) == "inserted");

        scripts.Launch();
        REQUIRE_FALSE(scripts.ManagerTick(300.0f));
        REQUIRE(scripts.HudPoll(300.0f).empty());
        REQUIRE(scripts.HudPoll(95.0f) == "arrived");
    }
}
