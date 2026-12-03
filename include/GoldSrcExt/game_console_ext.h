#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcGameConsoleExtInterfaceName = "GoldSrcClientExt_GameConsole_001";

// Client-side whole-function hooks around the engine's calls into GameUI's console, IGameConsole ("GameConsole003").
//
// The hooks wrap the engine's call sites, not the console itself: calls GameUI makes to its console are not covered.
// They run only after GameUI has loaded; a dedicated server never loads it. A plugin that shows a console of its own
// follows the text the engine prints and the requests to show, hide and clear the console through them; omitting
// CallNext keeps the call from GameUI's console.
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
class IGoldSrcGameConsoleExt : public ::IBaseInterface
{
public:
    ~IGoldSrcGameConsoleExt() noexcept override = default;

    // Hooks around the engine's IGameConsole::Activate() and IGameConsole::Hide() calls: the console is shown (with
    // the GameUI) or hidden.
    virtual HookHandle RegisterActivateHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterActivateHook(HookHandle handle) noexcept = 0;

    virtual HookHandle RegisterHideHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHideHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IGameConsole::Clear() call (the `clear` command).
    virtual HookHandle RegisterClearHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterClearHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IGameConsole::IsConsoleVisible() calls: whether the console is shown.
    virtual HookHandle RegisterIsConsoleVisibleHook(
        HookCallbackFn<bool> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterIsConsoleVisibleHook(HookHandle handle) noexcept = 0;

    // Hooks around the engine's IGameConsole::Printf("%s", text) and IGameConsole::DPrintf("%s", text) calls: text
    // the engine prints on the console, already formatted, and developer text (which the engine prints only while
    // `developer` is set). `text` is borrowed for the duration of the call and may hold several lines or part of one.
    // Text printed before GameUI loads, developer text included, arrives in one Printf call once it has loaded.
    virtual HookHandle RegisterPrintfHook(
        HookCallbackFn<void, const char*> callback,
        void*                             userData,
        std::int32_t                      altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterPrintfHook(HookHandle handle) noexcept = 0;

    virtual HookHandle RegisterDPrintfHook(
        HookCallbackFn<void, const char*> callback,
        void*                             userData,
        std::int32_t                      altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterDPrintfHook(HookHandle handle) noexcept = 0;
};

} // namespace goldsrcext
