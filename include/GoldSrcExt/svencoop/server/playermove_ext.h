#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

// Forward declaration matching GoldSrc HLSDK's `typedef struct playermove_s playermove_t;`.
struct playermove_s;

namespace goldsrcext
{
namespace svencoop
{

// Interface name passed to the Sven Co-op server DLL's CreateInterface factory.
inline constexpr const char* kSvenCoopPlayerMoveExtInterfaceName = "SvenCoopServerExt_PlayerMove_002";

// Sven Co-op server-side player movement audio hook extension interface.
//
// Provided natively by compatible Sven Co-op server DLLs (e.g. HLND2T
// SvenCoopSDK) via the game DLL's CreateInterface(), or synthesized by a
// plugin's legacy 32-bit bridge on original Sven Co-op binaries.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - All methods are noexcept.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class ISvenCoopPlayerMoveExt : public ::IBaseInterface
{
public:
    ~ISvenCoopPlayerMoveExt() noexcept override = default;

    // Hook around CPlayerMove::PlayStepSound(int stepType, float volume, bool isJump).
    // Passes the active playermove_s* directly so plugins never depend on private
    // CPlayerMove member offsets.
    virtual HookHandle RegisterPlayStepSoundHook(
        HookCallbackFn<void, playermove_s*, int, float, bool> callback,
        void*                                                 userData,
        std::int32_t                                          altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterPlayStepSoundHook(HookHandle handle) noexcept = 0;

    // Hook around PM_PlaySoundFX_SERVER(playerIndex, origin, channel, sample, volume, attenuation, flags, pitch).
    virtual HookHandle RegisterPlaySoundFXHook(
        HookCallbackFn<void, int, float*, int, const char*, float, float, int, int> callback,
        void*                                                                       userData,
        std::int32_t                                                                altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterPlaySoundFXHook(HookHandle handle) noexcept = 0;
};

} // namespace svencoop
} // namespace goldsrcext
