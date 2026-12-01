#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcUserMessageExtInterfaceName = "GoldSrcClientExt_UserMessage_001";

// Client-side whole-function hook around the engine's dispatch of a user message to the client DLL's handler, the
// pfnUserMsgHook the client DLL registered with HookUserMsg.
//
// The hook wraps the engine's dispatch, not the client DLL's handlers, so plugins see each message without replacing
// a handler of the client DLL. It runs once for every user message the engine dispatches on the client: those the
// server sends and those the engine dispatches itself (InitHUD when a demo starts, HudText of client-side text
// messages), whether or not the client DLL hooked the message; the original then does nothing and returns zero. A
// dedicated server dispatches no user messages to a client DLL, so it never runs there.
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
class IGoldSrcUserMessageExt : public ::IBaseInterface
{
public:
    ~IGoldSrcUserMessageExt() noexcept override = default;

    // Hook around the dispatch of one user message: `name` is its registered name, `size` the number of bytes of
    // `buffer`, which holds the message as the server wrote it (MSG_WriteByte and the like). Both stay valid only
    // during the call. CallNext passes the message on to the client DLL's handler and returns its result; the
    // arguments passed to CallNext are what the handler receives.
    virtual HookHandle RegisterUserMessageHook(
        HookCallbackFn<int, const char*, int, void*> callback,
        void*                                        userData,
        std::int32_t                                 altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterUserMessageHook(HookHandle handle) noexcept = 0;
};

} // namespace goldsrcext
