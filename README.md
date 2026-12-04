# GoldSrcExt

Portable, header-only, ABI-stable C++17 extension and whole-function HookChain contracts shared between GoldSrc / HLND2T engines and Metamod plugins.

## Headers

All public headers live under `include/GoldSrcExt/`:

- `GoldSrcExt/base_interface.h` — Adapts Valve's `::IBaseInterface` across HLSDK, HLND2T, GoldSrcSDK, and standalone builds via `__has_include(<interface.h>)` (with an explicit `GOLDSRCEXT_INTERFACE_HEADER` override and a standalone layout-compatible fallback).
- `GoldSrcExt/hook_chain.h` — Pure ABI hook chain types (`HookHandle`, `HookAltitude`, `IHookChain<Ret, Args...>`, `HookCallbackFn<Ret, Args...>`).
- `GoldSrcExt/hook_chain_host.h` — Header-only host-side dispatcher (`CHookChainHost<Ret, Args...>`) supporting descending altitude ordering, FIFO tie-breaking, `CallNext` / `CallOriginal`, and reentrancy-safe registration/unregistration.
- `GoldSrcExt/plugin.h` — `IGoldSrcPlugin` (`"GoldSrcExtPlugin_001"`), the interface a plugin module exposes through its own `CreateInterface` (`Load` / `Unload`, with `PluginLoadInfo` and `PluginLoadResult`), and `IGoldSrcPluginHost` (`"GoldSrcExtPluginHost_001"`), provided by the host that loads the plugins listed in its plugin manifests: install root, game directory, the two plugins directories, dedicated-server flag and the `CreateInterface` factories of the plugins loaded so far. Both derive from `::IBaseInterface`.
- `GoldSrcExt/base_ui_ext.h` — `IGoldSrcBaseUIExt` (`"GoldSrcClientExt_BaseUI_002"`), deriving from `::IBaseInterface`, providing client-side whole-function hooks around the engine's own `IBaseUI` implementation (`Initialize`, `Start`, `Shutdown`, `Key_Event`, `CallEngineSurfaceAppHandler`, `Paint`, `HideGameUI`, `ActivateGameUI`, `HideConsole`, `ShowConsole`), the SDL major version of the events it passes on, and `ActivateGameUI` / `HideGameUI`, which show and hide the GameUI for a plugin.
- `GoldSrcExt/game_ui_ext.h` — `IGoldSrcGameUIExt` (`"GoldSrcClientExt_GameUI_002"`), deriving from `::IBaseInterface`, providing whole-function hooks around the engine's calls into GameUI's `IGameUI` (`RunFrame`, `IsGameUIActive`, `HasExclusiveInput`, `ConnectToServer`, `DisconnectFromServer`, `OnDisconnectFromServer`, `LoadingStarted`, `LoadingFinished`, `StartProgressBar`, `ContinueProgressBar`, `StopProgressBar`, `SetProgressBarStatusText`, `SetSecondaryProgressBar`, `SetSecondaryProgressBarText`).
- `GoldSrcExt/game_console_ext.h` — `IGoldSrcGameConsoleExt` (`"GoldSrcClientExt_GameConsole_002"`), deriving from `::IBaseInterface`, providing whole-function hooks around the engine's calls into GameUI's console `IGameConsole` (`Activate`, `Hide`, `Clear`, `IsConsoleVisible`, and `Printf` / `DPrintf` with the text already formatted), and `EnumerateHistory`, the text printed on it since GameUI loaded or the console was last cleared.
- `GoldSrcExt/native_game_ui_ext.h` — `IGoldSrcNativeGameUIExt` (`"GoldSrcClientExt_NativeGameUI_001"`), deriving from `::IBaseInterface`, through which a plugin that shows a GameUI of its own keeps all of GameUI's panels hidden and without input with counted suppression handles, GameUI's logic running on.
- `GoldSrcExt/client_vgui_ext.h` — `IGoldSrcClientVGUIExt` (`"GoldSrcClientExt_ClientVGUI_001"`), deriving from `::IBaseInterface`, providing whole-function hooks around the engine's calls into the client DLL's `IClientVGUI` (`ActivateClientUI`, `HideClientUI`, `HideScoreBoard`, `HideAllVGUIMenu`), run even when the client DLL provides no `IClientVGUI`.
- `GoldSrcExt/client_dll_ext.h` — `IGoldSrcClientDllExt` (`"GoldSrcClientExt_ClientDll_005"`), deriving from `::IBaseInterface`, providing whole-function hooks around the engine's calls into the client DLL's exports (`HUD_Redraw`, `HUD_UpdateClientData`, `HUD_Init`, `HUD_VidInit`, `HUD_Frame`, `HUD_Key_Event`, `IN_ActivateMouse`, `IN_DeactivateMouse`, `KB_Find`, `V_CalcRefdef`, `HUD_CreateEntities`, `HUD_AddEntity`, `HUD_TempEntUpdate`, `HUD_DrawNormalTriangles`, `HUD_DrawTransparentTriangles`, `HUD_VoiceStatus`, `CL_CreateMove`, `HUD_TxferPredictionData`), run even when the client DLL does not export them, and the number of weapons in the prediction data (`GetWeaponDataCount`: 64, or 256 under SvEngine). HLSDK types are forward-declared (`client_data_s`, `cl_entity_s`, `ref_params_s`, `tempent_s`, `kbutton_s`, `usercmd_s`, `entity_state_s`, `clientdata_s`, `weapon_data_s`).
- `GoldSrcExt/user_message_ext.h` — `IGoldSrcUserMessageExt` (`"GoldSrcClientExt_UserMessage_001"`), deriving from `::IBaseInterface`, providing a whole-function hook around the engine's dispatch of each user message to the client DLL's handler (name, size and bytes of the message), run even for messages the client DLL does not hook.
- `GoldSrcExt/native_hud_ext.h` — `IGoldSrcNativeHudExt` (`"GoldSrcClientExt_NativeHud_001"`), deriving from `::IBaseInterface`, through which plugins that draw HUD elements of their own suppress the drawing of the native ones (health, damage, armor, ammunition, weapon selection, flashlight, crosshair, death notices) with counted suppression handles, the elements' logic running on; and `IGoldSrcClientNativeHud` (`"GoldSrcClientDll_NativeHud_001"`), which a client DLL provides through its own `CreateInterface` for the engine to pass the suppressed elements on.
- `GoldSrcExt/voice_tweak_ext.h` — `IGoldSrcVoiceTweakExt` (`"GoldSrcClientExt_VoiceTweak_001"`), deriving from `::IBaseInterface`, through which a plugin's own voice settings start and end the voice test and read and set the microphone's volume and boost and the other players' volume, in place of the client's legacy `IVoiceTweak` table.
- `GoldSrcExt/command_ext.h` — `IGoldSrcCommandExt` (`"GoldSrcExt_Command_001"`), deriving from `::IBaseInterface`, providing a whole-function hook around the engine's run of each registered console command (by the name it was registered with), through which a plugin can take a command of the engine, the client DLL or the game DLL over.
- `GoldSrcExt/input_capture_ext.h` — `IGoldSrcInputCaptureExt` (`"GoldSrcClientExt_InputCapture_002"`), deriving from `::IBaseInterface`, through which plugins take the mouse (cursor, no mouse look) or the keyboard (keys kept from the game) for UI of their own with counted capture handles, and ask whether the engine's UI shows the cursor (`IsUICursorVisible`).
- `GoldSrcExt/render_session_ext.h` — `IGoldSrcRenderSessionExt` (`"GoldSrcClientExt_RenderSession_002"`), deriving from `::IBaseInterface`, notifying plugins when the render session (the renderer's device and its resources) is created and before it is destroyed, and lending the engine's renderer interface of the session to a plugin compiled against the same renderer version (`QueryRenderBridge`).
- `GoldSrcExt/download_ext.h` — `IGoldSrcDownloadExt` (`"GoldSrcServerExt_Download_001"`), deriving from `::IBaseInterface`, providing whole-function download interception and client drop primitives without exposing private `client_t` layouts.
- `GoldSrcExt/game_dll_proxy_host.h` — `IGameDllProxyHost` (`"GoldSrcServerExt_GameDllProxyHost_001"`), deriving from `::IBaseInterface`, allowing game-DLL proxy loaders such as Metamod to register the real mod DLL handle and path without legacy PE/ELF export-table patching.
- `GoldSrcExt/server_physics_ext.h` — `IGoldSrcServerPhysicsExt` (`"GoldSrcServerExt_Physics_001"`), deriving from `::IBaseInterface`, providing whole-function physics/push/movevars hook chains, precached model & frametime queries, and `TestEntityPositionEx` without exposing private `areanode_t` layouts.
- `GoldSrcExt/entity_op_ext.h` — `IGoldSrcEntityOpExt` (`"GoldSrcServerExt_EntityOp_001"`), deriving from `::IBaseInterface`, providing portable server-side polymorphic entity operations (`Precache`, `TraceAttack`, `TakeDamage`, `TakeHealth`, `Killed`, `Respawn`, `Use`, `IsPlayer`, `IsAlive`, `PrivateDataToEdict`) via `edict_s*` handles without private `CBaseEntity` layouts or vtable indices.
- `GoldSrcExt/svencoop/server/angelscript_ext.h` — `goldsrcext::svencoop::ISvenCoopAngelScriptExt` (`"SvenCoopServerExt_AngelScript_001"`), deriving from `::IBaseInterface`, exposing Sven Co-op server AngelScript lifecycle callbacks, API registration, hook/callable dispatch, and container helpers without private symbol scanning or `asSFuncPtr` layout coupling.
- `GoldSrcExt/svencoop/server/angelscript_module_ext.h` — `goldsrcext::svencoop::ISvenCoopAngelScriptModuleExt` (`"SvenCoopServerExt_AngelScriptModule_001"`), deriving from `::IBaseInterface`, notifying plugins before a script module is discarded so they can release references to its functions and types; optional on legacy bridges.
- `GoldSrcExt/svencoop/server/playermove_ext.h` — `goldsrcext::svencoop::ISvenCoopPlayerMoveExt` (`"SvenCoopServerExt_PlayerMove_001"`), deriving from `::IBaseInterface`, providing whole-function `PlayStepSound` and `PM_PlaySoundFX_SERVER` hooks without private `CPlayerMove` member offsets.
- `GoldSrcExt/svencoop/server/entity_hooks_ext.h` — `goldsrcext::svencoop::ISvenCoopEntityHooksExt` (`"SvenCoopServerExt_EntityHooks_001"`), deriving from `::IBaseInterface`, providing whole-function hooks for `TraceAttack`, breakable damage/death, player damage/healing, entity relationship, and grapple target classification without vtable patching or private entity member offsets.
- `GoldSrcExt/svencoop/server/entity_op_ext.h` — `goldsrcext::svencoop::ISvenCoopEntityOpExt` (`"SvenCoopServerExt_EntityOp_001"`), single-inheriting from `goldsrcext::IGoldSrcEntityOpExt`, adding Sven Co-op entity operations (`TakeHealthCap`, `TakeArmor`, `IsRevivable`, `BeginRevive`, `EndRevive`).

## ABI & Portability Guarantees

- **C++17, zero STL across binary boundaries**: virtual interfaces pass only primitive types, pointers, opaque handles, and plain function pointers.
- **No exceptions or RTTI required**: all headers compile cleanly under both default settings and `-fno-exceptions -fno-rtti`. All virtual methods and hook callbacks are `noexcept`.
- **Whole-function hooks only**: portable contracts never encode mid-function instruction offsets or binary-specific patch points.
- **Strict interface versioning**: once an interface version string (e.g. `GoldSrcServerExt_Download_001`) is published, existing virtual slots and signatures are frozen. Breaking changes require a new version string.
- **Per-module, per-function backend selection**: plugins query the host module's `CreateInterface` first and fall back to legacy gamedata/inline-hook bridges only when the host does not expose the interface.

## Host Frame Aborts

GoldSrc engines abort the current frame on `Host_Error` / `Host_EndGame`. A native C++ host does it by unwinding the
engine's own stack, which must never cross a plugin's `noexcept` hook callback. A host keeps that rule for what it
dispatches; plugins keep the rest:

- **Through a hook chain**: an abort raised by the original, or by engine code a hook callback reaches through a hooked
  engine path or an interface method of these contracts, unwinds that engine code at once and is held by the host.
  The callback returns normally, and the host resumes the abort after the chain returns. The engine has already shut
  the server and the client down, as after any disconnect. Once an abort is held, `CallOriginal` and the original at
  the end of `CallNext` run no engine code and return a default value; the later hooks `CallNext` reaches still run
  and may return another value, so a callback cannot take the result of `CallNext` as success.
- **Aborts a host cannot resume**: behind a path that cannot unwind (for example a console print, which the engine
  calls from `noexcept` code), the host reports the abort and drops it.
- **Direct engine calls from a callback are not covered**: do not call an engine function that can raise
  `Host_Error` / `Host_EndGame` directly from a hook callback, through a legacy function table or interface (for
  example `pfnPrecacheModel` with a model not precached after loading, the engine's `IBaseUI`: show and hide the
  GameUI through `IGoldSrcBaseUIExt` instead, or the client's `pVoiceTweak`: use `IGoldSrcVoiceTweakExt` instead).
  The abort would unwind into the plugin's `noexcept` frame and terminate the process. Interface methods of these
  contracts are `noexcept`: a host holds any abort raised behind one, so plugins may call them.
- **`CallOriginal` of an enclosing chain**: a hook may keep the `IHookChain` of an enclosing dispatch and call its
  `CallOriginal` from a nested one, but that original sees the engine state of the innermost call (for a command, the
  arguments and source of the inner command); for a nested dispatch of the same chain, it runs the innermost
  dispatch's original.

## CMake Usage

```cmake
# Via submodule or FetchContent
add_subdirectory(thirdparty/GoldSrcExt)
target_link_libraries(my_plugin PRIVATE GoldSrcExt::Headers)
```

To build and run the standalone unit tests:

```bash
cmake -S . -B build -DGOLDSRCEXT_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## License

MIT License. See [LICENSE](LICENSE).
