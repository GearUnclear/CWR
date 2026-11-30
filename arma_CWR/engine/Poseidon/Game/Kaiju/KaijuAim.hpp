#pragma once

// The aim layer of a giant (kjAim, kjAimBones; kjVersion 4): a yaw and pitch
// laid over the playing clip's pose, shared out over a chain of bones (spine,
// neck, head), so the head, neck and upper body turn toward where the beam
// goes while the clip plays on underneath. Pure parts here (the unit tests
// pin them); the service is KaijuAim.cpp, the hooks are in Man::Animate,
// Man::AnimatePoint and Man::AnimateMatrix.
//
// Model space is the engine's: x right, y up, z forward.

#include <Poseidon/Foundation/Math/Math3D.hpp>
#include <cctype>

namespace Poseidon::Kaiju
{

// The rigid move of one aim bone: turn by yaw (radians, + = to his right)
// and pitch (radians, + = up) about a pivot, in posed model space.
inline Matrix4 AimBoneMove(Vector3Par pivot, float yaw, float pitch)
{
    // Matrix3(MRotationY, a) turns forward toward -x (left), Matrix3(MRotationX, a) pitches forward down
    const Matrix3 rotation = Matrix3(MRotationY, -yaw) * Matrix3(MRotationX, -pitch);
    Matrix4 result;
    result.SetOrientation(rotation);
    result.SetPosition(pivot - rotation * pivot);
    return result;
}

// Case-insensitive name compare (bone names are lowercase by contract, a
// script may not be).
inline bool AimNameIs(const char* a, const char* b)
{
    if (!a || !b)
    {
        return false;
    }
    for (; *a && *b; a++, b++)
    {
        if (std::tolower((unsigned char)*a) != std::tolower((unsigned char)*b))
        {
            return false;
        }
    }
    return *a == *b;
}

// Parent of a bone of the creature skeleton (features/anim/SKELETON.md: the 25
// stock man names plus the ded_ bones), or nullptr for the root and for a
// name it does not know. The aim of a bone carries every bone below it.
inline const char* AimDefaultParent(const char* bone)
{
    static const char* const table[][2] = {
        {"zebra", "bricho"},     {"hrudnik", "zebra"},     {"krk", "hrudnik"},         {"hlava", "krk"},
        {"ded_jaw", "hlava"},    {"lrameno", "hrudnik"},   {"prameno", "hrudnik"},     {"lbiceps", "lrameno"},
        {"pbiceps", "prameno"},  {"lloket", "lbiceps"},    {"ploket", "pbiceps"},      {"lruka", "lloket"},
        {"pruka", "ploket"},     {"zbran", "pruka"},       {"roura", "hrudnik"},       {"lzadek", "bricho"},
        {"pzadek", "bricho"},    {"lstehno", "lzadek"},    {"pstehno", "pzadek"},      {"lholen", "lstehno"},
        {"pholen", "pstehno"},   {"lchodidlo", "lholen"},  {"pchodidlo", "pholen"},    {"lprsty", "lchodidlo"},
        {"pprsty", "pchodidlo"}, {"ded_rib_l", "hrudnik"}, {"ded_rib_r", "hrudnik"},   {"ded_hang1", "hrudnik"},
        {"ded_hang2", "krk"},    {"ded_tail1", "bricho"},  {"ded_tail2", "ded_tail1"}, {"ded_tail3", "ded_tail2"}};
    if (!bone)
    {
        return nullptr;
    }
    for (const auto& row : table)
    {
        if (AimNameIs(row[0], bone))
        {
            return row[1];
        }
    }
    return nullptr;
}

// The share of the turn each bone takes when kjAim is used before kjAimBones:
// the lower spine a little, the chest, the neck and the head the rest (sum 1,
// so the head turns the full angle).
struct AimShare
{
    const char* bone;
    float share;
};
constexpr AimShare kAimDefaultBones[] = {{"zebra", 0.15f}, {"hrudnik", 0.25f}, {"krk", 0.30f}, {"hlava", 0.30f}};

} // namespace Poseidon::Kaiju
