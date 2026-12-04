#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

// Forward declarations matching GoldSrc HLSDK's `edict_t` / `entvars_t`.
struct edict_s;
struct entvars_s;

namespace goldsrcext
{
namespace svencoop
{

// Interface name passed to the Sven Co-op server DLL's CreateInterface factory.
inline constexpr const char* kSvenCoopEntityHooksExtInterfaceName = "SvenCoopServerExt_EntityHooks_002";

// Identifies which entity class's TraceAttack implementation is being invoked.
enum class EntityTraceAttackKind : std::int32_t
{
    kBaseMonster   = 0,
    kApache        = 1,
    kOsprey        = 2,
    kTurret        = 3,
    kBreakable     = 4,
    kPlayer        = 5,
    kGargantua     = 6,
    kZombie        = 7,
    kZombieBarney  = 8,
    kZombieSoldier = 9,
};

// Identifies which monster class's TakeDamage implementation is being invoked.
enum class MonsterTakeDamageKind : std::int32_t
{
    kBaseMonster = 0,
    kApache      = 1,
    kTurret      = 2,
    kSentry      = 3,
    kGargantua   = 4,
    kBabyGarg    = 5,
    kBigMomma    = 6,
};

// Identifies which monster class's GetScheduleOfType implementation is being invoked.
enum class MonsterScheduleKind : std::int32_t
{
    kBaseMonster = 0,
    kRoboGrunt   = 1,
    kBarney      = 2,
};

// Sven Co-op server-side entity combat, relationship, and weapon hook extension interface.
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
class ISvenCoopEntityHooksExt : public ::IBaseInterface
{
public:
    ~ISvenCoopEntityHooksExt() noexcept override = default;

    // Hook around TraceAttack(pevAttacker, flDamage, vecDir, ptr, bitsDamageType)
    // for CBaseMonster, CApache, COsprey, CBaseTurret, and CBreakable.
    // Passes `entityEdict` directly so plugins never depend on private CBaseEntity
    // member offsets; `vecDir` points to 3 floats and `traceResult` points to HLSDK TraceResult.
    virtual HookHandle RegisterTraceAttackHook(
        HookCallbackFn<void, EntityTraceAttackKind, void*, edict_s*, entvars_s*, float, const float*, void*, int> callback,
        void*                                                                                                     userData,
        std::int32_t                                                                                              altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterTraceAttackHook(HookHandle handle) noexcept = 0;

    // Hook around CBreakable::TakeDamage(pevInflictor, pevAttacker, flDamage, bitsDamageType).
    virtual HookHandle RegisterBreakableTakeDamageHook(
        HookCallbackFn<int, void*, entvars_s*, entvars_s*, float, int> callback,
        void*                                                          userData,
        std::int32_t                                                   altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterBreakableTakeDamageHook(HookHandle handle) noexcept = 0;

    // Hook around breakable death (Killed(pevAttacker, iGib) on func_breakable).
    virtual HookHandle RegisterBreakableKilledHook(
        HookCallbackFn<void, void*, entvars_s*, int> callback,
        void*                                        userData,
        std::int32_t                                 altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterBreakableKilledHook(HookHandle handle) noexcept = 0;

    // Hook around CBasePlayer::TakeDamage(pevInflictor, pevAttacker, flDamage, bitsDamageType).
    // Supports both pre-hook argument modification and post-hook observation via chain->CallNext(...).
    virtual HookHandle RegisterPlayerTakeDamageHook(
        HookCallbackFn<int, void*, entvars_s*, entvars_s*, float, int> callback,
        void*                                                          userData,
        std::int32_t                                                   altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterPlayerTakeDamageHook(HookHandle handle) noexcept = 0;

    // Hook around CBasePlayer::TakeHealth(flHealth, bitsDamageType, healthCap).
    virtual HookHandle RegisterPlayerTakeHealthHook(
        HookCallbackFn<bool, void*, float, int, int> callback,
        void*                                        userData,
        std::int32_t                                 altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterPlayerTakeHealthHook(HookHandle handle) noexcept = 0;

    // Hook around CBaseEntity::IRelationship(pOther, ignoreNoTarget).
    virtual HookHandle RegisterEntityRelationshipHook(
        HookCallbackFn<int, void*, void*, bool> callback,
        void*                                   userData,
        std::int32_t                            altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterEntityRelationshipHook(HookHandle handle) noexcept = 0;

    // Hook around CBarnacleGrappleTongue::GetMonsterType(pEntity).
    virtual HookHandle RegisterGrappleGetMonsterTypeHook(
        HookCallbackFn<int, void*, void*> callback,
        void*                             userData,
        std::int32_t                      altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterGrappleGetMonsterTypeHook(HookHandle handle) noexcept = 0;

    // Hook around monster TakeDamage(pevInflictor, pevAttacker, flDamage, bitsDamageType).
    virtual HookHandle RegisterMonsterTakeDamageHook(
        HookCallbackFn<int, MonsterTakeDamageKind, void*, edict_s*, entvars_s*, entvars_s*, float, int> callback,
        void*                                                                                           userData,
        std::int32_t                                                                                    altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterMonsterTakeDamageHook(HookHandle handle) noexcept = 0;

    // Hook around CBaseEntity::FireBullets(...).
    // `vecSrc`, `vecDirShooting`, and `vecSpread` each point to 3 floats.
    virtual HookHandle RegisterFireBulletsHook(
        HookCallbackFn<void, void*, edict_s*, std::uint32_t, const float*, const float*, const float*, float, int, int, int, entvars_s*, int> callback,
        void*                                                                                                                                  userData,
        std::int32_t                                                                                                                           altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterFireBulletsHook(HookHandle handle) noexcept = 0;

    // Hook around GetScheduleOfType(int scheduleType) on monsters.
    // Returns opaque Schedule_t*.
    virtual HookHandle RegisterMonsterGetScheduleOfTypeHook(
        HookCallbackFn<void*, MonsterScheduleKind, void*, edict_s*, int> callback,
        void*                                                            userData,
        std::int32_t                                                     altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterMonsterGetScheduleOfTypeHook(HookHandle handle) noexcept = 0;

    // Hook around CPlayerAmmo::AddAmmo(CBaseEntity* other).
    virtual HookHandle RegisterPlayerAmmoAddHook(
        HookCallbackFn<bool, void*, edict_s*, void*, edict_s*> callback,
        void*                                                  userData,
        std::int32_t                                           altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterPlayerAmmoAddHook(HookHandle handle) noexcept = 0;
};

} // namespace svencoop
} // namespace goldsrcext
