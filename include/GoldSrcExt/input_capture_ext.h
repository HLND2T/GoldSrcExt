#pragma once

#include <GoldSrcExt/base_interface.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcInputCaptureExtInterfaceName = "GoldSrcClientExt_InputCapture_003";

// Opaque handle identifying an input capture. Zero represents an invalid or released capture.
using InputCaptureHandle = std::uint64_t;

inline constexpr InputCaptureHandle kInvalidInputCaptureHandle = 0;

// What an input capture takes from the game. Combine with bitwise or.
enum InputCaptureFlags : std::uint32_t
{
    // Shows and frees the cursor and stops mouse look, like a VGUI2 popup that takes mouse input. The client DLL's
    // mouse is deactivated while any capture holds the mouse and activated again when the last one is released,
    // unless the GameUI or the window focus keep it deactivated.
    kInputCaptureMouse = 1u << 0,

    // Keeps keys and mouse buttons from the game, like a VGUI2 popup that takes keyboard input: the engine's
    // IBaseUI::Key_Event reports them handled. The console key and ESCAPE (which toggles the GameUI) keep working;
    // a plugin that needs them uses the Key_Event hook of IGoldSrcBaseUIExt.
    kInputCaptureKeyboard = 1u << 1,

    kInputCaptureAll = kInputCaptureMouse | kInputCaptureKeyboard,
};

// Client-side service through which plugins take the mouse or the keyboard from the game for UI of their own,
// alongside what VGUI2's popups take.
//
// Captures are counted: the mouse or the keyboard stays taken while any capture holds it. A plugin that switches
// the mouse and the keyboard independently holds one capture for each. On a dedicated server the captures are
// counted but take nothing.
//
// Provided natively by compatible engines (e.g. HLND2T) via CreateInterface(),
// or synthesized by a plugin's legacy bridge on original 32-bit GoldSrc.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - Queries are noexcept. AcquireInputCapture() and ReleaseInputCapture() are not, but do not abort the frame either
//   (see Host Frame Aborts in README.md).
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcInputCaptureExt : public ::IBaseInterface
{
public:
    ~IGoldSrcInputCaptureExt() noexcept override = default;

    // Takes what `flags` names (InputCaptureFlags) from the game until ReleaseInputCapture(). Takes effect before
    // it returns. Returns kInvalidInputCaptureHandle when `flags` is zero or has unknown bits, or on failure.
    //
    // When no other capture holds the mouse, taking it deactivates the client DLL's mouse before this returns, which
    // can run the client DLL and the hooks on it. They can call back into the caller (a hook that shows the GameUI,
    // for example) while the caller does not have the handle yet: a caller that acquires again from there holds two
    // captures. The captures are already updated then, so acquiring and releasing from there is allowed.
    virtual InputCaptureHandle AcquireInputCapture(std::uint32_t flags) = 0;

    // Releases a capture. Returns true if the handle was active and is now released.
    //
    // Releasing the last capture that holds the mouse can activate the client DLL's mouse before this returns, with
    // the same callbacks as in AcquireInputCapture().
    virtual bool ReleaseInputCapture(InputCaptureHandle handle) = 0;

    // InputCaptureFlags currently taken by all captures together.
    virtual std::uint32_t GetCapturedInput() const noexcept = 0;

    // Whether the engine's UI shows the cursor: a VGUI1 panel (e.g. a mod's MOTD), a VGUI2 popup, the GameUI or a
    // capture that holds the mouse. False during mouse look, however the engine hides the cursor there (SDL's relative
    // mouse mode leaves SDL_CursorVisible() true).
    virtual bool IsUICursorVisible() const noexcept = 0;
};

} // namespace goldsrcext
