#pragma once

// Script hold for vehicle headlights (issue #249).
//
// An AI-driven vehicle switches its headlights from the driver's combat mode:
// on at dusk while the driver is SAFE, off as soon as he turns AWARE/COMBAT or
// senses danger. The driver drifts between those modes on his own, so the
// lights flip on and off inside a few seconds. A staged shot needs to pin the
// lights, so `vehicle setLightsHold "ON" | "OFF" | "AUTO"` stores a hold that
// wins over both the AI rule and the player's headlight key.
//
// Pure helpers live here so the unit tests can pin the decision without a
// world, a scene or a crewed vehicle.

#include <cstdint>

namespace Poseidon
{

enum class VehicleLightHold : uint8_t
{
    Auto = 0, //!< no hold: AI rule (or the player's key) decides
    On = 1,   //!< headlights stay on while the vehicle has a crew commander
    Off = 2,  //!< headlights stay off
};

//! The stock AI headlight rule (TransportCore.cpp, Transport::Simulate):
//! lights come on once the night effect passes the vehicle's randomized
//! threshold, unless the driver is cautious or in danger.
inline bool AiWantsPilotLight(float nightEffect, float threshold, bool cautiousOrDanger)
{
    return nightEffect > threshold && !cautiousOrDanger;
}

//! Applies a script hold on top of whatever the AI or the player chose.
inline bool ApplyVehicleLightHold(VehicleLightHold hold, bool current)
{
    switch (hold)
    {
        case VehicleLightHold::On:
            return true;
        case VehicleLightHold::Off:
            return false;
        default:
            return current;
    }
}

namespace VehicleLightHoldDetail
{
inline char AsciiUpper(char c)
{
    return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
}

inline bool EqualsNoCase(const char* text, const char* upper)
{
    for (; *text && *upper; ++text, ++upper)
    {
        if (AsciiUpper(*text) != *upper)
        {
            return false;
        }
    }
    return *text == 0 && *upper == 0;
}
} // namespace VehicleLightHoldDetail

//! Parses "ON", "OFF" or "AUTO" (any case). Returns false and leaves `out`
//! untouched for anything else.
inline bool ParseVehicleLightHold(const char* text, VehicleLightHold& out)
{
    if (!text)
    {
        return false;
    }
    if (VehicleLightHoldDetail::EqualsNoCase(text, "ON"))
    {
        out = VehicleLightHold::On;
        return true;
    }
    if (VehicleLightHoldDetail::EqualsNoCase(text, "OFF"))
    {
        out = VehicleLightHold::Off;
        return true;
    }
    if (VehicleLightHoldDetail::EqualsNoCase(text, "AUTO"))
    {
        out = VehicleLightHold::Auto;
        return true;
    }
    return false;
}

inline const char* VehicleLightHoldName(VehicleLightHold hold)
{
    switch (hold)
    {
        case VehicleLightHold::On:
            return "ON";
        case VehicleLightHold::Off:
            return "OFF";
        default:
            return "AUTO";
    }
}

} // namespace Poseidon
