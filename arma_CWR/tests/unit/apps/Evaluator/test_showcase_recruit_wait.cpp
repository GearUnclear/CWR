// Showcase recruit chapter: the wait for a standing headquarters (issue #206).
//
// Runs the real "hqwait" block of showcase/chapters/recruit.sqs. SqsRunner does
// not advance time, so every "~1" in the block is replaced with a counter that
// raises gmHqEstablished during a chosen wait.

#include <catch2/catch_test_macros.hpp>
#include "eval_fixture.hpp"
#include <Evaluator/SqsRunner.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace
{

constexpr int kWaits = 10;

// The block from the counter reset before #hqwait up to the #hqup label.
std::string HqWaitBlock()
{
    const std::filesystem::path script = std::filesystem::path(TESTS_ROOT_DIR).parent_path() / "guerrilla-mode" /
                                         "mission" / "Showcase.Abel" / "showcase" / "chapters" / "recruit.sqs";
    std::ifstream in(script);
    REQUIRE(in.good());

    std::string block;
    std::string line;
    bool inside = false;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        if (line == "#hqwait")
        {
            inside = true;
            block = "SC_cW = 0\n";
        }
        if (!inside)
        {
            continue;
        }
        if (line == "#hqup")
        {
            return block;
        }
        if (line == "~1")
        {
            block += "TST_waits = TST_waits + 1\n"
                     "? TST_waits == TST_readyAt : gmHqEstablished = true\n";
            continue;
        }
        block += line + "\n";
    }
    FAIL("recruit.sqs has no #hqwait ... #hqup block");
    return {};
}

// readyAt: 0 = standing before the first check, N = raised during wait N,
// -1 = never raised.
struct Outcome
{
    std::string result;
    int waits = 0;
};

Outcome RunHqWait(int readyAt)
{
    EvalFixture f;
    std::ostringstream script;
    script << "gmHqEstablished = " << (readyAt == 0 ? "true" : "false") << "\n"
           << "TST_readyAt = " << readyAt << "\n"
           << "TST_waits = 0\n"
           << "TST_result = \"NONE\"\n"
           << "SC_fnDone = {TST_result = _this select 0}\n"
           << HqWaitBlock() << "#hqup\n"
           << "TST_result = \"STAGE\"\n"
           << "exit\n";

    SqsRunner runner("recruit_hqwait");
    runner.parse(script.str());
    REQUIRE(runner.run(f.state(), GameValue()) == 0);

    Outcome out;
    const GameValue result = f.state().VarGet("TST_result");
    const GameValue waits = f.state().VarGet("TST_waits");
    out.result = static_cast<const char*>(static_cast<GameStringType>(result));
    out.waits = static_cast<int>(static_cast<float>(waits));
    return out;
}

} // namespace

TEST_CASE("Showcase recruit: a headquarters ready in the last wait is not skipped", "[sqs][showcase]")
{
    const Outcome out = RunHqWait(kWaits);
    CHECK(out.result == "STAGE");
    CHECK(out.waits == kWaits);
}

TEST_CASE("Showcase recruit: the stage opens as soon as the headquarters stands", "[sqs][showcase]")
{
    for (int readyAt = 0; readyAt < kWaits; ++readyAt)
    {
        CAPTURE(readyAt);
        const Outcome out = RunHqWait(readyAt);
        CHECK(out.result == "STAGE");
        CHECK(out.waits == readyAt);
    }
}

TEST_CASE("Showcase recruit: no headquarters after the full wait still skips", "[sqs][showcase]")
{
    const Outcome out = RunHqWait(-1);
    CHECK(out.result == "SKIP");
    CHECK(out.waits == kWaits);
}
