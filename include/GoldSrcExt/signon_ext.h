#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory. Absent from engines without an SNS transport.
inline constexpr const char* kGoldSrcServerSignonExtInterfaceName = "GoldSrcServerExt_Signon_001";

// Runs on the host thread when the engine is about to send its resource list as an object to player, a one-based
// player index. The client has processed the serverinfo of this map by then. Send the player's signon objects here
// with IGoldSrcProtobufExt::SendObject or SendObjectBlob: the engine queues the resource list after them, so the
// client learns the outcome of each before it reads the list.
//
// Not called for a client that cannot receive the resource list as an object, such as one connected over UDP, nor when
// a client repeats its request. Such a client downloads the files. Called again after each map change or reconnect.
using SendResourcesFn = void (*)(void* userData, std::int32_t player) noexcept;

// Lets a game DLL or server plugin deliver the content of a resource as an object during signon, in place of the file.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - Main thread only. No method aborts the host frame.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcServerSignonExt : public ::IBaseInterface
{
public:
    ~IGoldSrcServerSignonExt() noexcept override = default;

    // Callbacks run in registration order. One registered from a callback first runs for the next player.
    // Returns kInvalidHookHandle for a null callback or when out of memory.
    virtual HookHandle RegisterSendResourcesCallback(SendResourcesFn callback, void* userData) noexcept = 0;

    // Unregister before unloading or freeing userData. May be called from a callback. The engine releases the callbacks
    // left when the game DLL unloads, which does not cover plugins that unload earlier.
    virtual bool UnregisterSendResourcesCallback(HookHandle handle) noexcept = 0;

    // Declares that the object objectId holds the content of the generic resource resourceName, a path as precached.
    // The client skips the download of that file once its receiver has accepted the object, and downloads it otherwise.
    //
    // Valid only inside a SendResourcesFn, for its player and an object queued to that player that has not started, as
    // none queued from the callbacks has. Returns false otherwise, for an unknown resource, for one that already has an
    // object and for one the server checks for consistency, which the client answers from its file.
    // If the resource list cannot follow as an object, for example because the callbacks filled the object queue, the
    // engine cancels the declared objects and the client downloads the files.
    virtual bool SetResourceObject(
        std::int32_t  player,
        const char*   resourceName,
        std::uint32_t objectId) noexcept = 0;
};

} // namespace goldsrcext
