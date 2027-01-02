#pragma once

#include <GoldSrcExt/base_interface.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcNativeHudExtInterfaceName = "GoldSrcClientExt_NativeHud_001";

// Interface name passed to the client DLL's CreateInterface factory.
inline constexpr const char* kGoldSrcClientNativeHudInterfaceName = "GoldSrcClientDll_NativeHud_001";

// Opaque handle identifying a suppression of native HUD elements. Zero represents an invalid or released one.
using NativeHudSuppressionHandle = std::uint64_t;

inline constexpr NativeHudSuppressionHandle kInvalidNativeHudSuppressionHandle = 0;

// Elements of the client DLL's own HUD, as Half-Life's client DLL draws them (CHudBase elements of CHud::Redraw), the
// engine's crosshair and the client DLL's scoreboard. Combine with bitwise or. A client DLL without an element (Sven
// Co-op has no death notices; only Counter-Strike has a round timer, account balance, buy zone icon and C4 status icon)
// does not report it as supported. The client DLL's other VGUI panels (the spectator bar, the voice labels) are not HUD
// elements.
enum NativeHudElementFlags : std::uint32_t
{
    // The health value (CHudHealth), without the damage tiles and the pain direction.
    kNativeHudHealth = 1u << 0,

    // The tiles of the kinds of damage taken and the pain direction (CHudHealth's DrawDamage and DrawPain).
    kNativeHudDamage = 1u << 1,

    // The armor value (CHudBattery).
    kNativeHudBattery = 1u << 2,

    // The ammunition of the weapon in hand, the secondary ammunition and the pickup history (CHudAmmo,
    // CHudAmmoSecondary, HistoryResource).
    kNativeHudAmmo = 1u << 3,

    // The weapon selection list (CHudAmmo's DrawWList).
    kNativeHudWeaponSelect = 1u << 4,

    // The flashlight and its battery (CHudFlashlight).
    kNativeHudFlashlight = 1u << 5,

    // The crosshair of the weapon in hand: the engine's (SetCrosshair, drawn after HUD_Redraw) and a client DLL's own
    // (Sven Co-op's CHudCrosshair).
    kNativeHudCrosshair = 1u << 6,

    // The death notices (CHudDeathNotice).
    kNativeHudDeathNotice = 1u << 7,

    // The scoreboard, a VGUI panel (Counter-Strike's a VGUI2 one). Suppressed, it does not open, whatever asks for it:
    // the score key, the intermission or a menu. One that is open already stays until the client DLL closes it.
    kNativeHudScoreBoard = 1u << 8,

    // The time left in Counter-Strike's round (CHudRoundTimer), without the spectator bar's.
    kNativeHudRoundTimer = 1u << 9,

    // Counter-Strike's account balance and its change indicator (CHudAccountBalance).
    kNativeHudMoney = 1u << 10,

    // Counter-Strike's buy zone status icon ("buyzone" of CHudStatusIcons), leaving the other status icons drawing.
    kNativeHudBuyZone = 1u << 11,

    // Counter-Strike's C4 status icon ("c4" of CHudStatusIcons), leaving the other status icons drawing.
    kNativeHudC4 = 1u << 12,

    // The elements only Counter-Strike has: another game's client DLL leaves them out of its supported ones. It grows with
    // the elements added to it.
    kNativeHudCounterStrikeOnly = kNativeHudRoundTimer | kNativeHudMoney | kNativeHudBuyZone | kNativeHudC4,

    kNativeHudAll = kNativeHudHealth | kNativeHudDamage | kNativeHudBattery | kNativeHudAmmo | kNativeHudWeaponSelect |
                    kNativeHudFlashlight | kNativeHudCrosshair | kNativeHudDeathNotice | kNativeHudScoreBoard |
                    kNativeHudCounterStrikeOnly,
};

// Client-side service through which plugins that draw HUD elements of their own keep the client DLL from drawing the
// native ones they replace.
//
// Only the drawing is suppressed: a suppressed element still receives its user messages and runs everything its draw
// runs besides drawing (timers, expiring entries, closing menus and the weapon selection), so the client DLL's state
// stays as it would be and the element draws again, as it would have, once released.
//
// Suppressions are counted: an element stays suppressed while any suppression names it. The engine suppresses its
// crosshair itself and passes the other elements on to the client DLL through IGoldSrcClientNativeHud, when the
// client DLL provides it; otherwise those elements keep drawing. Suppressions taken before the client DLL loads apply
// once it does. On a dedicated server they are counted but suppress nothing.
//
// Provided natively by compatible engines (e.g. HLND2T) via CreateInterface(),
// or synthesized by a plugin's legacy bridge on original 32-bit GoldSrc.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - All methods are noexcept.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcNativeHudExt : public ::IBaseInterface
{
public:
    ~IGoldSrcNativeHudExt() noexcept override = default;

    // Suppresses the drawing of the elements `flags` names (NativeHudElementFlags) until ReleaseNativeHudSuppression().
    // Takes effect from the next frame drawn. Returns kInvalidNativeHudSuppressionHandle when `flags` is zero or has
    // unknown bits, or on failure.
    virtual NativeHudSuppressionHandle AcquireNativeHudSuppression(std::uint32_t flags) noexcept = 0;

    // Releases a suppression. Returns true if the handle was active and is now released.
    virtual bool ReleaseNativeHudSuppression(NativeHudSuppressionHandle handle) noexcept = 0;

    // NativeHudElementFlags currently suppressed by all suppressions together, whether or not anything draws them.
    virtual std::uint32_t GetSuppressedNativeHud() const noexcept = 0;

    // NativeHudElementFlags whose drawing a suppression stops: the engine's crosshair and the elements the loaded client
    // DLL reports through IGoldSrcClientNativeHud. Zero for the client DLL's elements before it loads or without it.
    virtual std::uint32_t GetSuppressibleNativeHud() const noexcept = 0;
};

// What a client DLL provides, through its own CreateInterface, for the engine to suppress the drawing of its HUD
// elements (IGoldSrcNativeHudExt). Plugins use IGoldSrcNativeHudExt instead.
//
// ABI compatibility policy: as IGoldSrcNativeHudExt.
class IGoldSrcClientNativeHud : public ::IBaseInterface
{
public:
    ~IGoldSrcClientNativeHud() noexcept override = default;

    // NativeHudElementFlags of the elements the client DLL has and can suppress.
    virtual std::uint32_t GetSupportedElements() const noexcept = 0;

    // Suppresses the drawing of the elements `flags` names, replacing the previous set, from the next HUD_Redraw.
    // Bits of elements the client DLL does not support are ignored. The set lasts until changed: across maps,
    // HUD_VidInit and the HUD's resets.
    virtual void SetSuppressedElements(std::uint32_t flags) noexcept = 0;
};

} // namespace goldsrcext
