#pragma once

// (physics step 15) The fire's saved state and its multiplayer sync: a
// compact binary image of the fire, in tagged, versioned blocks.
//
// A block is (tag, version, length, payload). A reader skips a block whose
// tag it does not know and refuses one whose version it does not read, so a
// save from another build loads with the blocks it understands and the fire
// starts empty for the rest (FireSpreadWorld.cpp FireLoad drops the whole
// fire when the grid block is refused). Plain structs go through Pod and
// PodVec as their bytes: the version of each block names the layout it was
// written with (a layout change bumps it), and a block's layout check
// (LayoutTag: sizeof of each struct it copies) refuses a block written by a
// build whose structs differ.
//
// The records of many cells (and the multiplayer sync's records) are written
// as word deltas (PutWordDelta): a mask of the 32-bit words that differ from
// a reference (the record before it, or the copy last sent), then those
// words. A cell beside the one before it shares most of its words (its fuel,
// its height, its anchor), so a grid saves at a fraction of its size.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Poseidon::firespread
{

constexpr std::uint32_t FireTag(char a, char b, char c, char d)
{
    return static_cast<std::uint32_t>(static_cast<unsigned char>(a)) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(b)) << 8) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(c)) << 16) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(d)) << 24);
}

// The image's own header: its magic and format version (FireImage).
constexpr std::uint32_t kFireSaveMagic = FireTag('U', 'D', 'F', 'S');
constexpr std::uint32_t kFireSaveFormat = 1;

// 64-bit FNV-1a over bytes (the layout checks, the sync's change tests).
inline std::uint64_t FireHash64(const void* p, std::size_t n, std::uint64_t h = 1469598103934665603ull)
{
    const unsigned char* b = static_cast<const unsigned char*>(p);
    for (std::size_t k = 0; k < n; ++k)
    {
        h ^= b[k];
        h *= 1099511628211ull;
    }
    return h;
}
// A layout tag from struct sizes (the caller lists every struct a block
// copies as bytes; any size change refuses the block).
inline std::uint32_t LayoutTag(std::initializer_list<std::size_t> sizes)
{
    std::uint64_t h = 1469598103934665603ull;
    for (std::size_t s : sizes)
    {
        const std::uint32_t v = static_cast<std::uint32_t>(s);
        h = FireHash64(&v, sizeof(v), h);
    }
    return static_cast<std::uint32_t>(h ^ (h >> 32));
}

// The layout a std::pair is saved in (SaveWriter::PodVec, SaveReader::PodVec).
template <class A, class B>
struct PlainPair
{
    A first;
    B second;
};

class SaveWriter
{
  public:
    void Bytes(const void* p, std::size_t n)
    {
        const unsigned char* b = static_cast<const unsigned char*>(p);
        _buf.insert(_buf.end(), b, b + n);
    }
    template <class T>
    void Pod(const T& v)
    {
        static_assert(std::is_trivially_copyable_v<T>, "Pod: a plain struct only");
        Bytes(&v, sizeof(T));
    }
    void U8(std::uint8_t v) { Pod(v); }
    void U32(std::uint32_t v) { Pod(v); }
    void I32(std::int32_t v) { Pod(v); }
    void U64(std::uint64_t v) { Pod(v); }
    void F32(float v) { Pod(v); }
    void F64(double v) { Pod(v); }
    void Bool(bool v) { U8(v ? 1 : 0); }
    // An unsigned count or index, 7 bits a byte.
    void Var(std::uint64_t v)
    {
        while (v >= 0x80)
        {
            U8(static_cast<std::uint8_t>(v | 0x80));
            v >>= 7;
        }
        U8(static_cast<std::uint8_t>(v));
    }
    // A signed one (zigzag).
    void SVar(std::int64_t v) { Var((static_cast<std::uint64_t>(v) << 1) ^ static_cast<std::uint64_t>(v >> 63)); }
    void Str(const std::string& s)
    {
        Var(s.size());
        Bytes(s.data(), s.size());
    }
    template <class T>
    void PodVec(const std::vector<T>& v)
    {
        static_assert(std::is_trivially_copyable_v<T>, "PodVec: plain structs only");
        Var(v.size());
        if (!v.empty())
            Bytes(v.data(), v.size() * sizeof(T));
    }
    // Pairs: std::pair is not trivially copyable (its assignment is user
    // provided), so each goes through a plain struct of the same layout.
    template <class A, class B>
    void PodVec(const std::vector<std::pair<A, B>>& v)
    {
        static_assert(sizeof(PlainPair<A, B>) == sizeof(std::pair<A, B>), "PodVec: the saved layout must not change");
        std::vector<PlainPair<A, B>> plain(v.size());
        for (std::size_t k = 0; k < v.size(); ++k)
        {
            plain[k].first = v[k].first;
            plain[k].second = v[k].second;
        }
        PodVec(plain);
    }
    // A block: its tag, version and (patched by EndBlock) its length.
    std::size_t BeginBlock(std::uint32_t tag, std::uint32_t version)
    {
        U32(tag);
        U32(version);
        const std::size_t at = _buf.size();
        U32(0);
        return at;
    }
    void EndBlock(std::size_t at)
    {
        const std::uint32_t len = static_cast<std::uint32_t>(_buf.size() - at - sizeof(std::uint32_t));
        std::memcpy(_buf.data() + at, &len, sizeof(len));
    }
    std::size_t Size() const { return _buf.size(); }
    const std::vector<unsigned char>& Data() const { return _buf; }
    std::vector<unsigned char>& Data() { return _buf; }
    void Clear() { _buf.clear(); }

  private:
    std::vector<unsigned char> _buf;
};

class SaveReader
{
  public:
    SaveReader() = default;
    SaveReader(const void* p, std::size_t n)
        : _p(static_cast<const unsigned char*>(p)), _end(static_cast<const unsigned char*>(p) + n)
    {
    }
    explicit SaveReader(const std::vector<unsigned char>& v) : SaveReader(v.data(), v.size()) {}

    bool Ok() const { return _ok; }
    void SetFailed() { _ok = false; }
    std::size_t Left() const { return _ok ? static_cast<std::size_t>(_end - _p) : 0; }
    bool AtEnd() const { return !_ok || _p >= _end; }
    bool Bytes(void* out, std::size_t n)
    {
        if (!_ok || static_cast<std::size_t>(_end - _p) < n)
        {
            _ok = false;
            return false;
        }
        std::memcpy(out, _p, n);
        _p += n;
        return true;
    }
    template <class T>
    bool Pod(T& v)
    {
        static_assert(std::is_trivially_copyable_v<T>, "Pod: a plain struct only");
        return Bytes(&v, sizeof(T));
    }
    std::uint8_t U8()
    {
        std::uint8_t v = 0;
        Pod(v);
        return v;
    }
    std::uint32_t U32()
    {
        std::uint32_t v = 0;
        Pod(v);
        return v;
    }
    std::int32_t I32()
    {
        std::int32_t v = 0;
        Pod(v);
        return v;
    }
    std::uint64_t U64()
    {
        std::uint64_t v = 0;
        Pod(v);
        return v;
    }
    float F32()
    {
        float v = 0.0f;
        Pod(v);
        return v;
    }
    double F64()
    {
        double v = 0.0;
        Pod(v);
        return v;
    }
    bool Bool() { return U8() != 0; }
    std::uint64_t Var()
    {
        std::uint64_t v = 0;
        for (int shift = 0; shift < 64; shift += 7)
        {
            const std::uint8_t b = U8();
            if (!_ok)
                return 0;
            v |= static_cast<std::uint64_t>(b & 0x7f) << shift;
            if (!(b & 0x80))
                return v;
        }
        _ok = false;
        return 0;
    }
    std::int64_t SVar()
    {
        const std::uint64_t u = Var();
        return static_cast<std::int64_t>((u >> 1) ^ (~(u & 1) + 1));
    }
    // A count no larger than what is left at minBytes an item (a corrupt
    // count fails here instead of allocating).
    std::size_t Count(std::size_t minBytes = 1)
    {
        const std::uint64_t n = Var();
        if (!_ok || (minBytes > 0 && n > Left() / minBytes))
        {
            _ok = false;
            return 0;
        }
        return static_cast<std::size_t>(n);
    }
    bool Str(std::string& s)
    {
        const std::size_t n = Count(1);
        if (!_ok)
            return false;
        s.assign(reinterpret_cast<const char*>(_p), n);
        _p += n;
        return true;
    }
    template <class T>
    bool PodVec(std::vector<T>& v)
    {
        static_assert(std::is_trivially_copyable_v<T>, "PodVec: plain structs only");
        const std::size_t n = Count(sizeof(T));
        if (!_ok)
            return false;
        v.resize(n);
        return n == 0 || Bytes(v.data(), n * sizeof(T));
    }
    template <class A, class B>
    bool PodVec(std::vector<std::pair<A, B>>& v)
    {
        static_assert(sizeof(PlainPair<A, B>) == sizeof(std::pair<A, B>), "PodVec: the saved layout must not change");
        std::vector<PlainPair<A, B>> plain;
        if (!PodVec(plain))
            return false;
        v.resize(plain.size());
        for (std::size_t k = 0; k < plain.size(); ++k)
            v[k] = {plain[k].first, plain[k].second};
        return true;
    }
    // The next block: its tag, version and a reader over its payload
    // (false at the end or on a damaged image).
    bool NextBlock(std::uint32_t& tag, std::uint32_t& version, SaveReader& body)
    {
        if (AtEnd())
            return false;
        tag = U32();
        version = U32();
        const std::uint32_t len = U32();
        if (!_ok || static_cast<std::size_t>(_end - _p) < len)
        {
            _ok = false;
            return false;
        }
        body = SaveReader(_p, len);
        _p += len;
        return true;
    }

  private:
    const unsigned char* _p = nullptr;
    const unsigned char* _end = nullptr;
    bool _ok = true;
};

// ---- Word deltas (the cells' records, the sync's) ----
// cur (n bytes, n a multiple of 4) as the mask of its words that differ from
// ref (nullptr: all zero) and those words.
void PutWordDelta(SaveWriter& w, const void* cur, const void* ref, std::size_t n);
// The inverse: out (n bytes) from ref (nullptr: zero) and the delta.
bool GetWordDelta(SaveReader& r, void* out, const void* ref, std::size_t n);
// Whether two records differ on any word not in ignore (a mask of words, bit
// k of word k / 8: the words a change of which is no reason to send).
bool WordsDiffer(const void* a, const void* b, std::size_t n, const std::vector<std::uint8_t>* ignore = nullptr);

// ---- (step 15, multiplayer) record channels ----
// The server's side of one kind of record (cells, buildings, wrecks...): the
// copy of each record it last sent, by key. Put writes a record that changed
// since (as a word delta against the copy sent; the whole record when its
// size changed or it is new) and keeps the new copy; Drop tells the client
// to forget one. Snapshot writes every record as sent, whole: what a client
// that has applied every sync so far holds (a joining client's start).
// On the wire a record is its key, its size, its form (0 whole, 1 a delta,
// 2 a drop, 3 a delta against the kind's base: a record new to the client
// sent as its difference from a plain one, the base both sides know) and the
// delta.
class SyncSender
{
  public:
    // true when it wrote the record (it changed on a word not ignored, or
    // force); a delta never carries the ignored words (only a whole record does)
    bool Put(SaveWriter& w, std::uint64_t key, const void* rec, std::size_t n, bool force = false,
             const std::vector<std::uint8_t>* ignore = nullptr, const void* base = nullptr);
    void Drop(SaveWriter& w, std::uint64_t key);
    bool Has(std::uint64_t key) const { return _sent.count(key) != 0; }
    const std::vector<unsigned char>* Sent(std::uint64_t key) const
    {
        const auto it = _sent.find(key);
        return it == _sent.end() ? nullptr : &it->second;
    }
    // The keys sent with (key & mask) == value.
    void KeysOfKind(std::uint64_t value, std::uint64_t mask, std::vector<std::uint64_t>& out) const;
    // Every record as sent (key order), whole; returns how many.
    int Snapshot(SaveWriter& w) const;
    void Clear() { _sent.clear(); }
    std::size_t Count() const { return _sent.size(); }
    // The bytes of the copies kept (the server's own cost).
    std::size_t Bytes() const;

  private:
    std::unordered_map<std::uint64_t, std::vector<unsigned char>> _sent;
};
// The client's side: the records as last received. Take reads one record and
// gives its whole bytes (drop: it was a drop, out empty); false when it was a
// delta against a record this side never had (lost: the caller asks for a
// snapshot) or the stream is damaged (r fails).
class SyncReceiver
{
  public:
    bool Take(SaveReader& r, std::uint64_t& key, std::vector<unsigned char>& out, bool& drop,
              const void* base = nullptr, std::size_t baseN = 0);
    void ClearKind(std::uint64_t value, std::uint64_t mask);
    void Clear() { _have.clear(); }
    std::size_t Count() const { return _have.size(); }

  private:
    std::unordered_map<std::uint64_t, std::vector<unsigned char>> _have;
};

} // namespace Poseidon::firespread
