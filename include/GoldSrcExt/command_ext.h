#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcCommandExtInterfaceName = "GoldSrcExt_Command_003";

// Flags of a command a plugin registers (IGoldSrcCommandExt::RegisterCommand), combined with |.
inline constexpr std::uint32_t kCommandFlagNone = 0;
// The command runs only from trusted command text: the console, configs, key bindings and AddCommandText, not the text
// a server sends to the client, whatever filter of that text the engine applies.
inline constexpr std::uint32_t kCommandFlagPrivileged = 1u << 0;

// Longest name of a command a plugin registers, in bytes, without the terminator.
inline constexpr std::uint32_t kMaxCommandNameLength = 63;

// Function of a command a plugin registers. `argc` and `argv` are the tokens of the command line, `argv[0]` the name as
// typed; all of them stay valid only during the call, also when the command runs other commands. `userData` is the
// pointer supplied at registration.
// Not noexcept: the engine functions a command calls may abort the host's frame (see Host Frame Aborts in README.md).
using CommandFn = void (*)(void* userData, std::int32_t argc, const char* const* argv);

// Console commands of the engine for plugins: hooks around the run of every registered command and around each host
// frame's run of the command buffer, commands a plugin registers and unregisters, and command text it adds.
//
// A command hook sees each run of every registered command, wherever the line comes from (the console, a key binding,
// a config, the server), and reads its arguments with the engine's Cmd_Argc / Cmd_Argv while it runs. It takes the
// command over by returning without CallNext: the registered function then does not run. Aliases, cvars and the lines
// the engine forwards to the server are not commands and do not reach the hook.
//
// All methods are called on the engine's main thread.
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

    // Hook around the run of one command: the function the engine, the client DLL, the game DLL or a plugin registered
    // for a command name (Cmd_AddCommand, pfnAddCommand, RegisterCommand), once the command line has been tokenized,
    // found under that name and allowed to run (privilege and server command filters). `name` is the name it was
    // registered with, valid only during the call. CallNext runs the command's function; the name passed to CallNext
    // does not look the command up again.
    virtual HookHandle RegisterCommandHook(
        HookCallbackFn<void, const char*> callback,
        void*                             userData,
        std::int32_t                      altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterCommandHook(HookHandle handle) noexcept = 0;

    // Command_003: registers a console command that runs `callback`, with or without a map loaded, on a client and on a
    // dedicated server, until UnregisterCommand or the plugin unloads. `name` (null-terminated printable ASCII, at most
    // kMaxCommandNameLength bytes) is copied; it must be a single word of a command line, so it holds no spaces, none
    // of " ; { } ( ) ' : , and no "//". The engine finds a command whatever the case it is typed in, so a name that
    // differs only in case from a command or cvar that exists is refused, and a command registered later under such
    // a name is refused in turn. `flags` combines kCommandFlag* values. Returns kInvalidHookHandle when the name is
    // invalid or taken, or a flag unknown.
    virtual HookHandle RegisterCommand(
        const char*   name,
        CommandFn     callback,
        void*         userData,
        std::uint32_t flags) noexcept = 0;

    // Removes a command RegisterCommand registered; a command may unregister itself while it runs. Returns true if the
    // handle was active and removed.
    virtual bool UnregisterCommand(HookHandle handle) noexcept = 0;

    // Hook around each host frame's run of the command buffer (Cbuf_Execute), once in every host frame the engine runs,
    // on a client and on a dedicated server, with or without a map loaded. Command text a hook adds before CallNext
    // is in the buffer that run executes, so it runs in the same frame unless an earlier `wait` holds the buffer or
    // another hook does not call CallNext; after CallNext returns, the frame's run of the buffer is over. Host frames
    // the frame rate limit skips and the engine's runs of the buffer outside of host frames (during startup and map
    // loads) do not reach it.
    virtual HookHandle RegisterCommandBufferHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterCommandBufferHook(HookHandle handle) noexcept = 0;

    // Adds command text to the end of the engine's trusted command buffer (Cbuf_AddText), which runs it in the next run
    // of the buffer, as text typed into the console; end each command with '\n' or ';'. `text` is null-terminated and
    // copied; null is ignored. Text that does not fit in the buffer is dropped whole, with the engine's overflow message.
    virtual void AddCommandText(const char* text) noexcept = 0;
};

} // namespace goldsrcext
