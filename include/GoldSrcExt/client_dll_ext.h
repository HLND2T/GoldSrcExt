#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

// Forward declaration matching GoldSrc HLSDK's `typedef struct client_data_s client_data_t;`.
struct client_data_s;

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcClientDllExtInterfaceName = "GoldSrcClientExt_ClientDll_002";

// Client-side whole-function hooks around the engine's calls into the exports of the client DLL (client.dll /
// client.so).
//
// The hooks wrap the engine's call sites, not the client DLL. They run wherever the engine would call the export,
// whether or not the client DLL exports it; the original then does nothing and returns zero. A dedicated server
// loads no client DLL, so none of them runs there.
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
class IGoldSrcClientDllExt : public ::IBaseInterface
{
public:
    ~IGoldSrcClientDllExt() noexcept override = default;

    // Hook around the engine's HUD_Redraw(float time, int intermission) call: the client DLL draws its HUD over the
    // rendered view, once per frame while connected to a game and the GameUI is hidden, before the VGUI2 panels
    // are painted. `time` is the client time in seconds; `intermission` is nonzero during the intermission. Code
    // after CallNext draws over the client DLL's HUD and under the VGUI2 panels.
    virtual HookHandle RegisterHudRedrawHook(
        HookCallbackFn<int, float, int> callback,
        void*                           userData,
        std::int32_t                    altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudRedrawHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's HUD_UpdateClientData(client_data_t* pcldata, float flTime) call: the client DLL reads
    // and may change the engine's client data (view angles, origin, fov, weapon bits), once per frame while connected
    // to a game and once per demo frame that carries client data, before the frame is rendered. `flTime` is the client
    // time in seconds. The original returns nonzero when the client DLL changed the view angles or the fov, which the
    // engine then takes over; code after CallNext sees the data as the client DLL left it.
    virtual HookHandle RegisterHudUpdateClientDataHook(
        HookCallbackFn<int, client_data_s*, float> callback,
        void*                                      userData,
        std::int32_t                               altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudUpdateClientDataHook(HookHandle handle) noexcept = 0;
};

} // namespace goldsrcext
