#pragma once

#include <GoldSrcExt/base_interface.h>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcGameDllProxyHostInterfaceName = "GoldSrcServerExt_GameDllProxyHost_001";

// Engine-side host interface for game-DLL proxy loaders such as Metamod.
//
// When a proxy DLL (e.g. metamod.dll / metamod.so) sits between the engine
// and the real mod game DLL (e.g. hl.dll / server.dll / hl.so):
// - RegisterRealGameDll() informs the engine of the real game DLL's loaded
//   module handle and filesystem path without legacy in-memory PE/ELF
//   export-table patching (which breaks on x64 and bypasses disk-based
//   export tables and SvEngine IServerDLL discovery).
// - The engine resolves entity factory exports (GetDispatch) by checking the
//   proxy DLL first (for GetEntityAPI2 / GetNewDLLFunctions / etc.) and
//   falling back to the registered real game DLL.
// - The engine also indexes the real game DLL for FunctionFromName /
//   NameForFunction and uses the real game DLL path for SvEngine IServerDLL
//   discovery.
// - Ownership of `moduleHandle` stays with the proxy; the engine never
//   unloads `moduleHandle`.
// - While RegisterRealGameDll() indexes the real game DLL, the engine may log,
//   which runs the console hooks of the plugins. That code must not call this
//   interface: RegisterRealGameDll() then returns false and
//   UnregisterRealGameDll() does nothing.
class IGameDllProxyHost : public ::IBaseInterface
{
public:
    ~IGameDllProxyHost() noexcept override = default;

    // Register the real game DLL loaded by the proxy.
    // `moduleHandle` is the OS module handle (HMODULE on Windows, dlopen handle on POSIX).
    // `modulePath` is an optional null-terminated filesystem path to the real DLL.
    // Returns true on success, false if arguments are invalid or allocation fails.
    virtual bool RegisterRealGameDll(void* moduleHandle, const char* modulePath) noexcept = 0;

    // Clear the previously registered real game DLL.
    virtual void UnregisterRealGameDll() noexcept = 0;
};

} // namespace goldsrcext
