#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

// Forward declarations of GoldSrc HLSDK types: `client_data_t`, `cl_entity_t`, `ref_params_t`, `TEMPENTITY`,
// `kbutton_t`, `usercmd_t`, `entity_state_t`, `clientdata_t` and `weapon_data_t` are typedefs of these structs.
struct client_data_s;
struct cl_entity_s;
struct ref_params_s;
struct tempent_s;
struct kbutton_s;
struct usercmd_s;
struct entity_state_s;
struct clientdata_s;
struct weapon_data_s;

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcClientDllExtInterfaceName = "GoldSrcClientExt_ClientDll_007";

// Client-side whole-function hooks around the engine's calls into the exports of the client DLL (client.dll /
// client.so).
//
// The hooks wrap the engine's call sites, not the client DLL. They run wherever the engine would call the export,
// whether or not the client DLL exports it; the original then does nothing and returns zero (HUD_Key_Event: one,
// the engine's default). A dedicated server loads no client DLL, so none of them runs there. The plugins load before
// the client DLL, so every call is hooked, HUD_Init included.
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

    // Hook around the engine's HUD_Init() call: the client DLL registers its commands, cvars and user message hooks,
    // once when the engine starts the client, after the client DLL loads.
    virtual HookHandle RegisterHudInitHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudInitHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's HUD_VidInit() call: the client DLL loads its HUD sprites again and resets its HUD,
    // whenever the client starts a game (connecting to a server, a new map, a demo), after the engine has reset its
    // sprite list. The engine ignores the result.
    virtual HookHandle RegisterHudVidInitHook(
        HookCallbackFn<int> callback,
        void*               userData,
        std::int32_t        altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudVidInitHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's HUD_Frame(double time) call: once per host frame while the client DLL is loaded, in a
    // game or not. `time` is the frame's length in seconds (host_frametime).
    virtual HookHandle RegisterHudFrameHook(
        HookCallbackFn<void, double> callback,
        void*                        userData,
        std::int32_t                 altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudFrameHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's HUD_Key_Event(int down, int keynum, const char* pszCurrentBinding) call: a key event
    // while keys go to the game, that VGUI2 did not take, before the engine runs the key's binding. The original returns nonzero to let the engine run
    // the binding, zero when the client DLL took the key; a hook that returns zero without CallNext takes the key from
    // the client DLL and the binding.
    virtual HookHandle RegisterHudKeyEventHook(
        HookCallbackFn<int, int, int, const char*> callback,
        void*                                      userData,
        std::int32_t                               altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudKeyEventHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IN_ActivateMouse() call: the client DLL starts reading the mouse for the view (hides
    // and centres the cursor), when the game takes the mouse. The engine skips the call, hooks included, while a plugin
    // holds the mouse capture (input_capture_ext.h).
    virtual HookHandle RegisterInActivateMouseHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterInActivateMouseHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's IN_DeactivateMouse() call: the client DLL stops reading the mouse for the view, when
    // the game gives the mouse up (the GameUI or a VGUI2 panel shows, the window loses focus).
    virtual HookHandle RegisterInDeactivateMouseHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterInDeactivateMouseHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's KB_Find(const char* name) call: the engine looks up one of the client DLL's input
    // buttons by name ("in_mlook", "in_jlook", "in_graph"). The original returns the button, or null.
    virtual HookHandle RegisterKbFindHook(
        HookCallbackFn<kbutton_s*, const char*> callback,
        void*                                   userData,
        std::int32_t                            altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterKbFindHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's V_CalcRefdef(ref_params_t* pparams) call: the client DLL computes a view (origin,
    // angles, view model) before it is drawn, once per view of a rendered frame in a game (the client DLL asks for
    // more views through pparams->nextView). Code after CallNext sees the view it is drawn with and may change it.
    virtual HookHandle RegisterCalcRefdefHook(
        HookCallbackFn<void, ref_params_s*> callback,
        void*                               userData,
        std::int32_t                        altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterCalcRefdefHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's HUD_CreateEntities() call: the client DLL adds its own entities to the frame (through
    // the engine's CL_CreateVisibleEntity), once per rendered frame in a game, after the server's entities.
    virtual HookHandle RegisterHudCreateEntitiesHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudCreateEntitiesHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's HUD_AddEntity(int type, cl_entity_t* ent, const char* modelname) call: whether an entity
    // is drawn in this frame, for each entity the engine adds (`type` is ET_NORMAL, ET_PLAYER, ET_TEMPENTITY or
    // ET_BEAM). The original returns nonzero to draw it; a hook that returns zero hides the entity.
    virtual HookHandle RegisterHudAddEntityHook(
        HookCallbackFn<int, int, cl_entity_s*, const char*> callback,
        void*                                               userData,
        std::int32_t                                        altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudAddEntityHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's HUD_TempEntUpdate(...) call: the client DLL moves and expires the temporary entities and
    // adds the live ones to the frame, once per rendered frame in a game. The arguments are the frame's length, the
    // client time and the gravity, the engine's lists of free and active temporary entities, and its functions to
    // add an entity to the frame and to play a temporary entity's sound.
    virtual HookHandle RegisterHudTempEntUpdateHook(
        HookCallbackFn<void, double, double, double, tempent_s**, tempent_s**, int (*)(cl_entity_s*), void (*)(tempent_s*, float)>
                     callback,
        void*        userData,
        std::int32_t altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudTempEntUpdateHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's HUD_DrawNormalTriangles() call: the client DLL draws opaque geometry with the triangle
    // API, once per rendered view after the world and the entities. Code after CallNext draws with the same view.
    virtual HookHandle RegisterHudDrawNormalTrianglesHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudDrawNormalTrianglesHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's HUD_DrawTransparentTriangles() call: the client DLL draws translucent geometry with the
    // triangle API, once per rendered view after the translucent entities. Code after CallNext draws with the same
    // view. The engine resets the triangle API's render mode after the hooks.
    virtual HookHandle RegisterHudDrawTransparentTrianglesHook(
        HookCallbackFn<void> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudDrawTransparentTrianglesHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's HUD_VoiceStatus(int entindex, qboolean bTalking) call: the voice of a player starts or
    // stops. `entindex` is the entity index of a player whose voice the engine starts or stops playing, -1 when the
    // engine starts or stops recording the local player's voice, -2 when the server's acknowledgement of the local
    // player's voice starts or times out; `bTalking` is nonzero when it starts.
    virtual HookHandle RegisterHudVoiceStatusHook(
        HookCallbackFn<void, int, int> callback,
        void*                          userData,
        std::int32_t                   altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudVoiceStatusHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's CL_CreateMove(float frametime, usercmd_t* cmd, int active) call: the client DLL fills
    // the user command the engine sends to the server (view angles, movement, buttons), once per command while
    // connected to a game. `active` is nonzero while the game has the input (no GameUI or console). Code after
    // CallNext sees the command as the client DLL filled it and may change it, e.g. hold buttons in cmd->buttons.
    virtual HookHandle RegisterClCreateMoveHook(
        HookCallbackFn<void, float, usercmd_s*, int> callback,
        void*                                        userData,
        std::int32_t                                 altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterClCreateMoveHook(HookHandle handle) noexcept = 0;

    // Hook around the engine's HUD_TxferPredictionData(entity_state_t* ps, const entity_state_t* pps, clientdata_t* pcd,
    // const clientdata_t* ppcd, weapon_data_t* wd, const weapon_data_t* pwd) call: the client DLL copies what it
    // predicted (`pps`, `ppcd`, `pwd`) into the state the server just sent (`ps`, `pcd`, `wd`), once per packet of
    // entities while connected to a game, a spectator's own state included. `wd` and `pwd` hold
    // GetWeaponDataCount() weapons, indexed by weapon id; a weapon the player has has a nonzero m_iId. Code after
    // CallNext sees the state as the client DLL left it.
    virtual HookHandle RegisterHudTxferPredictionDataHook(
        HookCallbackFn<void, entity_state_s*, const entity_state_s*, clientdata_s*, const clientdata_s*, weapon_data_s*, const weapon_data_s*> callback,
        void*                                                                                                                                  userData,
        std::int32_t altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterHudTxferPredictionDataHook(HookHandle handle) noexcept = 0;

    // The number of weapon_data_t in the arrays HUD_TxferPredictionData gets: 64 (MAX_WEAPONS of the engine's
    // protocol), 256 when the engine runs a game of Sven Co-op's protocol (SvEngine).
    virtual std::int32_t GetWeaponDataCount() noexcept = 0;

    // The cheat permission the server granted this client: 0 when none or not connected. Not the client's own
    // sv_cheats cvar, which a client may set itself. Nonzero is 1, or the level 1-255 the server sent when the engine
    // runs a game of Sven Co-op's protocol (SvEngine).
    virtual std::int32_t GetCheatsLevel() noexcept = 0;
};

} // namespace goldsrcext
