#include <Poseidon/World/Simulation/FireVoices.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace Poseidon::firespread
{

const char* VoiceKindName(VoiceKind k)
{
    switch (k)
    {
        case VoiceKind::Alarm:
            return "alarm";
        case VoiceKind::Panic:
            return "panic";
        case VoiceKind::Cough:
            return "cough";
        case VoiceKind::Pain:
            return "pain";
    }
    return "?";
}

const char* VoiceWhoName(VoiceWho w)
{
    switch (w)
    {
        case VoiceWho::CivMan:
            return "civm";
        case VoiceWho::CivWoman:
            return "civf";
        case VoiceWho::Soldier:
            return "sol";
    }
    return "?";
}

bool ParseVoiceName(const std::string& name, VoiceWho& who, VoiceKind& kind, VoiceLang& lang)
{
    // <who>_<kind>_<lang>_<n>.ogg
    if (name.size() < 5 || name.compare(name.size() - 4, 4, ".ogg") != 0)
        return false;
    const std::string stem = name.substr(0, name.size() - 4);
    std::vector<std::string> part;
    std::size_t at = 0;
    while (true)
    {
        const std::size_t u = stem.find('_', at);
        part.push_back(stem.substr(at, u == std::string::npos ? std::string::npos : u - at));
        if (u == std::string::npos)
            break;
        at = u + 1;
    }
    if (part.size() != 4 || part[3].empty() || part[3].find_first_not_of("0123456789") != std::string::npos)
        return false;
    if (part[0] == "civm")
        who = VoiceWho::CivMan;
    else if (part[0] == "civf")
        who = VoiceWho::CivWoman;
    else if (part[0] == "sol")
        who = VoiceWho::Soldier;
    else
        return false;
    if (part[1] == "alarm")
        kind = VoiceKind::Alarm;
    else if (part[1] == "panic")
        kind = VoiceKind::Panic;
    else if (part[1] == "cough")
        kind = VoiceKind::Cough;
    else if (part[1] == "pain")
        kind = VoiceKind::Pain;
    else
        return false;
    if (part[2] == "xx")
        lang = VoiceLang::Any;
    else if (part[2] == "en")
        lang = VoiceLang::En;
    else if (part[2] == "cs")
        lang = VoiceLang::Cs;
    else if (part[2] == "ru")
        lang = VoiceLang::Ru;
    else
        return false;
    return true;
}

VoiceWho WhoOf(bool civilian, bool woman)
{
    if (woman)
        return VoiceWho::CivWoman;
    return civilian ? VoiceWho::CivMan : VoiceWho::Soldier;
}

VoiceLang LangOfSide(int side)
{
    switch (side)
    {
        case 0:
            return VoiceLang::Ru;
        case 1:
            return VoiceLang::En;
        case 2:
        case 3:
            return VoiceLang::Cs;
        default:
            return VoiceLang::Any;
    }
}

void VoiceBank::Add(VoiceWho who, VoiceKind kind, VoiceLang lang, int id)
{
    _clips[static_cast<int>(who)][static_cast<int>(kind)].push_back({lang, id});
}

int VoiceBank::Count(VoiceWho who, VoiceKind kind) const
{
    return static_cast<int>(_clips[static_cast<int>(who)][static_cast<int>(kind)].size());
}

int VoiceBank::Pick(VoiceWho who, VoiceKind kind, VoiceLang lang, float r)
{
    const int w = static_cast<int>(who), k = static_cast<int>(kind);
    const std::vector<Clip>& clips = _clips[w][k];
    std::vector<int>& recent = _recent[w][k];
    std::vector<int> ok;
    for (int i = 0; i < static_cast<int>(clips.size()); ++i)
        if (clips[static_cast<std::size_t>(i)].lang == VoiceLang::Any ||
            clips[static_cast<std::size_t>(i)].lang == lang)
            ok.push_back(i);
    if (ok.empty())
        for (int i = 0; i < static_cast<int>(clips.size()); ++i)
            ok.push_back(i);
    if (ok.empty())
        return -1;
    // not one heard lately while another is eligible
    std::vector<int> fresh;
    for (int i : ok)
        if (std::find(recent.begin(), recent.end(), i) == recent.end())
            fresh.push_back(i);
    const std::vector<int>& from = fresh.empty() ? ok : fresh;
    const float u = std::clamp(r, 0.0f, 0.999999f);
    const int i = from[std::min(static_cast<std::size_t>(u * static_cast<float>(from.size())), from.size() - 1)];
    recent.push_back(i);
    if (static_cast<int>(recent.size()) > kVoiceNoRepeat)
        recent.erase(recent.begin());
    return clips[static_cast<std::size_t>(i)].id;
}

bool VoiceGate::Ask(std::uint64_t man, VoiceKind kind, float x, float z, double now, int live, float camDistM)
{
    if (camDistM > kVoiceReachM)
    {
        ++refusedFar;
        return false;
    }
    if (live >= kVoiceLive)
    {
        ++refusedLive;
        return false;
    }
    Man& m = _men[man];
    if (now - m.last < kVoiceManGapSec)
    {
        ++refusedMan;
        return false;
    }
    const int k = static_cast<int>(kind);
    if (now - m.kindLast[k] < kVoiceKindGapSec[k])
    {
        ++refusedKind;
        return false;
    }
    const std::int64_t ax = static_cast<std::int64_t>(std::floor(x / kVoiceAreaM));
    const std::int64_t az = static_cast<std::int64_t>(std::floor(z / kVoiceAreaM));
    std::vector<double>& starts = _areas[az * 4294967296LL + ax];
    starts.erase(std::remove_if(starts.begin(), starts.end(), [now](double t) { return now - t >= kVoiceAreaSec; }),
                 starts.end());
    if (static_cast<int>(starts.size()) >= kVoiceAreaMax)
    {
        ++refusedArea;
        return false;
    }
    _all.erase(std::remove_if(_all.begin(), _all.end(), [now](double t) { return now - t >= kVoiceAllSec; }),
               _all.end());
    if (static_cast<int>(_all.size()) >= kVoiceAllMax)
    {
        ++refusedAll;
        return false;
    }
    starts.push_back(now);
    _all.push_back(now);
    m.last = now;
    m.kindLast[k] = now;
    return true;
}

void VoiceGate::Prune(double now)
{
    for (auto it = _men.begin(); it != _men.end();)
        it = now - it->second.last >= kVoiceForgetSec ? _men.erase(it) : std::next(it); // last: his newest of any kind
    for (auto it = _areas.begin(); it != _areas.end();)
    {
        auto& v = it->second;
        v.erase(std::remove_if(v.begin(), v.end(), [now](double t) { return now - t >= kVoiceAreaSec; }), v.end());
        it = v.empty() ? _areas.erase(it) : std::next(it);
    }
}

} // namespace Poseidon::firespread
