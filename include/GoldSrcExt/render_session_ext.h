#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcRenderSessionExtInterfaceName = "GoldSrcClientExt_RenderSession_002";

// Lifecycle events of the render session: the renderer's device together with every resource created on it (the
// GL context on original GoldSrc, the render bridge session on HLND2T).
enum class RenderSessionEvent : std::int32_t
{
    // The session has been created; resources can be created on it from now on.
    kCreated = 0,
    // The session is about to be destroyed; resources created on it must be released before the callback returns
    // and are invalid afterwards.
    kDestroying = 1,
};

// Callback signature for render session events. `userData` is the opaque pointer supplied during registration.
// Declared noexcept: the callback calls only methods that do not abort (see Host Frame Aborts in README.md).
using RenderSessionCallbackFn = void (*)(void* userData, RenderSessionEvent event) noexcept;

// Client-side notifications of the render session's lifecycle, for plugins that keep resources on it.
//
// A session may be created and destroyed several times while a plugin is loaded, or exist the whole time: a
// plugin checks IsRenderSessionActive() when it registers, and creates its resources then or on kCreated.
// A dedicated server has no render session.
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
class IGoldSrcRenderSessionExt : public ::IBaseInterface
{
public:
    ~IGoldSrcRenderSessionExt() noexcept override = default;

    // Registers a callback for render session events. Callbacks run in registration order on kCreated and in
    // reverse registration order on kDestroying, so a plugin that registered later releases its resources first.
    // A callback may register and unregister callbacks; one registered during an event first runs on the next
    // event. Returns kInvalidHookHandle on failure.
    virtual HookHandle RegisterRenderSessionCallback(RenderSessionCallbackFn callback, void* userData) noexcept = 0;

    // Unregisters a callback. Returns true if the handle was active and removed.
    virtual bool UnregisterRenderSessionCallback(HookHandle handle) noexcept = 0;

    // Whether a render session exists now: true after kCreated, false once every kDestroying callback returned.
    virtual bool IsRenderSessionActive() const noexcept = 0;

    // The engine's own renderer interface for the session, for a plugin compiled against the same renderer headers.
    // `version` (null-terminated) names the renderer interface and its ABI version the plugin was compiled against;
    // the result is null unless the engine's renderer is exactly that version, so a plugin built against other
    // headers gets nothing rather than a mismatched interface. On HLND2T the version is the render bridge's
    // GOLDSRC_RENDER_BRIDGE_INTERFACE_VERSION and the result an IGoldSrcRenderBridge*.
    // The pointer is valid from kCreated (already inside its callbacks) until every kDestroying callback returned,
    // and is borrowed: the plugin never destroys it. Null without a session, for a null or unknown version, on a
    // dedicated server and on engines with no such interface (original GoldSrc).
    virtual void* QueryRenderBridge(const char* version) const noexcept = 0;
};

} // namespace goldsrcext
