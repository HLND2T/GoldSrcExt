#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcClientVGUIExtInterfaceName = "GoldSrcClientExt_ClientVGUI_002";

// Client-side whole-function hooks around the engine's calls into the client DLL's IClientVGUI ("VClientVGUI001"),
// the calls that show and hide the client DLL's VGUI2 panels as the GameUI comes and goes.
//
// The hooks wrap the engine's call sites, not the client DLL. They run whether or not the client DLL provides
// IClientVGUI; the original then does nothing, so a plugin can show and hide panels of its own for any client
// DLL. A dedicated server never starts VGUI2, so none of them runs there.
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
class IGoldSrcClientVGUIExt : public ::IBaseInterface
{
public:
    ~IGoldSrcClientVGUIExt() noexcept override = default;

    // Hook around the IClientVGUI::ActivateClientUI() call made when the GameUI hides while a map is loaded.
    virtual HookHandle RegisterActivateClientUIHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterActivateClientUIHook(HookHandle handle) noexcept = 0;

    // Hook around the IClientVGUI::HideClientUI() call made when the GameUI is activated.
    virtual HookHandle RegisterHideClientUIHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHideClientUIHook(HookHandle handle) noexcept = 0;

    // Hook around the IClientVGUI::HideScoreBoard() call made when the GameUI is activated, after HideClientUI.
    virtual HookHandle RegisterHideScoreBoardHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHideScoreBoardHook(HookHandle handle) noexcept = 0;

    // Hook around the IClientVGUI::HideAllVGUIMenu() call made when loading stops without a connected game, e.g.
    // after a failed connection or a disconnect.
    virtual HookHandle RegisterHideAllVGUIMenuHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHideAllVGUIMenuHook(HookHandle handle) noexcept = 0;
};

} // namespace goldsrcext
