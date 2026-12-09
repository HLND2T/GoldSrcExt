#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>
#include <GoldSrcExt/plugin.h>

#include <cstdint>

// Forward declaration matching GoldSrc HLSDK's `typedef struct cl_enginefuncs_s cl_enginefunc_t;`.
struct cl_enginefuncs_s;

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcBaseUIExtInterfaceName = "GoldSrcClientExt_BaseUI_004";

// Client-side whole-function hooks around the engine's own IBaseUI implementation ("BaseUI001"), the layer that
// loads vgui2, GameUI and the client DLL's VGUI2 interface and paints the VGUI2 panel tree.
//
// The hooks wrap the implementation, not one call site: they run for the engine's calls, for the calls the
// implementation makes to itself (e.g. Key_Event activating the GameUI on ESCAPE goes through the
// ActivateGameUI hooks) and for calls other modules make through the IBaseUI interface. A dedicated server
// never starts VGUI2, so none of them runs there.
//
// Provided natively by compatible engines (e.g. HLND2T) via CreateInterface(),
// or synthesized by a plugin's legacy bridge on original 32-bit GoldSrc.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - Methods are noexcept, except ActivateGameUI() and HideGameUI(), which do not abort the frame either (see Host Frame
//   Aborts in README.md).
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcBaseUIExt : public ::IBaseInterface
{
public:
    ~IGoldSrcBaseUIExt() noexcept override = default;

    // -------------------------------------------------------------------------
    // Startup and shutdown
    // -------------------------------------------------------------------------

    // Hook around IBaseUI::Initialize(CreateInterfaceFn* factories, int count): loads vgui2 and GameUI and
    // collects their factories. `factories` holds `count` factories, the engine's first. BaseUI_004: they are the
    // engine's own, of the type InterfaceFactoryFn names.
    virtual HookHandle RegisterInitializeHook(
        HookCallbackFn<void, InterfaceFactoryFn*, int> callback,
        void*                                          userData,
        std::int32_t                                   altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterInitializeHook(HookHandle handle) noexcept = 0;

    // Hook around IBaseUI::Start(cl_enginefuncs_s* engineFuncs, int interfaceVersion): creates the root panels
    // and starts GameUI and the client DLL's VGUI2 interface.
    virtual HookHandle RegisterStartHook(
        HookCallbackFn<void, cl_enginefuncs_s*, int> callback,
        void*                                        userData,
        std::int32_t                                 altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterStartHook(HookHandle handle) noexcept = 0;

    // Hook around IBaseUI::Shutdown(): shuts GameUI and vgui2 down and unloads them.
    virtual HookHandle RegisterShutdownHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterShutdownHook(HookHandle handle) noexcept = 0;

    // -------------------------------------------------------------------------
    // Input
    // -------------------------------------------------------------------------

    // Hook around IBaseUI::Key_Event(int down, int keynum, const char* binding). The engine calls it for every
    // key and mouse button before the client DLL sees the key. Returns nonzero when VGUI2 handled the key; the
    // engine then does not pass it to the client DLL, so returning nonzero keeps a key from the game.
    virtual HookHandle RegisterKeyEventHook(
        HookCallbackFn<int, int, int, const char*> callback,
        void*                                      userData,
        std::int32_t                               altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterKeyEventHook(HookHandle handle) noexcept = 0;

    // Hook around IBaseUI::CallEngineSurfaceAppHandler(void* event, void* userData), which passes a window
    // system event to the VGUI2 surface. `event` points to the host's SDL_Event, of the SDL major version
    // GetSDLMajorVersion() reports. Skipping the original keeps the event from VGUI2 only; the engine has
    // already handled it.
    virtual HookHandle RegisterCallEngineSurfaceAppHandlerHook(
        HookCallbackFn<void, void*, void*> callback,
        void*                              userData,
        std::int32_t                       altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterCallEngineSurfaceAppHandlerHook(HookHandle handle) noexcept = 0;

    // SDL major version of the events the CallEngineSurfaceAppHandler hooks receive (3 on HLND2T, 2 on
    // original GoldSrc).
    virtual std::int32_t GetSDLMajorVersion() const noexcept = 0;

    // -------------------------------------------------------------------------
    // Painting
    // -------------------------------------------------------------------------

    // Hook around IBaseUI::Paint(int x, int y, int right, int bottom): runs the GameUI and VGUI2 frames and paints
    // the VGUI2 panel tree over the frame, once per rendered frame. Code after CallNext paints over VGUI2.
    // right and bottom are the width and height of the output. x and y are 0 on HLND2T; original GoldSrc passes the
    // window's position on the desktop in windowed mode. They are not where drawing starts: draws are in pixels of the
    // output, with (0, 0) at its top left, so a plugin passes x and y on to CallNext and does not offset its draws by
    // them.
    virtual HookHandle RegisterPaintHook(
        HookCallbackFn<void, int, int, int, int> callback,
        void*                                    userData,
        std::int32_t                             altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterPaintHook(HookHandle handle) noexcept = 0;

    // -------------------------------------------------------------------------
    // GameUI and console visibility
    // -------------------------------------------------------------------------

    // Hook around IBaseUI::HideGameUI(): hides the GameUI and shows the client DLL's panels when a map is loaded.
    virtual HookHandle RegisterHideGameUIHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHideGameUIHook(HookHandle handle) noexcept = 0;

    // Hook around IBaseUI::ActivateGameUI(): shows the GameUI and hides the client DLL's panels.
    virtual HookHandle RegisterActivateGameUIHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterActivateGameUIHook(HookHandle handle) noexcept = 0;

    // Hook around IBaseUI::HideConsole().
    virtual HookHandle RegisterHideConsoleHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHideConsoleHook(HookHandle handle) noexcept = 0;

    // Hook around IBaseUI::ShowConsole().
    virtual HookHandle RegisterShowConsoleHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterShowConsoleHook(HookHandle handle) noexcept = 0;

    // BaseUI_002: show and hide the GameUI as IBaseUI::ActivateGameUI and HideGameUI do, through their hooks, for a
    // plugin's own GameUI (GameUI's menu calls them the same way). The host does not abort the frame while it runs
    // them, so a plugin calls them from any of its code (see Host Frame Aborts in README.md).
    virtual void ActivateGameUI() = 0;

    virtual void HideGameUI() = 0;
};

} // namespace goldsrcext
