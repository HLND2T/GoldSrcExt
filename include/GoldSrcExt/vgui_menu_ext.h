#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcVGUIMenuExtInterfaceName = "GoldSrcClientExt_VGUIMenu_001";

// Client-side whole-function hook around the client DLL's opening of one of its own VGUI menus
// (TeamFortressViewport::ShowVGUIMenu of the HLSDK's client DLLs): the team menu, the MOTD, the map
// briefing and the like, whatever opens them (a command, the server's VGUIMenu or MOTD message, a button of another
// menu). Through it a plugin showing a UI of its own for a menu keeps the client DLL's from opening.
//
// The client DLL takes part: it obtains the interface through the engine's factory (its own, or the one the engine
// hands it through IGoldSrcClientEngineFactory, client_engine_factory.h) and calls ShowVGUIMenu() where it is about to
// open a menu, after its own checks (demo playback, intermission, the menu already open). A client DLL that does not
// leaves its menus to itself, and the hooks never run.
//
// The host does not abort the frame while it runs the hooks (see Host Frame Aborts in README.md): they run inside the
// client DLL, which never aborts, so they call only what the client DLL may call. A dedicated server never runs them.
//
// Provided natively by compatible engines (e.g. HLND2T) via CreateInterface().
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - All methods are noexcept.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcVGUIMenuExt : public ::IBaseInterface
{
public:
    ~IGoldSrcVGUIMenuExt() noexcept override = default;

    // For plugins: hook around the opening of the client DLL's menu `menuId`, the client DLL's own number of the menu
    // (its MENU_* constants: Sven Co-op's map briefing is 4, its MOTD 5, and 9 and 10 switch an open text window to
    // them; Half-Life's and Counter-Strike's map briefing and MOTD are 4 and 5 as well, their other numbers differ).
    // `szMapName` is the map whose briefing the client DLL shows (the name the server's VGUIMenu message last sent with
    // the briefing), empty when the client DLL has none; never null. Both are read only during the call.
    //
    // The original lets the client DLL open its menu. A hook that does not call CallNext keeps it closed.
    virtual HookHandle RegisterShowVGUIMenuHook(
        HookCallbackFn<void, std::int32_t, const char*> callback,
        void*                                           userData,
        std::int32_t                                    altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterShowVGUIMenuHook(HookHandle handle) noexcept = 0;

    // For the client DLL: runs the hooks before it opens its menu `menuId`, with the map whose briefing it shows, or
    // null or empty for none. Returns true when the client DLL is to open its menu, false when a hook kept it closed.
    virtual bool ShowVGUIMenu(std::int32_t menuId, const char* szMapName) noexcept = 0;
};

} // namespace goldsrcext
