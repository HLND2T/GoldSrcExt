#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

// Forward declarations matching GoldSrc HLSDK types.
struct edict_s;
struct model_s;
struct movevars_s;

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcServerPhysicsExtInterfaceName = "GoldSrcServerExt_Physics_002";

// Layout-exact POD mirror of GoldSrc HLSDK's anonymous `trace_t` struct.
// Avoids pulling HLSDK headers into GoldSrcExt while keeping strong typing
// across the DLL boundary on both 32-bit and 64-bit targets.
struct GoldSrcTrace
{
    std::int32_t allsolid;
    std::int32_t startsolid;
    std::int32_t inopen;
    std::int32_t inwater;
    float        fraction;
    float        endpos[3];
    float        planeNormal[3];
    float        planeDist;
    edict_s*     ent;
    std::int32_t hitgroup;
};

// Server-side physics interception, entity pushing, world model inspection,
// and movevars override extension interface.
//
// Provided natively by compatible engines (e.g. HLND2T) via CreateInterface(),
// or synthesized by a plugin's legacy 32-bit bridge on original GoldSrc.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - Queries are noexcept. PushEntity() and TestEntityPositionEx() run engine and game code that may abort the frame
//   (see Host Frame Aborts in README.md) and are not.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcServerPhysicsExt : public ::IBaseInterface
{
public:
    ~IGoldSrcServerPhysicsExt() noexcept override = default;

    // -------------------------------------------------------------------------
    // Whole-function hook chains
    // -------------------------------------------------------------------------

    // Hook around SV_Physics (passes frame delta in seconds).
    virtual HookHandle RegisterPhysicsHook(
        HookCallbackFn<void, double> callback,
        void*                        userData,
        std::int32_t                 altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterPhysicsHook(HookHandle handle) noexcept = 0;

    // Hook around SV_PushEntity. `outTrace` may be nullptr when callers do not
    // require the resulting trace (e.g. secondary pushes via CallOriginal).
    virtual HookHandle RegisterPushEntityHook(
        HookCallbackFn<void, edict_s*, const float*, GoldSrcTrace*> callback,
        void*                                                       userData,
        std::int32_t                                                altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterPushEntityHook(HookHandle handle) noexcept = 0;

    // Hook around SV_PushMove(edict_t* pusher, float movetime).
    virtual HookHandle RegisterPushMoveHook(
        HookCallbackFn<void, edict_s*, float> callback,
        void*                                 userData,
        std::int32_t                          altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterPushMoveHook(HookHandle handle) noexcept = 0;

    // Hook around SV_PushRotate(edict_t* pusher, float movetime).
    virtual HookHandle RegisterPushRotateHook(
        HookCallbackFn<int, edict_s*, float> callback,
        void*                                userData,
        std::int32_t                         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterPushRotateHook(HookHandle handle) noexcept = 0;

    // Hook around SV_WriteMovevarsToClient(sizebuf_t* message).
    // `movevars` points to the mutable movevars struct serialized by the engine.
    virtual HookHandle RegisterWriteMovevarsHook(
        HookCallbackFn<void, void*, movevars_s*> callback,
        void*                                    userData,
        std::int32_t                             altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterWriteMovevarsHook(HookHandle handle) noexcept = 0;

    // -------------------------------------------------------------------------
    // Engine queries & physics helpers
    // -------------------------------------------------------------------------

    virtual int GetBuildNumber() const noexcept = 0;

    // Seconds simulated by the current server physics step, the same value RegisterPhysicsHook callbacks receive.
    // This is what host_frametime means to server code on original GoldSrc. A host that renders faster than it
    // simulates returns the simulation step, not the duration of a rendered frame.
    // Use it only while the server runs a frame or its activation steps. It may be 0, for example outside of them or
    // on the frame that resumes a paused server, so check it before dividing.
    virtual double GetHostFrametime() const noexcept = 0;

    virtual int         GetMaxPrecachedModels() const noexcept           = 0;
    virtual model_s*    GetPrecachedModelByIndex(int index) const noexcept = 0;
    virtual movevars_s* GetServerMoveVars() noexcept                     = 0;

    // Invoke SV_PushEntity through the active hook chain.
    // `outTrace` is optional and may be nullptr.
    virtual void PushEntity(edict_s* ent, const float push[3], GoldSrcTrace* outTrace) = 0;

    // Test whether `ent` overlaps world geometry or push/noclip solid entities
    // (respecting groupinfo and pfnShouldCollide). If overlapping, updates
    // global trace fields and returns the blocking edict; otherwise nullptr.
    virtual edict_s* TestEntityPositionEx(edict_s* ent) = 0;
};

} // namespace goldsrcext
