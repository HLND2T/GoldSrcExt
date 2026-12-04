#pragma once

#include <GoldSrcExt/base_interface.h>

// Forward declarations matching GoldSrc HLSDK's `edict_t` / `entvars_t`.
struct edict_s;
struct entvars_s;

namespace goldsrcext
{

// Interface name passed to the game/server DLL's CreateInterface factory.
inline constexpr const char* kGoldSrcEntityOpExtInterfaceName = "GoldSrcServerExt_EntityOp_002";

// Portable GoldSrc server-side entity operation extension interface.
//
// Provided natively by compatible GoldSrc game DLLs (e.g. HLND2T GoldSrcSDK
// / SvenCoopSDK) via the game DLL's CreateInterface(), or synthesized by a
// plugin's legacy 32-bit bridge on original GoldSrc binaries.
//
// All entity operations take `edict_s*` / `entvars_s*` handles rather than
// private `CBaseEntity*` pointers so plugins never depend on private class
// layouts or vtable indices across 32-bit/64-bit targets or compilers.
// Passing nullptr or a freed/uninitialized edict is safe and returns a
// neutral value (nullptr / false / 0 / no-op).
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - Queries are noexcept. The entity operations run the entity's game code, which may abort the frame (see Host
//   Frame Aborts in README.md), and are not.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; mod-specific interfaces (such as ISvenCoopEntityOpExt)
//   may single-inherit directly from this interface, so adding or reordering
//   virtual methods here is strictly forbidden. Breaking changes or additions
//   require a new versioned interface.
class IGoldSrcEntityOpExt : public ::IBaseInterface
{
public:
    ~IGoldSrcEntityOpExt() noexcept override = default;

    // Resolve an entity's edict_s* from opaque pvPrivateData without relying
    // on private CBaseEntity::pev member offsets.
    virtual edict_s* PrivateDataToEdict(const void* privateData) const noexcept = 0;

    // Entity classification and liveness queries (safe on nullptr / freed edicts).
    virtual bool IsPlayer(const edict_s* entity) const noexcept = 0;
    virtual bool IsAlive(const edict_s* entity) const noexcept  = 0;

    // Polymorphic virtual entity operations dispatched natively inside the server DLL.
    // For TraceAttack, `direction` points to 3 floats (nullptr treated as {0, 0, 0})
    // and `traceResult` points to an HLSDK TraceResult (nullptr is a safe no-op).
    virtual void     Precache(edict_s* entity)                                                                            = 0;
    virtual void     TraceAttack(edict_s* entity, entvars_s* attacker, float damage, const float* direction, void* traceResult, int bitsDamageType) = 0;
    virtual int      TakeDamage(edict_s* entity, entvars_s* inflictor, entvars_s* attacker, float damage, int bitsDamageType) = 0;
    virtual bool     TakeHealth(edict_s* entity, float health, int bitsDamageType)                                        = 0;
    virtual void     Killed(edict_s* entity, entvars_s* attacker, int gib)                                                = 0;
    virtual edict_s* Respawn(edict_s* entity)                                                                             = 0;
    virtual void     Use(edict_s* entity, edict_s* activator, edict_s* caller, int useType, float value)                  = 0;
};

} // namespace goldsrcext
