#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcCommandExtInterfaceName = "GoldSrcExt_Command_002";

// Whole-function hook around the engine's run of a console command: the function the engine, the client DLL or the
// game DLL registered for a command name (Cmd_AddCommand, pfnAddCommand), once the command line has been tokenized,
// found under that name and allowed to run (privilege and server command filters).
//
// A hook sees each run of every registered command, wherever the line comes from (the console, a key binding, a
// config, the server), and reads its arguments with the engine's Cmd_Argc / Cmd_Argv while it runs. It takes the
// command over by returning without CallNext: the registered function then does not run. Aliases, cvars and the lines
// the engine forwards to the server are not commands and do not reach the hook.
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
class IGoldSrcCommandExt : public ::IBaseInterface
{
public:
    ~IGoldSrcCommandExt() noexcept override = default;

    // Hook around the run of one command: `name` is the name it was registered with, valid only during the call.
    // CallNext runs the command's function; the name passed to CallNext does not look the command up again.
    virtual HookHandle RegisterCommandHook(
        HookCallbackFn<void, const char*> callback,
        void*                             userData,
        std::int32_t                      altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterCommandHook(HookHandle handle) noexcept = 0;
};

} // namespace goldsrcext
