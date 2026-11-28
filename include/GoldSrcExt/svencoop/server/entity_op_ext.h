#pragma once

#include <GoldSrcExt/entity_op_ext.h>

namespace goldsrcext
{
namespace svencoop
{

// Interface name passed to the Sven Co-op server DLL's CreateInterface factory.
inline constexpr const char* kSvenCoopEntityOpExtInterfaceName = "SvenCoopServerExt_EntityOp_001";

// Sven Co-op server-side entity operation extension interface.
//
// Single-inherits from ::goldsrcext::IGoldSrcEntityOpExt so Sven Co-op plugins
// can query a single interface ("SvenCoopServerExt_EntityOp_001") for both
// portable GoldSrc entity operations and Sven Co-op-specific virtual methods,
// while the server DLL can expose the same singleton under both
// kGoldSrcEntityOpExtInterfaceName and kSvenCoopEntityOpExtInterfaceName with
// zero pointer adjustment.
//
// ABI compatibility policy:
// - Single-inherits from IGoldSrcEntityOpExt with no data members and no STL types.
// - Never overloads base virtual function names (avoids C++ name hiding and
//   MSVC reverse-order overloaded vtable slot pitfalls).
// - All methods are noexcept.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class ISvenCoopEntityOpExt : public ::goldsrcext::IGoldSrcEntityOpExt
{
public:
    ~ISvenCoopEntityOpExt() noexcept override = default;

    // Sven Co-op CBaseEntity::TakeHealth(flHealth, bitsDamageType, health_cap).
    // Pass healthCap = 0 for default max_health behavior.
    virtual bool TakeHealthCap(edict_s* entity, float health, int bitsDamageType, int healthCap) noexcept = 0;

    // Sven Co-op CBaseEntity::TakeArmor(flArmor, bitsDamageType, armor_cap).
    // Pass armorCap = 0 for default armor cap behavior.
    virtual bool TakeArmor(edict_s* entity, float armor, int bitsDamageType, int armorCap) noexcept = 0;

    // Sven Co-op revival virtual methods on CBaseEntity.
    virtual bool IsRevivable(const edict_s* entity) const noexcept            = 0;
    virtual void BeginRevive(edict_s* entity, float timeUntilRevive) noexcept = 0;
    virtual void EndRevive(edict_s* entity, float timeUntilRevive) noexcept   = 0;

    // Combat, visibility, and ammo operations (safe on nullptr / freed edicts).
    virtual bool IsMonster(const edict_s* /*entity*/) const noexcept { return false; }
    virtual int  Classify(const edict_s* /*entity*/) const noexcept { return 0; }
    virtual bool BodyTarget(const edict_s* /*entity*/, const float /*posSrc*/[3], float /*outTarget*/[3]) const noexcept { return false; }
    virtual int  IRelationship(const edict_s* /*entity*/, const edict_s* /*other*/, bool /*ignoreNoTarget*/) const noexcept { return 0; }
    virtual bool FVisible(const edict_s* /*entity*/, const edict_s* /*other*/, bool /*ignoreGlass*/) const noexcept { return false; }
    virtual bool IsFacing(const edict_s* /*entity*/, const entvars_s* /*pevOther*/, float /*tolerance*/) const noexcept { return false; }
    virtual int  GiveAmmo(edict_s* /*entity*/, int /*amount*/, const char* /*name*/, int /*maxCarry*/, bool /*fromWeapon*/) noexcept { return -1; }

    // CBaseMonster property accessors (return neutral values / no-op on non-monsters).
    virtual const char* GetMonsterFormattedName(const edict_s* /*monster*/) const noexcept { return ""; }
    virtual edict_s*    GetMonsterEnemy(const edict_s* /*monster*/) const noexcept { return nullptr; }
    virtual void        SetMonsterEnemy(edict_s* /*monster*/, edict_s* /*enemy*/) noexcept {}
    virtual float       GetMonsterFieldOfView(const edict_s* /*monster*/) const noexcept { return 0.0f; }
    virtual void        SetMonsterFieldOfView(edict_s* /*monster*/, float /*fov*/) noexcept {}
    virtual float       GetMonsterDistTooFar(const edict_s* /*monster*/) const noexcept { return 0.0f; }
    virtual void        SetMonsterDistTooFar(edict_s* /*monster*/, float /*dist*/) noexcept {}
    virtual float       GetMonsterDistLook(const edict_s* /*monster*/) const noexcept { return 0.0f; }
    virtual void        SetMonsterDistLook(edict_s* /*monster*/, float /*dist*/) noexcept {}
};

} // namespace svencoop
} // namespace goldsrcext
