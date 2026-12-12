#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcConsoleLogExtInterfaceName = "GoldSrcExt_ConsoleLog_002";

// Callback for a piece of the engine's log. `text` is borrowed for the duration of the call and may hold several lines
// or part of one. Declared noexcept: logging never aborts the host's frame (see Host Frame Aborts in README.md).
using ConsoleLogFn = void (*)(void* userData, const char* text) noexcept;

// Callback for the fatal error that ends the process. `message` is borrowed for the duration of the call.
using ConsoleFatalErrorFn = void (*)(void* userData, const char* message) noexcept;

// The engine's log for plugins: the text it writes to its system output (Sys_Printf; the debugger output on Windows),
// from the start of the process, which is what the console prints and what the engine prints before the console and
// the plugins exist. Text a command prints while its output is redirected (to an RCON response) is part of it too.
//
// Unlike the hooks of IGoldSrcGameConsoleExt, which see the text the engine gives GameUI's console once GameUI has
// loaded on a client, the log runs on clients and dedicated servers from startup, so a plugin that loads late still
// gets the messages of a startup that failed. A plugin prints to the console through it as well (Print), before the
// client DLL and its console print function exist and on a dedicated server.
//
// The callbacks run one at a time, on the thread that prints, which is not always the main thread, while the engine
// holds the log's lock. They must not print or register and unregister sinks: the engine drops text printed from a
// callback and refuses those calls. Nor may they wait for another thread that can print, or take a lock that a thread
// holds while it prints: that thread waits for the log's lock in turn.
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
class IGoldSrcConsoleLogExt : public ::IBaseInterface
{
public:
    ~IGoldSrcConsoleLogExt() noexcept override = default;

    // Registers a sink of the log. Before returning, the engine calls `logCallback` with the text it printed so far, as
    // much of it as it keeps (HLND2T: the most recent 256 KiB), and from then on with every print, without a gap or a
    // repeat between the two. `fatalErrorCallback` (may be null) runs once when the engine ends the process with a fatal
    // error (Sys_Error), with its message, before the engine shows the error and exits; the engine has printed the
    // message to the log before, except on a dedicated server. A sink keeping text that is not yet complete, such as a
    // line without its end, writes it out there. The fatal error ends the sinks: after the fatal error callbacks, none
    // of a sink's callbacks run again, even though the process exits without the plugins unloading, and registering a
    // sink fails. Returns kInvalidHookHandle when `logCallback` is null or after a fatal error.
    virtual HookHandle RegisterConsoleLogSink(
        ConsoleLogFn        logCallback,
        ConsoleFatalErrorFn fatalErrorCallback,
        void*               userData) noexcept = 0;

    // Unregisters a sink; once it returns, its callbacks are not running and do not run again. Returns true if the
    // handle was active and removed.
    virtual bool UnregisterConsoleLogSink(HookHandle handle) noexcept = 0;

    // ConsoleLog_002: prints `text` (null-terminated, copied; null is ignored) as the engine's own console prints do
    // (Con_Printf), on clients and dedicated servers, from startup on: to the log and its sinks, the system output and,
    // once it exists, the game console. From any thread; text printed on another thread reaches the game console on
    // the main thread, or only the log and the system output once the engine shuts down. Add the '\n' that ends a
    // line. HLND2T prints at most 4095 bytes of one call and cuts the rest. Ignored while a sink's callback runs on the
    // calling thread, as the log's other prints are.
    virtual void Print(const char* text) noexcept = 0;
};

} // namespace goldsrcext
