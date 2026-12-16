// The landmass labels behind RoadRoute::Landmass (RoadRoute.hpp).

#include <Poseidon/Game/Guerrilla/RoadRoute.hpp>

#include <Poseidon/AI/Path/AITypes.hpp>           // GeographyInfo
#include <Poseidon/World/Terrain/Landscape.hpp>   // GetGeography / LandRange / InvLandGrid
#include <Poseidon/Foundation/Common/FltOpts.hpp> // toIntFloor

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace Poseidon::Guerrilla
{

namespace
{

// a geography cell a soldier may stand on: the cost rule of
// Soldier::GetCost (deep water is closed unless a road or track crosses it)
bool LandCell(int x, int z)
{
    const GeographyInfo g = GLandscape->GetGeography(x, z);
    return g.u.road || g.u.track || g.u.waterDepth < 2;
}

struct LandmassLabels
{
    const void* landscape = nullptr;
    int range = 0;
    unsigned sample = 0;
    std::vector<int> label; // z * range + x -> landmass id, -1 sea
};

// a cheap fingerprint of the loaded terrain: a new world on the same
// landscape object relabels
unsigned GeographySample(int range)
{
    unsigned h = 2166136261u;
    const int stride = std::max(range / 32, 1);
    for (int z = 0; z < range; z += stride)
    {
        for (int x = 0; x < range; x += stride)
        {
            h = (h ^ GLandscape->GetGeography(x, z).packed) * 16777619u;
        }
    }
    return h;
}

const LandmassLabels* Labels()
{
    static LandmassLabels cache;
    if (!GLandscape)
    {
        return nullptr;
    }
    const int range = LandRange;
    if (range <= 0)
    {
        return nullptr;
    }
    const unsigned sample = GeographySample(range);
    if (cache.landscape == GLandscape && cache.range == range && cache.sample == sample)
    {
        return &cache;
    }
    cache.landscape = GLandscape;
    cache.range = range;
    cache.sample = sample;
    cache.label.assign((size_t)range * range, -1);
    std::vector<int> stack;
    int next = 0;
    for (int z0 = 0; z0 < range; z0++)
    {
        for (int x0 = 0; x0 < range; x0++)
        {
            const size_t i0 = (size_t)z0 * range + x0;
            if (cache.label[i0] >= 0 || !LandCell(x0, z0))
            {
                continue;
            }
            const int id = next++;
            cache.label[i0] = id;
            stack.clear();
            stack.push_back((int)i0);
            while (!stack.empty())
            {
                const int i = stack.back();
                stack.pop_back();
                const int x = i % range;
                const int z = i / range;
                for (int dz = -1; dz <= 1; dz++)
                {
                    for (int dx = -1; dx <= 1; dx++)
                    {
                        const int nx = x + dx;
                        const int nz = z + dz;
                        if ((dx == 0 && dz == 0) || nx < 0 || nz < 0 || nx >= range || nz >= range)
                        {
                            continue;
                        }
                        const size_t ni = (size_t)nz * range + nx;
                        if (cache.label[ni] >= 0 || !LandCell(nx, nz))
                        {
                            continue;
                        }
                        cache.label[ni] = id;
                        stack.push_back((int)ni);
                    }
                }
            }
        }
    }
    return &cache;
}

} // namespace

int RoadRoute::Landmass(Vector3Par pos)
{
    const LandmassLabels* labels = Labels();
    if (!labels)
    {
        return -1;
    }
    const int range = labels->range;
    const int cx = toIntFloor(pos.X() * InvLandGrid);
    const int cz = toIntFloor(pos.Z() * InvLandGrid);
    // the cell itself, then its rings out to 2 cells (a quay or a pier)
    for (int ring = 0; ring <= 2; ring++)
    {
        for (int dz = -ring; dz <= ring; dz++)
        {
            for (int dx = -ring; dx <= ring; dx++)
            {
                if (std::max(std::abs(dx), std::abs(dz)) != ring)
                {
                    continue;
                }
                const int x = cx + dx;
                const int z = cz + dz;
                if (x < 0 || z < 0 || x >= range || z >= range)
                {
                    continue;
                }
                const int id = labels->label[(size_t)z * range + x];
                if (id >= 0)
                {
                    return id;
                }
            }
        }
    }
    return -1;
}

} // namespace Poseidon::Guerrilla
