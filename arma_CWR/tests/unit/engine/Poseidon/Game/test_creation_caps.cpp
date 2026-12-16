// createUnit past 12 men per group and createGroup past the per-side group cap
// used to fail with nothing in the log (#234).

#include <catch2/catch_test_macros.hpp>

#include <Poseidon/Foundation/Logging/Logging.hpp>
#include <Poseidon/Game/Commands/CreationCaps.hpp>

#include <spdlog/sinks/callback_sink.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace Poseidon;

namespace
{
// Collects warnings from the Script logger for the lifetime of the object. The
// test host turns the default logger off, so it brings up the logging system.
class ScriptWarnings
{
  public:
    std::vector<std::string> messages;

    ScriptWarnings()
    {
        _logSys.Initialize("debug");
        _logger = LogDetail::g_loggers[static_cast<int>(Foundation::LogCategory::Script)];
        REQUIRE(_logger != nullptr);
        _sink = std::make_shared<spdlog::sinks::callback_sink_mt>(
            [this](const spdlog::details::log_msg& msg)
            {
                if (msg.level == spdlog::level::warn)
                {
                    messages.emplace_back(msg.payload.data(), msg.payload.size());
                }
            });
        _logger->sinks().push_back(_sink);
    }

    ~ScriptWarnings()
    {
        auto& sinks = _logger->sinks();
        sinks.erase(std::remove(sinks.begin(), sinks.end(), _sink), sinks.end());
        _logSys.Shutdown();
    }

    ScriptWarnings(const ScriptWarnings&) = delete;
    ScriptWarnings& operator=(const ScriptWarnings&) = delete;

  private:
    Foundation::LoggingSystem _logSys;
    spdlog::logger* _logger = nullptr;
    std::shared_ptr<spdlog::sinks::callback_sink_mt> _sink;
};
} // namespace

TEST_CASE("createUnit cap: the 12th man fits without a warning", "[game][creation_caps]")
{
    ScriptWarnings log;
    CHECK(HasRoomForUnit(0, 12, "SoldierWB", "WEST", "Alpha Black"));
    CHECK(HasRoomForUnit(11, 12, "SoldierWB", "WEST", "Alpha Black"));
    CHECK(log.messages.empty());
}

TEST_CASE("createUnit cap: the 13th man is refused and named in the log", "[game][creation_caps]")
{
    ScriptWarnings log;
    CHECK_FALSE(HasRoomForUnit(12, 12, "SoldierWB", "WEST", "Alpha Black"));
    REQUIRE(log.messages.size() == 1);
    CHECK(log.messages[0] == "createUnit: 'SoldierWB' not created, group 'Alpha Black' (WEST) is full: 12 of 12 men");
}

TEST_CASE("createGroup cap: the last free group slot gives no warning", "[game][creation_caps]")
{
    ScriptWarnings log;
    CHECK(HasRoomForGroup(62, 63, "GUER"));
    CHECK(log.messages.empty());
}

TEST_CASE("createGroup cap: a full side is refused and named in the log", "[game][creation_caps]")
{
    ScriptWarnings log;
    CHECK_FALSE(HasRoomForGroup(63, 63, "GUER"));
    REQUIRE(log.messages.size() == 1);
    CHECK(log.messages[0] == "createGroup: no group created, side GUER is full: 63 of 63 groups");
}
