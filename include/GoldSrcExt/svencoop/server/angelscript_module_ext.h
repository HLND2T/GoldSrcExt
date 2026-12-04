#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

// Forward declarations matching Sven Co-op server & AngelScript runtime types.
// Plugins should treat host objects as opaque where possible.
class asIScriptModule;
class CASModule;

namespace goldsrcext
{
namespace svencoop
{

// Interface name passed to the Sven Co-op server DLL's CreateInterface factory.
inline constexpr const char* kSvenCoopAngelScriptModuleExtInterfaceName = "SvenCoopServerExt_AngelScriptModule_001";

// Notification invoked when the host is about to discard a script module.
//
// - `module` is the host's CASModule; `scriptModule` is its underlying
//   asIScriptModule (the value returned by asIScriptFunction::GetModule() for
//   functions declared in that module).
// - Both pointers, and every function / type declared in the module, are still
//   valid for the duration of the callback; they must not be used afterwards.
// - Invoked at most once per module, before asIScriptModule::Discard().
//   This covers map script shutdown, plugin reload / unload, and server
//   shutdown for every module that is still valid at that point.
// - Callbacks must not discard or invalidate modules themselves. They may
//   release references they hold to entities of the module, and may
//   unregister themselves or other discard callbacks.
// - Declared noexcept: callbacks call only noexcept methods (see Host Frame
//   Aborts in README.md).
using ASModuleDiscardCallbackFn = void (*)(CASModule* module, asIScriptModule* scriptModule, void* userData) noexcept;

// Sven Co-op server-side AngelScript module lifecycle extension interface.
//
// Provided natively by compatible Sven Co-op server DLLs (e.g. HLND2T
// SvenCoopSDK) via the game DLL's CreateInterface(). Legacy bridges on original
// Sven Co-op binaries are not required to provide it; plugins must tolerate a
// null interface and fall back to their own staleness checks.
//
// Kept separate from ISvenCoopAngelScriptExt so that the frozen
// "SvenCoopServerExt_AngelScript_001" vtable is unchanged.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - All methods are noexcept.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class ISvenCoopAngelScriptModuleExt : public ::IBaseInterface
{
public:
    ~ISvenCoopAngelScriptModuleExt() noexcept override = default;

    // Register a module discard notification (see ASModuleDiscardCallbackFn).
    // Callbacks run in descending altitude order, FIFO within the same altitude.
    // This is a notification, not a hook chain: callbacks cannot prevent the
    // discard. Returns kInvalidHookHandle if arguments are invalid.
    virtual HookHandle RegisterModuleDiscardCallback(
        ASModuleDiscardCallbackFn callback,
        void*                     userData,
        std::int32_t              altitude = kAltitudeNormal) noexcept = 0;

    // Safe to call from inside a discard callback; an unregistered callback that
    // has not yet run for the current module is skipped.
    virtual bool UnregisterModuleDiscardCallback(HookHandle handle) noexcept = 0;
};

} // namespace svencoop
} // namespace goldsrcext
