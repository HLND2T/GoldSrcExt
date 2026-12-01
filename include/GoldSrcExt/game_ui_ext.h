#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcGameUIExtInterfaceName = "GoldSrcClientExt_GameUI_001";

// Client-side whole-function hooks around the engine's calls into GameUI's IGameUI ("GameUI007").
//
// The hooks wrap the engine's call sites, not GameUI itself: calls GameUI makes to itself are not covered. They
// run only where the engine calls GameUI, i.e. after GameUI has loaded; a dedicated server never loads it.
// Overriding a result changes what the engine decides from it (e.g. whether ESCAPE hides or shows the GameUI,
// whether the HUD is drawn, whether the client DLL gets the mouse back), not GameUI's own state.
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
class IGoldSrcGameUIExt : public ::IBaseInterface
{
public:
    ~IGoldSrcGameUIExt() noexcept override = default;

    // Hook around the engine's IGameUI::RunFrame() call, made once per painted frame before VGUI2 runs its frame.
    virtual HookHandle RegisterRunFrameHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterRunFrameHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IGameUI::IsGameUIActive() calls: whether the GameUI (main menu, dialogs) is shown.
    virtual HookHandle RegisterIsGameUIActiveHook(
        HookCallbackFn<bool> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterIsGameUIActiveHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IGameUI::HasExclusiveInput() calls: whether the GameUI takes the mouse and keyboard
    // from the game.
    virtual HookHandle RegisterHasExclusiveInputHook(
        HookCallbackFn<bool> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHasExclusiveInputHook(HookHandle handle) noexcept = 0;
};

} // namespace goldsrcext
