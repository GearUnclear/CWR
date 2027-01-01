#include <catch2/catch_test_macros.hpp>

#include <Poseidon/Dev/Diag/DiagModes.hpp>
#include <Poseidon/Foundation/Platform/AppConfig.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace
{
std::string ReadSource(const std::filesystem::path& relative)
{
    std::ifstream f(std::filesystem::path(TESTS_ROOT_DIR).parent_path() / relative);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}
} // namespace

TEST_CASE("AI diagnostics do not need the legacy cheats", "[dev][diag][regression]")
{
    // _ENABLE_CHEATS also enables immortality, difficulty and simulation
    // hotkeys that do not check --dev, so the diagnostics must not turn it on.
    const std::string pch = ReadSource("engine/Poseidon/Foundation/PoseidonPCH.hpp");
    REQUIRE_FALSE(pch.empty());
    CHECK(pch.find("#define _ENABLE_CHEATS 0") != std::string::npos);

    const std::string header = ReadSource("engine/Poseidon/Dev/Diag/DiagModes.hpp");
    REQUIRE_FALSE(header.empty());
    CHECK(header.find("#if _ENABLE_DIAGS") != std::string::npos);
    CHECK(header.find("#if _ENABLE_CHEATS") == std::string::npos);
}

TEST_CASE("diag script commands are only registered for --dev runs", "[dev][diag][regression]")
{
    const std::string src = ReadSource("engine/Poseidon/World/Scene/SceneDraw.cpp");
    const size_t init = src.find("INIT_MODULE(GameStateObj, 3)");
    REQUIRE(init != std::string::npos);
    const size_t gate = src.find("DevMode()", init);
    const size_t registration = src.find("GGameState.New", init);
    REQUIRE(gate != std::string::npos);
    REQUIRE(registration != std::string::npos);
    CHECK(gate < registration);
}

#if _ENABLE_DIAGS
using namespace Poseidon;
using namespace Poseidon::Dev;

TEST_CASE("AI diagnostics cannot be switched on without --dev", "[dev][diag]")
{
    // The unit test process never parses --dev.
    REQUIRE_FALSE(Poseidon::Foundation::AppConfig::Instance().DevMode());
    REQUIRE_FALSE(DiagsAvailable());

    CHECK_FALSE(SetDiagBits(~0, true));
    CHECK(DiagMode == 0);
    CHECK_FALSE(CHECK_DIAG(DEPath));

    CHECK_FALSE(SetDiagDrawMode(DDMGeometry));
    CHECK(DiagDrawModeState == DDMNormal);
}

TEST_CASE("AI diagnostic names match the script commands", "[dev][diag]")
{
    using Poseidon::Foundation::FindEnumName;
    using Poseidon::Foundation::GetEnumValue;

    CHECK(GetEnumValue<DiagEnable>("Path") == DEPath);
    CHECK(GetEnumValue<DiagEnable>("CostMap") == DECostMap);
    CHECK(std::string(FindEnumName(DELockMap).Data()) == "LockMap");
    CHECK(static_cast<int>(GetEnumValue<DiagEnable>("NoSuchLayer")) == -1);

    CHECK(GetEnumValue<DiagDrawMode>("FireGeometry") == DDMFireGeometry);
    CHECK(std::string(FindEnumName(DDMNormal).Data()) == "Normal");
}
#endif
