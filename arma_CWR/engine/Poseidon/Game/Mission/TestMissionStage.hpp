#pragma once

#include <filesystem>
#include <string>

namespace Poseidon
{

// Isolated --test-mission staging: copies the mission into
// <tempDir>/mission-smoke/<key>/Missions/<name>/ so the game never writes a
// Missions/ tree into the (shared/read-only) game dir.
//
// <key> is a DETERMINISTIC hash of the absolute source path and the user dir,
// not a random token: a savegame embeds the staged mission directory
// (World::Serialize "directory"), and cross-process save/load tests (tri .seq
// phases sharing one user dir) reload that save from a FRESH boot of the same
// mission. The re-staged copy must land on the exact path the save references
// or the load's ParseMission finds nothing. Saves live in the user dir, so
// launches with different user dirs never need each other's stage.
//
// A launch owns its stage until Cleanup() or process exit, however the process
// ends. A second launch that overlaps it with the same mission and user dir
// takes <key>-1, <key>-2, ... instead of sharing, and so removing, live files.
class TestMissionStage
{
  public:
    TestMissionStage() = default;
    // Gives up ownership; leaves the files alone (only Cleanup() removes them).
    ~TestMissionStage();
    TestMissionStage(const TestMissionStage&) = delete;
    TestMissionStage& operator=(const TestMissionStage&) = delete;

    // Returns the staged path. On any failure returns the input unchanged so
    // the caller's resolve step reports the error rather than this masking it.
    std::string Stage(const std::string& mission, const std::filesystem::path& tempDir,
                      const std::filesystem::path& userDir);

    // Removes the staged copy and gives up ownership. No-op when nothing is staged.
    void Cleanup();

    // Empty when nothing is staged.
    const std::filesystem::path& Root() const { return m_root; }

  private:
    enum class ClaimResult
    {
        Claimed,
        InUse,
        Failed
    };

    ClaimResult Claim(const std::filesystem::path& root);
    bool HasClaim() const;
    void ReleaseClaim();

    std::filesystem::path m_root;
#ifdef _WIN32
    void* m_claim = nullptr; // named mutex HANDLE
#else
    int m_claim = -1; // descriptor holding an flock
#endif
};

} // namespace Poseidon
