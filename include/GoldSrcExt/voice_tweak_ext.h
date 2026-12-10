#pragma once

#include <GoldSrcExt/base_interface.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcVoiceTweakExtInterfaceName = "GoldSrcClientExt_VoiceTweak_002";

// The voice controls, as HLSDK's VoiceTweakControl numbers them.
enum class VoiceTweakControl : std::uint32_t
{
    // The microphone's volume, from 0 to 1.
    MicrophoneVolume = 0,

    // How loud other players are, from 0 to 1.
    OtherSpeakerScale = 1,

    // The microphone's 20 dB boost: 1 on, 0 off.
    MicBoost = 2,
};

// Client-side service through which a plugin's own voice settings use the engine's voice controls, as GameUI's voice
// page does through the client's legacy IVoiceTweak table (cl_enginefuncs_s::pVoiceTweak). Starting and ending the
// voice test tell the client DLL (HUD_VoiceStatus).
//
// The client DLL and the plugins' hooks on HUD_VoiceStatus, which run while StartVoiceTweakMode or EndVoiceTweakMode
// of this service runs, must not call the service: such a call is refused and changes nothing. StartVoiceTweakMode
// then returns false, GetControlFloat and GetSpeakingVolume zero. While the GameUI starts or ends a test through the
// client's legacy table, the engine refuses starting and ending too; the controls and the speaking volume are not
// refused then.
//
// Where the engine has no mixer for the microphone (HLND2T on Linux), the volume and the boost set nothing. On a
// dedicated server the voice test does not start.
//
// Provided natively by compatible engines (e.g. HLND2T) via CreateInterface(),
// or synthesized by a plugin's legacy bridge on original 32-bit GoldSrc.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - Methods are noexcept, except StartVoiceTweakMode() and EndVoiceTweakMode(), which do not abort the frame either
//   (see Host Frame Aborts in README.md).
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcVoiceTweakExt : public ::IBaseInterface
{
public:
    ~IGoldSrcVoiceTweakExt() noexcept override = default;

    // Starts the voice test: the player's voice is echoed back without being sent to the server. Returns false when it
    // did not start: the engine has no voice (voice_enable 0), is testing already, or is starting or ending the test.
    virtual bool StartVoiceTweakMode() = 0;

    // Ends the voice test.
    virtual void EndVoiceTweakMode() = 0;

    virtual void  SetControlFloat(VoiceTweakControl control, float value) noexcept = 0;
    virtual float GetControlFloat(VoiceTweakControl control) noexcept             = 0;

    // The loudest sample of the voice the test last echoed, from 0 to 32768.
    virtual std::int32_t GetSpeakingVolume() noexcept = 0;
};

} // namespace goldsrcext
