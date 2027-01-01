#include <Poseidon/Dev/Diag/DiagModes.hpp>

#if _ENABLE_DIAGS

#include <Poseidon/Foundation/Platform/AppConfig.hpp>
#include <Poseidon/Network/NetworkConfig.hpp>

namespace Poseidon
{
template <>
const Foundation::EnumName* Foundation::GetEnumNames(DiagEnable)
{
    static const EnumName names[] = {DIAG_ENABLE_ENUM(DiagEnable, DE, ENUM_NAME) EnumName()};
    return names;
}

template <>
const Foundation::EnumName* Foundation::GetEnumNames(DiagDrawMode)
{
    static const EnumName names[] = {DIAG_DRAW_MODE_ENUM(DiagDrawMode, DDM, ENUM_NAME) EnumName()};
    return names;
}
} // namespace Poseidon

namespace Poseidon::Dev
{
int DiagMode = 0;
DiagDrawMode DiagDrawModeState = DDMNormal;

bool DiagsAvailable()
{
    return Foundation::AppConfig::Instance().DevMode() && !IsDedicatedServer();
}

bool SetDiagBits(int bits, bool on)
{
    if (!DiagsAvailable())
        return false;
    if (on)
        DiagMode |= bits;
    else
        DiagMode &= ~bits;
    return true;
}

bool SetDiagDrawMode(DiagDrawMode mode)
{
    if (!DiagsAvailable())
        return false;
    DiagDrawModeState = mode;
    return true;
}
} // namespace Poseidon::Dev

#endif
