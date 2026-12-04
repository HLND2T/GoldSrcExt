#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcGameUIExtInterfaceName = "GoldSrcClientExt_GameUI_003";

// Client-side whole-function hooks around the engine's calls into GameUI's IGameUI ("GameUI007").
//
// The hooks wrap the engine's call sites, not GameUI itself: calls GameUI makes to itself are not covered. They
// run only where the engine calls GameUI, i.e. after GameUI has loaded; a dedicated server never loads it.
// Overriding a result changes what the engine decides from it (e.g. whether ESCAPE hides or shows the GameUI,
// whether the HUD is drawn, whether the client DLL gets the mouse back), not GameUI's own state.
//
// The notification hooks (connecting, loading, the progress bars, disconnecting) let a plugin follow the client's
// connection the way GameUI does, e.g. to show a loading screen of its own; omitting CallNext keeps the notification
// from GameUI. String arguments are borrowed for the duration of the call and may be null where GameUI's own
// arguments may be.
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

    // Hook around the engine's IGameUI::ConnectToServer(game, address, port) call: the client has finished signing on
    // to a server and is in the game. `game` is the game directory; `address` holds the server's four IPv4 address
    // bytes in network order (the local address for a local server) and `port` its port in host order.
    virtual HookHandle RegisterConnectToServerHook(
        HookCallbackFn<void, const char*, int, int> callback,
        void*                                       userData,
        std::int32_t                                altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterConnectToServerHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IGameUI::DisconnectFromServer() call: the client has left the server.
    virtual HookHandle RegisterDisconnectFromServerHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterDisconnectFromServerHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IGameUI::OnDisconnectFromServer(failureCode, username) call: the server disconnected
    // the client for a Steam login failure. `failureCode` is the engine's ESteamLoginFailure value.
    virtual HookHandle RegisterOnDisconnectFromServerHook(
        HookCallbackFn<void, int, const char*> callback,
        void*                                  userData,
        std::int32_t                           altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterOnDisconnectFromServerHook(HookHandle handle) noexcept = 0;

    // Hooks around the engine's IGameUI::LoadingStarted(resourceType, resourceName) and
    // IGameUI::LoadingFinished(resourceType, resourceName) calls: ("level", map name) around loading a map and
    // ("transition", "") around a level transition.
    virtual HookHandle RegisterLoadingStartedHook(
        HookCallbackFn<void, const char*, const char*> callback,
        void*                                          userData,
        std::int32_t                                   altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterLoadingStartedHook(HookHandle handle) noexcept = 0;

    virtual HookHandle RegisterLoadingFinishedHook(
        HookCallbackFn<void, const char*, const char*> callback,
        void*                                          userData,
        std::int32_t                                   altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterLoadingFinishedHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IGameUI::StartProgressBar(progressType, steps) call: the loading progress bar of a
    // multiplayer connection, or of the files the client downloads over HTTP, opens with `steps` progress points.
    virtual HookHandle RegisterStartProgressBarHook(
        HookCallbackFn<void, const char*, int> callback,
        void*                                  userData,
        std::int32_t                           altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterStartProgressBarHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IGameUI::ContinueProgressBar(point, fraction) calls. A nonzero result makes the engine
    // repaint the screen at once, which it otherwise does not while loading.
    virtual HookHandle RegisterContinueProgressBarHook(
        HookCallbackFn<int, int, float> callback,
        void*                           userData,
        std::int32_t                    altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterContinueProgressBarHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IGameUI::StopProgressBar(error, failureReason, extendedReason) call: the loading ends,
    // successfully or, when `error` is true, with the reasons the connection failed.
    virtual HookHandle RegisterStopProgressBarHook(
        HookCallbackFn<void, bool, const char*, const char*> callback,
        void*                                                userData,
        std::int32_t                                         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterStopProgressBarHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IGameUI::SetProgressBarStatusText(statusText) calls. A nonzero result makes the engine
    // repaint the screen at once.
    virtual HookHandle RegisterSetProgressBarStatusTextHook(
        HookCallbackFn<int, const char*> callback,
        void*                            userData,
        std::int32_t                     altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterSetProgressBarStatusTextHook(HookHandle handle) noexcept = 0;

    // Hooks around the engine's IGameUI::SetSecondaryProgressBar(progress) and
    // IGameUI::SetSecondaryProgressBarText(statusText) calls: the progress of the file the client downloads from the
    // server, and the text shown with it. `progress` is passed on as the engine computes it: a fraction from 0 to 1
    // while downloading, while some call sites pass 100 to fill the bar.
    virtual HookHandle RegisterSetSecondaryProgressBarHook(
        HookCallbackFn<void, float> callback,
        void*                       userData,
        std::int32_t                altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterSetSecondaryProgressBarHook(HookHandle handle) noexcept = 0;

    virtual HookHandle RegisterSetSecondaryProgressBarTextHook(
        HookCallbackFn<void, const char*> callback,
        void*                             userData,
        std::int32_t                      altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterSetSecondaryProgressBarTextHook(HookHandle handle) noexcept = 0;
};

} // namespace goldsrcext
