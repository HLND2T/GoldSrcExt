#pragma once

#include <cstdint>

namespace goldsrcext
{

// Opaque handle identifying a registered hook callback.
// Zero represents an invalid or unregistered handle.
using HookHandle = std::uint64_t;

inline constexpr HookHandle kInvalidHookHandle = 0;

// Hook execution priority.
// Higher altitude hooks run earlier (closer to the caller).
// Hooks registered at the same altitude execute in registration order (FIFO).
enum HookAltitude : std::int32_t
{
    kAltitudeLowest  = -1000,
    kAltitudeLow     = -500,
    kAltitudeNormal  = 0,
    kAltitudeHigh    = 500,
    kAltitudeHighest = 1000,
};

// Whole-function hook chain interface passed to every registered callback.
//
// Each callback receives an IHookChain<Ret, Args...>* as its first argument:
// - Call CallNext(args...) to forward execution to the next lower-priority hook,
//   or to the original function if this callback is the last hook in the chain.
// - Call CallOriginal(args...) to bypass remaining hooks and invoke the original
//   function directly (for hooks that must invoke the original multiple times
//   with distinct arguments, e.g. SV_PushEntity).
// - Omit calling CallNext/CallOriginal to suppress the original function.
//
// ABI contract:
// - Plain virtual interface with no STL types across the binary boundary.
// - CallNext and CallOriginal are not noexcept: the hooks and the original they run may abort the host's frame, and
//   the abort unwinds through the callback (see Host Frame Aborts in README.md).
// - Lifetime of the IHookChain pointer is limited to the duration of the callback.
template <typename Ret, typename... Args>
class IHookChain
{
public:
    virtual ~IHookChain() noexcept = default;

    virtual Ret CallNext(Args... args)     = 0;
    virtual Ret CallOriginal(Args... args) = 0;
};

// Plain function-pointer callback signature for a hookable function.
// `userData` is the opaque pointer supplied during registration.
// Not noexcept: an abort of the host's frame raised by CallNext or CallOriginal unwinds through the callback.
template <typename Ret, typename... Args>
using HookCallbackFn = Ret (*)(IHookChain<Ret, Args...>* chain, void* userData, Args... args);

} // namespace goldsrcext
