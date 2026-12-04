#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

// Forward declaration matching GoldSrc HLSDK's `typedef struct edict_s edict_t;`.
struct edict_s;

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcDownloadExtInterfaceName = "GoldSrcServerExt_Download_002";

// Opaque handle representing the engine's internal client_t*.
// Plugins must never dereference or assume field offsets of this type.
struct GoldSrcOpaqueClient;

// Mirrors GoldSrc's cmd_source_t values.
enum class CommandSource : std::int32_t
{
    kClient  = 0, // src_client: received over a net connection (clc_stringcmd)
    kCommand = 1, // src_command: executed from the command buffer
};

// Server-side download interception & client drop extension interface.
//
// Provided natively by compatible engines (e.g. HLND2T) via CreateInterface(),
// or synthesized by a plugin's legacy bridge on original 32-bit GoldSrc.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - Methods are noexcept, except DropClient(), whose engine code may abort the frame (see Host Frame Aborts in
//   README.md).
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcDownloadExt : public ::IBaseInterface
{
public:
    ~IGoldSrcDownloadExt() noexcept override = default;

    // Register a whole-function hook around SV_BeginFileDownload_f ("dlfile").
    // Returns kInvalidHookHandle on failure.
    virtual HookHandle RegisterBeginFileDownloadHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    // Unregister a previously registered SV_BeginFileDownload_f hook.
    // Returns true if the handle was active and removed.
    virtual bool UnregisterBeginFileDownloadHook(HookHandle handle) noexcept = 0;

    // Query the current command source (src_client vs src_command) during a command callback.
    virtual CommandSource GetCommandSource() const noexcept = 0;

    // Query the active client (host_client) during a client command callback.
    // Returns nullptr if no client context is active.
    virtual GoldSrcOpaqueClient* GetHostClient() const noexcept = 0;

    // Query the active player edict (sv_player) during a client command callback.
    // Returns nullptr if no player edict is active.
    virtual edict_s* GetServerPlayerEdict() const noexcept = 0;

    // Disconnect the specified client with a plain, pre-formatted reason string.
    // Implementations must never interpret `reason` as a printf format string.
    virtual void DropClient(GoldSrcOpaqueClient* client, bool crash, const char* reason) = 0;
};

} // namespace goldsrcext
