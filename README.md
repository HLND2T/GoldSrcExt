# GoldSrcExt

Portable, header-only, ABI-stable C++17 extension and whole-function HookChain contracts shared between GoldSrc / HLND2T engines and Metamod plugins.

## Headers

All public headers live under `include/GoldSrcExt/`:

- `GoldSrcExt/base_interface.h` — Adapts Valve's `::IBaseInterface` across HLSDK, HLND2T, GoldSrcSDK, and standalone builds via `__has_include(<interface.h>)` (with an explicit `GOLDSRCEXT_INTERFACE_HEADER` override and a standalone layout-compatible fallback).
- `GoldSrcExt/hook_chain.h` — Pure ABI hook chain types (`HookHandle`, `HookAltitude`, `IHookChain<Ret, Args...>`, `HookCallbackFn<Ret, Args...>`).
- `GoldSrcExt/hook_chain_host.h` — Header-only host-side dispatcher (`CHookChainHost<Ret, Args...>`) supporting descending altitude ordering, FIFO tie-breaking, `CallNext` / `CallOriginal`, an original that receives per-dispatch context (`InvokeWithOriginalContext`), and reentrancy-safe registration/unregistration.
- `GoldSrcExt/plugin.h` — `IGoldSrcPlugin` (`"GoldSrcExtPlugin_002"`), the interface a plugin module exposes through its own `CreateInterface` (`Load` / `Unload`, with `PluginLoadInfo` and `PluginLoadResult`), and `IGoldSrcPluginHost` (`"GoldSrcExtPluginHost_003"`), provided by the host that loads the plugins listed in its plugin manifests: install root, game directory, the two plugins directories, dedicated-server flag, the `CreateInterface` factories of the plugins loaded so far and the parameters of the process's command line (`CheckParm`). Both derive from `::IBaseInterface`. An HLND2T host's factory also provides its file system, Valve's `IFileSystem` (`"VFileSystem009"`), as HLND2T's `public/filesystem.h` declares it: its `Read` and `Write` take a `size_t` size, where older copies of `FileSystem.h` take an `int`, which does not match on 64-bit.
- `GoldSrcExt/base_ui_ext.h` — `IGoldSrcBaseUIExt` (`"GoldSrcClientExt_BaseUI_004"`), deriving from `::IBaseInterface`, providing client-side whole-function hooks around the engine's own `IBaseUI` implementation (`Initialize`, `Start`, `Shutdown`, `Key_Event`, `CallEngineSurfaceAppHandler`, `Paint`, `HideGameUI`, `ActivateGameUI`, `HideConsole`, `ShowConsole`), the SDL major version of the events it passes on, and `ActivateGameUI` / `HideGameUI`, which show and hide the GameUI for a plugin.
- `GoldSrcExt/game_ui_ext.h` — `IGoldSrcGameUIExt` (`"GoldSrcClientExt_GameUI_003"`), deriving from `::IBaseInterface`, providing whole-function hooks around the engine's calls into GameUI's `IGameUI` (`RunFrame`, `IsGameUIActive`, `HasExclusiveInput`, `ConnectToServer`, `DisconnectFromServer`, `OnDisconnectFromServer`, `LoadingStarted`, `LoadingFinished`, `StartProgressBar`, `ContinueProgressBar`, `StopProgressBar`, `SetProgressBarStatusText`, `SetSecondaryProgressBar`, `SetSecondaryProgressBarText`).
- `GoldSrcExt/game_console_ext.h` — `IGoldSrcGameConsoleExt` (`"GoldSrcClientExt_GameConsole_003"`), deriving from `::IBaseInterface`, providing whole-function hooks around the engine's calls into GameUI's console `IGameConsole` (`Activate`, `Hide`, `Clear`, `IsConsoleVisible`, and `Printf` / `DPrintf` with the text already formatted), and `EnumerateHistory`, the text printed on it since GameUI loaded or the console was last cleared.
- `GoldSrcExt/native_game_ui_ext.h` — `IGoldSrcNativeGameUIExt` (`"GoldSrcClientExt_NativeGameUI_002"`), deriving from `::IBaseInterface`, through which a plugin that shows a GameUI of its own keeps all of GameUI's panels hidden and without input with counted suppression handles, GameUI's logic running on.
- `GoldSrcExt/options_dialog_ext.h` — `IGoldSrcOptionsDialogExt` (`"GoldSrcClientExt_OptionsDialog_004"`), deriving from `::IBaseInterface`, providing a whole-function hook around the adding of the pages of GameUI's options dialog, which GameUI runs each time the dialog opens; and `IGoldSrcOptionsDialog` / `IGoldSrcOptionsPage`, which GameUI lends to the hooks for a plugin to add a page of items (check boxes, combo boxes, sliders and text entries, each with a tooltip and a row size of its own), laid out by the text of a VGUI2 `.res` file, and to read them by their handles, to tell before the apply whether it needs an engine restart, which GameUI then asks the player about, and on apply, then report whether the page failed to take them, took them, or took them with an engine restart (`OptionsPageApplyResult`).
- `GoldSrcExt/client_vgui_ext.h` — `IGoldSrcClientVGUIExt` (`"GoldSrcClientExt_ClientVGUI_002"`), deriving from `::IBaseInterface`, providing whole-function hooks around the engine's calls into the client DLL's `IClientVGUI` (`ActivateClientUI`, `HideClientUI`, `HideScoreBoard`, `HideAllVGUIMenu`), run even when the client DLL provides no `IClientVGUI`.
- `GoldSrcExt/client_dll_ext.h` — `IGoldSrcClientDllExt` (`"GoldSrcClientExt_ClientDll_007"`), deriving from `::IBaseInterface`, providing whole-function hooks around the engine's calls into the client DLL's exports (`HUD_Redraw`, `HUD_UpdateClientData`, `HUD_Init`, `HUD_VidInit`, `HUD_Frame`, `HUD_Key_Event`, `IN_ActivateMouse`, `IN_DeactivateMouse`, `KB_Find`, `V_CalcRefdef`, `HUD_CreateEntities`, `HUD_AddEntity`, `HUD_TempEntUpdate`, `HUD_DrawNormalTriangles`, `HUD_DrawTransparentTriangles`, `HUD_VoiceStatus`, `CL_CreateMove`, `HUD_TxferPredictionData`), run even when the client DLL does not export them, the number of weapons in the prediction data (`GetWeaponDataCount`: 64, or 256 under SvEngine), and the cheat permission the server granted the client (`GetCheatsLevel`). HLSDK types are forward-declared (`client_data_s`, `cl_entity_s`, `ref_params_s`, `tempent_s`, `kbutton_s`, `usercmd_s`, `entity_state_s`, `clientdata_s`, `weapon_data_s`).
- `GoldSrcExt/vgui_menu_ext.h` — `IGoldSrcVGUIMenuExt` (`"GoldSrcClientExt_VGUIMenu_001"`), deriving from `::IBaseInterface`, providing a client-side whole-function hook around the client DLL's opening of one of its own VGUI menus (`TeamFortressViewport::ShowVGUIMenu`: the team menu, the MOTD, the map briefing and the like, by the client DLL's number of the menu, with the map whose briefing it shows), through which a plugin showing a UI of its own for a menu keeps the client DLL's closed whatever opens it; and `ShowVGUIMenu`, which a client DLL taking part calls before it opens a menu. A client DLL that does not call it opens its menus as before.
- `GoldSrcExt/engine_factory.h` — `EngineFactoryFn`, the engine's `CreateInterface` factory (Valve's `CreateInterfaceFn`) that the engine hands to client and game DLLs asking for it.
- `GoldSrcExt/client_engine_factory.h` — `IGoldSrcClientEngineFactory` (`"GoldSrcClientDll_EngineFactory_001"`), deriving from `::IBaseInterface`, which a client DLL provides through its own `CreateInterface` for the engine to hand it the engine's `CreateInterface` factory (`EngineFactoryFn`, Valve's `CreateInterfaceFn`) once, after `Initialize` and before `HUD_Init`, so that a client DLL the engine hands no factory otherwise (the HLSDK's VGUI1 clients) can obtain the engine's services for client DLLs, such as `IGoldSrcVGUIMenuExt`.
- `GoldSrcExt/server_engine_factory.h` — `IGoldSrcServerEngineFactory` (`"GoldSrcServerDll_EngineFactory_001"`), deriving from `::IBaseInterface`, which a game DLL provides through its own `CreateInterface` for the engine to hand it the engine's `CreateInterface` factory (`EngineFactoryFn`) once, after `GiveFnptrsToDll`, since `GiveFnptrsToDll` takes no factory. A game DLL must tolerate an engine that never hands one.
- `GoldSrcExt/data_blob.h` — `IGoldSrcDataBlobFactory` (`"GoldSrcDataBlobFactory_001"`) provides fixed-size, reference-counted engine buffers to both client and server modules. See [Sending a sealed object](#sending-a-sealed-object).
- `GoldSrcExt/protobuf_ext.h` — `IGoldSrcProtobufExt` (`"GoldSrcClientExt_Protobuf_006"` on the client and `"GoldSrcServerExt_Protobuf_006"` on the server), deriving from `::IBaseInterface`, through which client DLLs, game DLLs and plugins register senders and receivers of their own serialized Protobuf messages by ID and send them on the host thread over SNS game records (`ProtobufRecordFlags`: `kProtobufRecordReliableGame`, `kProtobufRecordRealtimeGame`, `kProtobufRecordRealtimeEvents`). Receivers validate a payload before it is delivered. Client receivers are recorded in demos and replayed from them unless registered with the `ProtobufReceiverOptions` value `kProtobufReceiverExcludeFromDemo`, for session, private or diagnostic data; server receivers pass `kProtobufReceiverOptionsNone`. The interface requires the case-sensitive message name after the ID in both registration functions and in `GetPeerReceiver`. The query checks the ID, name and a single record and returns the advertised payload limit. Registration copies the name (1–127 ASCII letters, digits, underscores or dots). Never reuse names or IDs for incompatible messages. Rebuild modules against the new header. Receivers are advertised to the peer automatically; senders stay local. Choose the legacy encoding when the peer lacks the receiver. A failed `Send` may also mean a full queue. Unregister each handle before unloading.
  Version `_006` adds `SendObjectBlob` for the reliable in-memory objects introduced in `_005` on HSNW V9. Register their named senders and receivers separately and use `GetPeerObjectReceiver` before `SendObject`. Choose signon, active play or both. The object methods take no default arguments; a receiver passes its `ProtobufObjectDelivery` before its callbacks, with `userData` last as in every registration. `SendObject` copies a borrowed byte range. `SendObjectBlob` retains the sealed storage. Both return a transfer ID on acceptance. Use `CancelObject` while pending. For content referenced by a separate game command, register a `Referenced` receiver and call `AwaitObject` with that ID when the command arrives. The host validates and delivers a complete object once, in either arrival order. Object payloads are excluded from demos. Sender status tracks local submission, with no application-level acknowledgement.
- `GoldSrcExt/signon_ext.h` — `IGoldSrcServerSignonExt` (`"GoldSrcServerExt_Signon_001"`), deriving from `::IBaseInterface`, through which a game DLL or server plugin delivers the content of a resource as a Protobuf object during signon in place of its file. The engine calls the registered callbacks before it sends a client the resource list as an object; a callback sends its objects with `IGoldSrcProtobufExt` and names the resource each one replaces with `SetResourceObject`. The client skips the file once it has accepted the object and downloads it otherwise. Clients that cannot receive the resource list as an object, such as those connected over UDP, get no callback and download the files, so keep precaching them.
- `GoldSrcExt/user_message_ext.h` — `IGoldSrcUserMessageExt` (`"GoldSrcClientExt_UserMessage_003"`), deriving from `::IBaseInterface`, providing a whole-function hook around the engine's dispatch of each user message to the client DLL's handler (name, size and bytes of the message), run even for messages the client DLL does not hook, and the list of the user messages the client knows (name, registered number and size).
- `GoldSrcExt/native_hud_ext.h` — `IGoldSrcNativeHudExt` (`"GoldSrcClientExt_NativeHud_001"`), deriving from `::IBaseInterface`, through which plugins that draw HUD elements of their own suppress the drawing of the native ones (health, damage, armor, ammunition, weapon selection, flashlight, crosshair, death notices, scoreboard, round timer, money, buy zone icon, C4 status icon) with counted suppression handles, the elements' logic running on; and `IGoldSrcClientNativeHud` (`"GoldSrcClientDll_NativeHud_001"`), which a client DLL provides through its own `CreateInterface` for the engine to pass the suppressed elements on.
- `GoldSrcExt/voice_tweak_ext.h` — `IGoldSrcVoiceTweakExt` (`"GoldSrcClientExt_VoiceTweak_002"`), deriving from `::IBaseInterface`, through which a plugin's own voice settings start and end the voice test and read and set the microphone's volume and boost and the other players' volume, in place of the client's legacy `IVoiceTweak` table.
- `GoldSrcExt/command_ext.h` — `IGoldSrcCommandExt` (`"GoldSrcExt_Command_003"`), deriving from `::IBaseInterface`, providing a whole-function hook around the engine's run of each registered console command (by the name it was registered with), through which a plugin can take a command of the engine, the client DLL or the game DLL over; console commands a plugin registers and unregisters (`RegisterCommand` / `UnregisterCommand`, with the command line's tokens passed to the command's function), kept apart from the engine's map memory so they last until the plugin removes them; a whole-function hook around each host frame's run of the command buffer, before which a plugin adds the commands to run in the frame and after which that run is over; and `AddCommandText`, which adds command text to the trusted buffer.
- `GoldSrcExt/console_log_ext.h` — `IGoldSrcConsoleLogExt` (`"GoldSrcExt_ConsoleLog_002"`), deriving from `::IBaseInterface`, through which a plugin receives the engine's log, the text it writes to its system output, on clients and dedicated servers: a sink gets the text printed since the process started, as much of it as the engine keeps, then every print, and a callback before the engine ends the process with a fatal error, after which the sinks get nothing more; and `Print`, which prints to the engine's console as its own prints do, from startup on and on dedicated servers too.
- `GoldSrcExt/input_capture_ext.h` — `IGoldSrcInputCaptureExt` (`"GoldSrcClientExt_InputCapture_003"`), deriving from `::IBaseInterface`, through which plugins take the mouse (cursor, no mouse look) or the keyboard (keys kept from the game) for UI of their own with counted capture handles, and ask whether the engine's UI shows the cursor (`IsUICursorVisible`).
- `GoldSrcExt/render_session_ext.h` — `IGoldSrcRenderSessionExt` (`"GoldSrcClientExt_RenderSession_002"`), deriving from `::IBaseInterface`, notifying plugins when the render session (the renderer's device and its resources) is created and before it is destroyed, and lending the engine's renderer interface of the session to a plugin compiled against the same renderer version (`QueryRenderBridge`).
- `GoldSrcExt/standalone_view_ext.h` — `IGoldSrcStandaloneViewExt` (`"GoldSrcClientExt_StandaloneView_005"`), deriving from `::IBaseInterface`, rendering views of a plugin's own studio models with the first of the quality tiers the view lists at creation, from the most preferred to the least, that the renderer can render at the view's size: each tier is a Legacy, ForwardPlus or PathTracing pipeline, a path tracing mode, a super resolution or ray reconstruction, and whether the view's target is transparent or opaque where the view shows no model; a plugin can query which tier a view renders with (`GetViewQualityTier`). An opaque view (PathTracing, or ForwardPlus when its tier asks) shows its background color (`SetViewBackgroundColor`) where it shows no model. The views draw with a camera, clock and lighting of the plugin's choosing, through the Studio V2 interface the engine negotiated with the client, or the client's legacy `StudioDrawPlayer` / `StudioDrawModel` when it exports only those; players are drawn as the local player, with player information the engine keeps apart. They render into render targets the engine holds for the plugin's UI to sample every frame, with or without a map loaded.
- `GoldSrcExt/scene_view_ext.h` — `IGoldSrcSceneViewExt` (`"GoldSrcClientExt_SceneView_002"`), deriving from `::IBaseInterface`, rendering views of the frame's scene, the one the main view renders, from another camera into targets of display or HDR color the engine holds on the render session, which keep their content from frame to frame, and showing those targets on faces of the loaded map's brush models in place of the faces' textures (surface overrides): the mirrors, monitors and portals of a map. A view has a camera, a point whose potentially visible set it draws, up to six world space clip planes and the entity it looks from (none, so that it draws the local player); it renders only between the frame's scene and its main view, as in a main camera callback, which the engine calls with the main view's final camera (after `V_CalcRefdef`, demo playback and `chase_active` placed it) before the main view renders, and the engine renders it with its Legacy and Forward+ pipelines, not with path tracing. An override samples its target at the screen position, mirrored or not, or at the face's texture coordinates, optionally under the face's own masked texture; overrides are created, enabled and disabled in `HUD_CreateEntities` to show in the same frame, and the engine releases them when the map unloads.
- `GoldSrcExt/video_ext.h` — `IGoldSrcVideoExt` (`"GoldSrcClientExt_Video_001"`), deriving from `::IBaseInterface`, playing WebM videos (VP8 / VP9 with Vorbis or Opus audio) from a game path or a validated local file below the engine's install directory, with player handles a plugin plays, pauses, stops, rewinds, loops, mutes and sets the volume of. The engine decodes each video on a thread of its own, clocked by its audio, and uploads the picture to show into a video surface it holds on the render session for the plugin's UI to sample, recreating it with the session and destroying the players a plugin leaves behind when it unloads. An engine built without video playback still provides it, failing to open players with `kNotSupported`.
- `GoldSrcExt/download_ext.h` — `IGoldSrcDownloadExt` (`"GoldSrcServerExt_Download_002"`), deriving from `::IBaseInterface`, providing whole-function download interception and client drop primitives without exposing private `client_t` layouts.
- `GoldSrcExt/game_dll_proxy_host.h` — `IGameDllProxyHost` (`"GoldSrcServerExt_GameDllProxyHost_001"`), deriving from `::IBaseInterface`, allowing game-DLL proxy loaders such as Metamod to register the real mod DLL handle and path without legacy PE/ELF export-table patching.
- `GoldSrcExt/server_physics_ext.h` — `IGoldSrcServerPhysicsExt` (`"GoldSrcServerExt_Physics_002"`), deriving from `::IBaseInterface`, providing whole-function physics/push/movevars hook chains, precached model & frametime queries, and `TestEntityPositionEx` without exposing private `areanode_t` layouts.
- `GoldSrcExt/entity_op_ext.h` — `IGoldSrcEntityOpExt` (`"GoldSrcServerExt_EntityOp_002"`), deriving from `::IBaseInterface`, providing portable server-side polymorphic entity operations (`Precache`, `TraceAttack`, `TakeDamage`, `TakeHealth`, `Killed`, `Respawn`, `Use`, `IsPlayer`, `IsAlive`, `PrivateDataToEdict`) via `edict_s*` handles without private `CBaseEntity` layouts or vtable indices.
- `GoldSrcExt/svencoop/server/angelscript_ext.h` — `goldsrcext::svencoop::ISvenCoopAngelScriptExt` (`"SvenCoopServerExt_AngelScript_003"`), deriving from `::IBaseInterface`, exposing Sven Co-op server AngelScript lifecycle callbacks, API registration, hook/callable dispatch, and container helpers without private symbol scanning or `asSFuncPtr` layout coupling.
- `GoldSrcExt/svencoop/server/angelscript_module_ext.h` — `goldsrcext::svencoop::ISvenCoopAngelScriptModuleExt` (`"SvenCoopServerExt_AngelScriptModule_001"`), deriving from `::IBaseInterface`, notifying plugins before a script module is discarded so they can release references to its functions and types; optional on legacy bridges.
- `GoldSrcExt/svencoop/server/playermove_ext.h` — `goldsrcext::svencoop::ISvenCoopPlayerMoveExt` (`"SvenCoopServerExt_PlayerMove_002"`), deriving from `::IBaseInterface`, providing whole-function `PlayStepSound` and `PM_PlaySoundFX_SERVER` hooks without private `CPlayerMove` member offsets.
- `GoldSrcExt/svencoop/server/entity_hooks_ext.h` — `goldsrcext::svencoop::ISvenCoopEntityHooksExt` (`"SvenCoopServerExt_EntityHooks_002"`), deriving from `::IBaseInterface`, providing whole-function hooks for `TraceAttack`, breakable damage/death, player damage/healing, entity relationship, and grapple target classification without vtable patching or private entity member offsets.
- `GoldSrcExt/svencoop/server/entity_op_ext.h` — `goldsrcext::svencoop::ISvenCoopEntityOpExt` (`"SvenCoopServerExt_EntityOp_002"`), single-inheriting from `goldsrcext::IGoldSrcEntityOpExt`, adding Sven Co-op entity operations (`TakeHealthCap`, `TakeArmor`, `IsRevivable`, `BeginRevive`, `EndRevive`).

## Sending a sealed object

Query `kGoldSrcDataBlobFactoryInterfaceName` and the local Protobuf `_006` interface from the engine factory.
Modules built against `_005` must be rebuilt. The data factory is independent of Steam. Check that both services are available
and that `GetPeerObjectReceiver` accepts the registered name and size before preparing an object.

Write the serialized message directly into the zeroed, fixed-size allocation. For example, with Protobuf Lite,
the caller can keep a sealed reference for retries or for other players.

```cpp
#include <GoldSrcExt/protobuf_ext.h>

template <class Message>
goldsrcext::DataBlobPtr<goldsrcext::IGoldSrcDataBlob> SerializeObject(
    goldsrcext::IGoldSrcDataBlobFactory& factory, const Message& message)
{
    const auto bytes = message.ByteSizeLong();
    if (!bytes || bytes > goldsrcext::kProtobufMaxObjectBytes)
        return {};

    goldsrcext::IGoldSrcMutableDataBlob* pOutput{};
    if (!factory.Create(static_cast<std::uint32_t>(bytes), &pOutput))
        return {};
    goldsrcext::DataBlobPtr<goldsrcext::IGoldSrcMutableDataBlob> writer(pOutput);
    if (!message.SerializeToArray(writer->GetDataPtr(), static_cast<int>(bytes)))
        return {};
    writer->Seal();
    return writer;
}
```

On the host thread, pass the sealed buffer to `protobuf->SendObjectBlob(sender, player, blob.get(), &objectId)`.
Only `Queued` writes the ID and retains the underlying bytes. Each accepted send has its own transfer ID,
budget charge and cancellation. A `Backpressure` result lets you retry the same blob later.
Release your reference when finished. Stop using writable pointers before `Seal()`.
Use `CreateCopy` for a sealed snapshot of existing bytes, or `SendObject` for a single borrowed byte range.

## ABI & Portability Guarantees

- **C++17, zero STL across binary boundaries**: virtual interfaces pass only primitive types, pointers, opaque handles, and plain function pointers.
- **No RTTI required; host frame aborts unwind through plugins**: all headers compile cleanly under both default settings and `-fno-exceptions -fno-rtti`. A host aborts its frame by throwing through hook callbacks and the methods not declared `noexcept`, except where it does not abort, so a plugin is built with C++ exceptions enabled (see [Host Frame Aborts](#host-frame-aborts)).
- **Whole-function hooks only**: portable contracts never encode mid-function instruction offsets or binary-specific patch points.
- **Strict interface versioning**: once an interface version string (e.g. `GoldSrcServerExt_Download_001`) is published, existing virtual slots and signatures are frozen. Breaking changes require a new version string.
- **Per-module, per-function backend selection**: plugins query the host module's `CreateInterface` first and fall back to legacy gamedata/inline-hook bridges only when the host does not expose the interface.

## Host Frame Aborts

GoldSrc engines abort the current frame on `Host_Error` / `Host_EndGame`. A native C++ host does it by throwing an
exception of its own and catching it where the frame starts. The abort unwinds every frame in between at once,
whether it belongs to the engine, the game DLL or a plugin: after it, only destructors run. The engine has already
shut the server and the client down, as after any disconnect.

Only some of the engine's work aborts: running a console command, reading the server's messages, running the server
and the game DLL code it calls, playing a demo and loading a map. From a plugin, these calls can abort the frame:

- `CallNext` and `CallOriginal` of a hook chain, and so every hook callback (`HookCallbackFn` is not `noexcept`), except
  where the host does not abort (below);
- methods of these contracts not declared `noexcept` (each interface lists them), except the client UI services below.
  A `noexcept` method never aborts;
- engine functions called directly through a legacy function table or interface (`enginefuncs_t`, `cl_enginefuncs`,
  the engine's `IBaseUI`), for example `pfnPrecacheModel` with a model not precached after loading.

The host does not abort the frame while it updates the screen (drawing the view, the HUD and the VGUI2 panels, and
running the GameUI and VGUI2 frames from `IBaseUI::Paint`, also for the loading progress), prints to the console, or runs
these client UI services:

- `IGoldSrcBaseUIExt::ActivateGameUI` and `HideGameUI`;
- `IGoldSrcInputCaptureExt::AcquireInputCapture` and `ReleaseInputCapture`;
- `IGoldSrcNativeGameUIExt::AcquireNativeGameUISuppression` and `ReleaseNativeGameUISuppression`;
- `IGoldSrcVoiceTweakExt::StartVoiceTweakMode` and `EndVoiceTweakMode`;
- the hooks of `IGoldSrcVGUIMenuExt::RegisterShowVGUIMenuHook`, which run inside the client DLL.

None of the work that aborts runs there, so the hooks and plugin code the host runs there see no abort, and a plugin
calls these services from any of its code, as it calls a `noexcept` method. Should an abort be raised there all the same
(by a game DLL whose server a disconnect on the screen shuts down), the host ends the process with a fatal error
instead of unwinding.

A plugin:

- **Enables C++ exceptions and the shared runtime**: MSVC `/EHsc` and `/MD`; GCC and Clang by default, with the shared
  `libstdc++` and `libgcc_s`. Under `/EHsc` MSVC assumes `extern "C"` functions never throw: do not define hook
  callbacks `extern "C"`.
- **Is exception-neutral around these calls**: state that must be restored is held by objects whose destructors
  restore it; code after a call that aborts does not run.
- **Does not swallow an abort**: a `catch (...)` that does not rethrow lets the engine run on after it has shut the
  game down. The host's abort types do not derive from `std::exception`, so `catch (const std::exception&)` is safe.
- **Calls nothing that can abort from destructors and from callbacks declared `noexcept`** (render session, console
  history, AngelScript registration and module discard), only methods that do not abort: an abort that reaches one of
  them ends the process.
- **Keeps the abort out of code that cannot unwind it**: C code built without unwind tables, or a library or script VM
  that catches every exception. Make the calls that can abort outside such code, for example by queuing them until it
  returns. The AngelScript VM of an HLND2T Sven Co-op server is not such code: an abort raised in a function that a
  plugin registers leaves the script, which cannot catch it, and comes out of the call that ran the script (for a
  plugin, `CallHookV`, `CallCallableV` and the dictionary methods of `ISvenCoopAngelScriptExt` that are not
  `noexcept`).

A host catches the abort only where its frame starts, and where a frame cannot unwind it (for example a step of the
cleanup before an abort, which must not stop the cleanup); there it reports the abort and drops it.

A hook may keep the `IHookChain` of an enclosing dispatch and call its `CallOriginal` from a nested one, but that
original sees the engine state of the innermost call (for a command, the arguments and source of the inner command);
for a nested dispatch of the same chain, it runs the innermost dispatch's original.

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
