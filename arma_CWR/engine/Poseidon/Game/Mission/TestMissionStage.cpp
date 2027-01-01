#include <Poseidon/Game/Mission/TestMissionStage.hpp>
#include <Poseidon/Foundation/Common/GamePaths.hpp>
#include <Poseidon/Foundation/Logging/Logging.hpp>
#include <Poseidon/IO/Filesystem/Utf8Paths.hpp>

#include <cstdio>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace Poseidon
{
namespace
{
constexpr int MaxSlots = 64;

std::string NormalizedAbsolute(const fs::path& path)
{
    std::error_code ec;
    const fs::path abs = fs::absolute(path, ec);
    return FilesystemPathToUtf8((ec ? path : abs).lexically_normal());
}

// FNV-1a, stable across boots
std::string HashHex(const std::string& text)
{
    unsigned long long h = 1469598103934665603ULL;
    for (unsigned char c : text)
    {
        h ^= c;
        h *= 1099511628211ULL;
    }
    char hex[17];
    snprintf(hex, sizeof(hex), "%016llx", h);
    return hex;
}
} // namespace

TestMissionStage::~TestMissionStage()
{
    ReleaseClaim();
}

std::string TestMissionStage::Stage(const std::string& mission, const fs::path& tempDir, const fs::path& userDir)
{
    Cleanup();

    std::error_code ec;
    const fs::path srcPath(mission);
    if (!fs::exists(srcPath, ec) || ec)
        return mission;

    const fs::path parent = tempDir / "mission-smoke";
    fs::create_directories(parent, ec);

    // The trailing "" gives both spellings of the user dir ("x" and "x/") one key.
    const std::string key = HashHex(NormalizedAbsolute(srcPath) + '\n' + NormalizedAbsolute(userDir / ""));
    fs::path root;
    for (int slot = 0; slot < MaxSlots; ++slot)
    {
        root = parent / (slot == 0 ? key : key + "-" + std::to_string(slot));
        const ClaimResult result = Claim(root);
        if (result == ClaimResult::Claimed)
        {
            if (slot > 0)
                LOG_WARN(Core, "Test mission '{}' is already running with this user dir; staging it separately in '{}'",
                         mission, FilesystemPathToUtf8(root));
            break;
        }
        if (result == ClaimResult::Failed)
            return mission;
    }
    if (!HasClaim())
        return mission;

    const fs::path missionsDir = root / GameDirs::Missions;
    fs::create_directories(missionsDir, ec);

    const fs::path dest = missionsDir / srcPath.filename();
    if (fs::is_directory(srcPath, ec))
        fs::copy(srcPath, dest, fs::copy_options::overwrite_existing | fs::copy_options::recursive, ec);
    else
        fs::copy_file(srcPath, dest, fs::copy_options::overwrite_existing, ec);
    if (ec)
    {
        ReleaseClaim();
        return mission;
    }

    m_root = root;
    return dest.string();
}

void TestMissionStage::Cleanup()
{
    if (!m_root.empty())
    {
        std::error_code ec;
        fs::remove_all(m_root, ec);
        if (ec)
            LOG_ERROR(Core, "Failed to clean up test-mission staging '{}': {}", FilesystemPathToUtf8(m_root),
                      ec.message());
        m_root.clear();
    }
    // Last, so no other launch can take the stage while it is being removed.
    ReleaseClaim();
}

#ifdef _WIN32

// The claim is the existence of a named mutex: Windows drops it with the
// process, so a crashed or killed game never leaves its stage locked.
TestMissionStage::ClaimResult TestMissionStage::Claim(const fs::path& root)
{
    const std::string name = "Global\\UD-mission-stage-" + HashHex(NormalizedAbsolute(root));
    HANDLE mutex = ::CreateMutexA(nullptr, FALSE, name.c_str());
    const DWORD error = ::GetLastError();
    if (!mutex)
        return error == ERROR_ACCESS_DENIED ? ClaimResult::InUse : ClaimResult::Failed;
    if (error == ERROR_ALREADY_EXISTS)
    {
        ::CloseHandle(mutex);
        return ClaimResult::InUse;
    }
    m_claim = mutex;
    return ClaimResult::Claimed;
}

bool TestMissionStage::HasClaim() const
{
    return m_claim != nullptr;
}

void TestMissionStage::ReleaseClaim()
{
    if (m_claim)
        ::CloseHandle(m_claim);
    m_claim = nullptr;
}

#else

// The claim is an flock on <root>.lock, which the kernel drops with the
// process. The empty lock file stays behind: unlinking it would let two
// launches hold locks on different files of the same name.
TestMissionStage::ClaimResult TestMissionStage::Claim(const fs::path& root)
{
    const int fd = ::open((root.string() + ".lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0)
        return ClaimResult::Failed;
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0)
    {
        const bool inUse = errno == EWOULDBLOCK;
        ::close(fd);
        return inUse ? ClaimResult::InUse : ClaimResult::Failed;
    }
    m_claim = fd;
    return ClaimResult::Claimed;
}

bool TestMissionStage::HasClaim() const
{
    return m_claim >= 0;
}

void TestMissionStage::ReleaseClaim()
{
    if (m_claim >= 0)
        ::close(m_claim);
    m_claim = -1;
}

#endif

} // namespace Poseidon
