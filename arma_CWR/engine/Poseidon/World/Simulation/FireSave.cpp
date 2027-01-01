#include <Poseidon/World/Simulation/FireSave.hpp>

#include <algorithm>

namespace Poseidon::firespread
{

namespace
{
// Word k of a record (its last one may be short: zero padded).
std::uint32_t WordOf(const void* p, std::size_t n, std::size_t k)
{
    if (!p)
        return 0;
    std::uint32_t v = 0;
    const std::size_t at = k * 4;
    std::memcpy(&v, static_cast<const unsigned char*>(p) + at, std::min<std::size_t>(4, n - at));
    return v;
}
void SetWord(void* p, std::size_t n, std::size_t k, std::uint32_t v)
{
    const std::size_t at = k * 4;
    std::memcpy(static_cast<unsigned char*>(p) + at, &v, std::min<std::size_t>(4, n - at));
}
std::size_t WordsIn(std::size_t n)
{
    return (n + 3) / 4;
}
} // namespace

void PutWordDelta(SaveWriter& w, const void* cur, const void* ref, std::size_t n)
{
    const std::size_t nw = WordsIn(n);
    std::vector<std::uint8_t> mask((nw + 7) / 8, 0);
    for (std::size_t k = 0; k < nw; ++k)
        if (WordOf(cur, n, k) != WordOf(ref, n, k))
            mask[k >> 3] = static_cast<std::uint8_t>(mask[k >> 3] | (1u << (k & 7)));
    w.Bytes(mask.data(), mask.size());
    for (std::size_t k = 0; k < nw; ++k)
        if (mask[k >> 3] & (1u << (k & 7)))
            w.U32(WordOf(cur, n, k));
}

bool GetWordDelta(SaveReader& r, void* out, const void* ref, std::size_t n)
{
    const std::size_t nw = WordsIn(n);
    std::vector<std::uint8_t> mask((nw + 7) / 8, 0);
    if (!r.Bytes(mask.data(), mask.size()))
        return false;
    if (ref)
        std::memmove(out, ref, n);
    else
        std::memset(out, 0, n);
    for (std::size_t k = 0; k < nw; ++k)
        if (mask[k >> 3] & (1u << (k & 7)))
        {
            const std::uint32_t v = r.U32();
            if (!r.Ok())
                return false;
            SetWord(out, n, k, v);
        }
    return r.Ok();
}

bool WordsDiffer(const void* a, const void* b, std::size_t n, const std::vector<std::uint8_t>* ignore)
{
    const std::size_t nw = WordsIn(n);
    for (std::size_t k = 0; k < nw; ++k)
    {
        if (ignore && (k >> 3) < ignore->size() && ((*ignore)[k >> 3] & (1u << (k & 7))))
            continue;
        if (WordOf(a, n, k) != WordOf(b, n, k))
            return true;
    }
    return false;
}

bool SyncSender::Put(SaveWriter& w, std::uint64_t key, const void* rec, std::size_t n, bool force,
                     const std::vector<std::uint8_t>* ignore, const void* base)
{
    auto it = _sent.find(key);
    const bool have = it != _sent.end() && it->second.size() == n;
    if (have && !force && !WordsDiffer(rec, it->second.data(), n, ignore))
        return false;
    w.U64(key);
    w.Var(n);
    w.U8(have ? 1 : (base ? 3 : 0));
    if (have && ignore)
    {
        // a delta leaves the ignored words as they were sent (the client's
        // copy keeps them too: they are never a reason to send, nor sent)
        std::vector<unsigned char> next(static_cast<const unsigned char*>(rec),
                                        static_cast<const unsigned char*>(rec) + n);
        const std::size_t nw = WordsIn(n);
        for (std::size_t k = 0; k < nw; ++k)
            if ((k >> 3) < ignore->size() && ((*ignore)[k >> 3] & (1u << (k & 7))))
                std::memcpy(next.data() + k * 4, it->second.data() + k * 4, std::min<std::size_t>(4, n - k * 4));
        PutWordDelta(w, next.data(), it->second.data(), n);
        it->second.swap(next);
        return true;
    }
    PutWordDelta(w, rec, have ? it->second.data() : base, n);
    std::vector<unsigned char>& keep = _sent[key];
    keep.assign(static_cast<const unsigned char*>(rec), static_cast<const unsigned char*>(rec) + n);
    return true;
}

void SyncSender::Drop(SaveWriter& w, std::uint64_t key)
{
    w.U64(key);
    w.Var(0);
    w.U8(2);
    _sent.erase(key);
}

void SyncSender::KeysOfKind(std::uint64_t value, std::uint64_t mask, std::vector<std::uint64_t>& out) const
{
    for (const auto& kv : _sent)
        if ((kv.first & mask) == value)
            out.push_back(kv.first);
}

int SyncSender::Snapshot(SaveWriter& w) const
{
    std::vector<std::uint64_t> keys;
    keys.reserve(_sent.size());
    for (const auto& kv : _sent)
        keys.push_back(kv.first);
    std::sort(keys.begin(), keys.end());
    for (std::uint64_t key : keys)
    {
        const std::vector<unsigned char>& rec = _sent.at(key);
        w.U64(key);
        w.Var(rec.size());
        w.U8(0);
        PutWordDelta(w, rec.data(), nullptr, rec.size());
    }
    return static_cast<int>(keys.size());
}

std::size_t SyncSender::Bytes() const
{
    std::size_t n = 0;
    for (const auto& kv : _sent)
        n += kv.second.size() + 48;
    return n;
}

bool SyncReceiver::Take(SaveReader& r, std::uint64_t& key, std::vector<unsigned char>& out, bool& drop,
                        const void* base, std::size_t baseN)
{
    key = r.U64();
    const std::size_t n = static_cast<std::size_t>(r.Var());
    const std::uint8_t form = r.U8();
    drop = false;
    out.clear();
    if (!r.Ok() || n > (1u << 24) || form > 3 || (form == 3 && (!base || baseN != n)))
    {
        r.SetFailed();
        return false;
    }
    if (form == 3)
    {
        out.resize(n);
        if (!GetWordDelta(r, out.data(), base, n))
            return false;
        _have[key] = out;
        return true;
    }
    if (form == 2)
    {
        _have.erase(key);
        drop = true;
        return true;
    }
    auto it = _have.find(key);
    if (form == 1 && (it == _have.end() || it->second.size() != n))
    {
        // a delta against a copy this side never had: the record is lost
        std::vector<unsigned char> junk(n);
        GetWordDelta(r, junk.data(), nullptr, n);
        if (it != _have.end())
            _have.erase(it);
        return false;
    }
    out.resize(n);
    if (!GetWordDelta(r, out.data(), form == 1 ? it->second.data() : nullptr, n))
        return false;
    _have[key] = out;
    return true;
}

void SyncReceiver::ClearKind(std::uint64_t value, std::uint64_t mask)
{
    for (auto it = _have.begin(); it != _have.end();)
        if ((it->first & mask) == value)
            it = _have.erase(it);
        else
            ++it;
}

} // namespace Poseidon::firespread
