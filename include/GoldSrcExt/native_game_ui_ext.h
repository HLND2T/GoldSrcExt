#pragma once

#include <GoldSrcExt/base_interface.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcNativeGameUIExtInterfaceName = "GoldSrcClientExt_NativeGameUI_002";

// Opaque handle identifying a suppression of the native GameUI. Zero represents an invalid or released one.
using NativeGameUISuppressionHandle = std::uint64_t;

inline constexpr NativeGameUISuppressionHandle kInvalidNativeGameUISuppressionHandle = 0;

// Client-side service through which a plugin that shows a GameUI of its own (main menu, console, loading screen)
// keeps the engine from showing GameUI's.
//
// While suppressed, the engine keeps the panel GameUI's panels hang from hidden and without mouse or keyboard input:
// the main menu and its dialogs, the console, the loading dialog, the server browser, the demo player and Counter-
// Strike's career screens all stay out of sight together. Only showing them is suppressed: the engine still makes
// every call into IGameUI and IGameConsole (see IGoldSrcGameUIExt and IGoldSrcGameConsoleExt, whose hooks a plugin
// uses to take those calls over) and GameUI still runs its frames, so its state stays as it would be and its panels
// show again, as they would have, once released. What the engine decides from IGameUI::IsGameUIActive() and
// IGameUI::HasExclusiveInput() is also unchanged; a plugin answers them through the hooks of IGoldSrcGameUIExt.
//
// Suppressions are counted: GameUI stays hidden while any suppression is held. Before GameUI loads, and on a
// dedicated server, they are counted but hide nothing.
//
// Provided natively by compatible engines (e.g. HLND2T) via CreateInterface(),
// or synthesized by a plugin's legacy bridge on original 32-bit GoldSrc.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - IsNativeGameUISuppressed() is noexcept. Acquiring and releasing a suppression run the engine code that hides and
//   shows the panels, which may abort the frame (see Host Frame Aborts in README.md), and are not.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcNativeGameUIExt : public ::IBaseInterface
{
public:
    ~IGoldSrcNativeGameUIExt() noexcept override = default;

    // Hides GameUI's panels until ReleaseNativeGameUISuppression(). Takes effect at once. Returns
    // kInvalidNativeGameUISuppressionHandle on failure.
    virtual NativeGameUISuppressionHandle AcquireNativeGameUISuppression() = 0;

    // Releases a suppression. Returns true if the handle was active and is now released.
    virtual bool ReleaseNativeGameUISuppression(NativeGameUISuppressionHandle handle) = 0;

    // Whether any suppression is held.
    virtual bool IsNativeGameUISuppressed() const noexcept = 0;
};

} // namespace goldsrcext
