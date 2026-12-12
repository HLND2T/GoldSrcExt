#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcSceneViewExtInterfaceName = "GoldSrcClientExt_SceneView_002";

// Opaque handle identifying a scene view target. Zero represents an invalid or released one; the engine never gives a
// handle out twice.
using SceneViewTargetHandle = std::uint64_t;

inline constexpr SceneViewTargetHandle kInvalidSceneViewTargetHandle = 0;

// Opaque handle identifying a surface override. Zero represents an invalid or released one; the engine never gives a
// handle out twice.
using SurfaceOverrideHandle = std::uint64_t;

inline constexpr SurfaceOverrideHandle kInvalidSurfaceOverrideHandle = 0;

// The most clip planes a scene view has.
inline constexpr std::uint32_t kMaxSceneViewClipPlanes = 6;

// The result of a scene view call.
enum class SceneViewResult : std::uint32_t
{
    kOk = 0,

    // The engine has no render session to render or draw with.
    kNotSupported = 1,

    // One of:
    // - a null pointer;
    // - a target size of zero, or larger than the renderer's largest texture size;
    // - an unknown target content;
    // - a field of view outside (0, 180) degrees;
    // - a value that is not finite;
    // - a clip plane whose normal is not unit length, or more than kMaxSceneViewClipPlanes clip planes;
    // - an unknown UV source;
    // - no faces, or a face listed twice;
    // - a face that is not one of the brush model's faces drawn with a texture (sky, water and degenerate faces are
    //   not).
    kInvalidArgument = 2,

    // The handle is not one of a target or a surface override that exists, or the surface override's map is gone
    // (see IGoldSrcSceneViewExt::CreateSurfaceOverride).
    kInvalidHandle = 3,

    kOutOfMemory = 4,

    // RenderView was called outside its window in the frame, CreateSurfaceOverride or SetSurfaceOverrideEnabled while
    // the engine collects or records the frame, or any method from code the engine called back while it ran a method
    // of the service (see IGoldSrcSceneViewExt).
    kNotNow = 5,

    // No map is loaded, or the brush model is not one of the map's inline models ("*N", N from 1).
    kNoMap = 6,

    // The frame renders no scene: no map is loaded, or the frame's scene could not be submitted.
    kNoScene = 7,

    // The frame renders with a pipeline that scene views do not support yet. The engine renders scene views with its
    // Legacy and Forward+ pipelines; with its path tracing pipeline surface overrides show the faces' own textures.
    kPipelineUnsupported = 8,

    // An enabled surface override of the same brush model already replaces one of the faces.
    kFacesInUse = 9,

    // The target was rendered into already in this frame.
    kTargetRendered = 10,
};

// What a target holds (see SceneViewTargetDesc).
enum class SceneViewTargetContent : std::uint32_t
{
    // The color to display, as the main view shows it.
    kDisplayColor = 0,

    // HDR color, for the surface overrides of the Forward+ pipeline: a view of the Forward+ pipeline leaves the
    // radiance of its scene, before exposure, bloom and tone mapping, which the main view then applies to the faces
    // showing the target together with the rest of its scene, once. A view of the Legacy pipeline leaves the color to
    // display, as into a kDisplayColor target. A renderer that cannot hold HDR color gets a kDisplayColor target instead,
    // whose color the surface overrides of the Forward+ pipeline show tone mapped a second time.
    kHDRColor = 1,
};

// A target to create (see IGoldSrcSceneViewExt::CreateTarget).
struct SceneViewTargetDesc
{
    // In pixels.
    std::uint32_t width;
    std::uint32_t height;

    SceneViewTargetContent content;
};

// A world space plane of a scene view: the view keeps the points p for which dot(normal, p) >= distance and clips the
// others away, as a mirror clips what is behind it.
struct SceneViewClipPlane
{
    // Unit length.
    float normal[3];
    float distance;
};

// The view to render into a target (see IGoldSrcSceneViewExt::RenderView), in world units and degrees, as the engine's
// refdef has them.
struct SceneViewDesc
{
    float origin[3];
    // Pitch, yaw and roll.
    float angles[3];
    // The field of view as the client sets the main view's: the engine's scr_fov, which the client's HUD sets from its
    // own fov (gHUD.m_iFOV in the SDK clients). The engine takes it for the target's size as for the main view's:
    // horizontal, or vertical with r_vertical_fov, then widened for a wide target as gl_widescreen_yfov asks. A view
    // of the main view's size and fov therefore has the main view's projection, which a surface override sampling the
    // target at the screen position (SurfaceOverrideUVSource::kScreen) needs.
    float fov;

    // The point whose potentially visible set the view draws, such as the source of a portal. It may differ from
    // origin, which a mirror reflects into a place the map does not see from.
    float visibilityOrigin[3];

    // The entity the view looks from, as ref_params_t::viewentity: the client's studio draw policy hides it from the
    // view as it hides the player it looks from in first person. 0 looks from no entity, which draws the local player,
    // as a mirror or a portal does.
    std::int32_t viewEntity;

    // 0 to kMaxSceneViewClipPlanes planes, read only during the call.
    const SceneViewClipPlane* clipPlanes;
    std::uint32_t             clipPlaneCount;
};

// The camera the main view of the frame renders from, in world units and degrees, as the engine's refdef has it: final,
// after the client's V_CalcRefdef, then demo playback and chase_active moved it (see
// IGoldSrcSceneViewExt::RegisterMainCameraCallback).
struct SceneViewMainCamera
{
    float origin[3];
    // Pitch, yaw and roll.
    float angles[3];
    // The unit axes of angles.
    float forward[3];
    float right[3];
    float up[3];
    // The main view's rectangle on the screen in pixels: x, y, width and height, as ref_params_t::viewport.
    std::int32_t viewport[4];
    // The field of view the main view renders with: the engine's scr_fov (see SceneViewDesc::fov).
    float fov;
    // The distance of the main view's far clip plane: the server's sv_zmax (movevars_t::zmax).
    float farDistance;
};

// Callback signature for the main camera of a frame. `userData` is the opaque pointer supplied during registration,
// `camera` is read only during the call. Declared noexcept: the engine does not abort the frame while it draws it (see
// Host Frame Aborts in README.md), and the callback calls only methods that do not abort.
using SceneViewMainCameraCallbackFn = void (*)(void* userData, const SceneViewMainCamera& camera) noexcept;

// Where a surface override samples its target.
enum class SurfaceOverrideUVSource : std::uint32_t
{
    // At the position of the pixel in the view that draws the face, as a portal shows what is behind it.
    kScreen = 0,

    // As kScreen, flipped left to right, as a mirror shows what is in front of it.
    kScreenMirrored = 1,

    // At the face's texture coordinates, the target's top at the texture's top, as a monitor shows a camera's picture.
    kSurfaceUV = 2,
};

// A surface override to create (see IGoldSrcSceneViewExt::CreateSurfaceOverride).
struct SurfaceOverrideDesc
{
    // The inline brush model of the loaded map whose faces the override replaces: N of the model "*N", from 1. A client
    // takes it from the model of a brush entity drawing it: for cl_entity_t* entity, entity->model->type is mod_brush,
    // entity->model->name is "*N", and std::atoi(entity->model->name + 1) is N. The world ("*0") has no overrides.
    std::int32_t brushModel;

    // The faces, by their index in the map's face lump (msurface_t's index in model_t::surfaces, from the model's
    // firstmodelsurface on), each listed once: 1 or more of the brush model's faces drawn with a texture. Read only
    // during the call.
    const std::uint32_t* faces;
    std::uint32_t        faceCount;

    SceneViewTargetHandle   target;
    SurfaceOverrideUVSource uvSource;

    // Draws a face's own texture over the target where the texture is opaque, for the faces whose texture is masked
    // (its name starts with '{'), as a fence in front of a portal.
    bool keepMaskedOverlay;

    // Whether the override replaces the faces from the start (see IGoldSrcSceneViewExt::SetSurfaceOverrideEnabled).
    bool enabled;
};

// Client-side service rendering views of the frame's scene into targets, and showing the targets on faces of the map's
// brush models in place of the faces' textures: the mirrors, monitors and portals of a map.
//
// A target is a render target the engine holds on the render session (see IGoldSrcRenderSessionExt). It keeps what the
// last view rendered into it from frame to frame, so a view may render into it every few frames; it is transparent
// before its first view, and again after the render session was recreated, until a view renders into it.
//
// RenderView renders the frame's scene, the one the main view renders, from another camera into a target. A surface
// override shows a target on faces of a brush model, opaque, unlit and without fog, in the views that render the frame
// to the screen; views rendering into a target, scene views included, hide every overridden face. Overrides belong to
// the map: the engine releases them when the map unloads, also when it reloads the map for a recreated render session.
//
// The order of a frame: the client creates, releases, enables and disables overrides in HUD_CreateEntities, before the
// engine collects the frame's scene, so the scene of that frame shows them. From then until the frame is recorded,
// creating, enabling and disabling overrides gives SceneViewResult::kNotNow; releasing one still succeeds, and it
// shows until the frame ends. It renders the scene views in a main camera callback (see RegisterMainCameraCallback),
// once the main camera of the frame is final and before the main view renders; the main view then shows what they
// rendered.
//
// Targets and overrides a client or plugin has not released are released by the engine when the client unloads or the
// plugins unload. The methods are called on the main thread. A plugin that opens a view of its own on the render bridge
// must not call the service until it closes the view.
//
// While a method of the service runs, the engine may call back into the client or a plugin: a console hook its logging
// runs, or the client's studio draw policy while RenderView renders. That code must not call the service: such a call
// does nothing and gives SceneViewResult::kNotNow, or false from ReleaseTarget and ReleaseSurfaceOverride.
//
// Provided natively by compatible engines (e.g. HLND2T) via CreateInterface().
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - All methods are noexcept and do not abort the frame (see Host Frame Aborts in README.md).
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcSceneViewExt : public ::IBaseInterface
{
public:
    ~IGoldSrcSceneViewExt() noexcept override = default;

    // Creates a target of desc's size and content, which sets *target; *target is left unchanged on failure. A target
    // never changes size or content: create another one for another.
    virtual SceneViewResult CreateTarget(const SceneViewTargetDesc& desc, SceneViewTargetHandle* target) noexcept = 0;

    // Releases a target. Surface overrides showing it keep showing what it holds until they are released, or until the
    // render session is recreated: they then show the faces' own textures, and still keep other enabled overrides off
    // their faces. Returns true if the handle was of a target; false also when called back from a method of the
    // service.
    virtual bool ReleaseTarget(SceneViewTargetHandle target) noexcept = 0;

    // Renders the frame's scene from desc's camera into target, over all of it. The view clears the target to
    // transparent, then draws the scene as the main view does (sky, world, entities, effects), without the view model,
    // the HUD, the client's triangle callbacks (HUD_DrawNormalTriangles, HUD_DrawTransparentTriangles) and the faces of
    // surface overrides.
    //
    // Only between the frame's scene and its main view: after the engine collected the frame's scene and before the
    // main view of the frame renders, outside any view, as in a main camera callback (see RegisterMainCameraCallback);
    // other times are SceneViewResult::kNotNow, also for a target rendered into earlier in the frame. Within the
    // window, a target is rendered into once a frame at most (SceneViewResult::kTargetRendered).
    virtual SceneViewResult RenderView(SceneViewTargetHandle target, const SceneViewDesc& desc) noexcept = 0;

    // Creates a surface override of desc's faces, which sets *surfaceOverride; *surfaceOverride is left unchanged on
    // failure. The override replaces the faces of every entity drawing the brush model while it is enabled, and an
    // enabled override may not replace a face another enabled override of the model replaces. The client creates,
    // releases, enables and disables overrides in HUD_CreateEntities for the frame's scene to show the change (see
    // above). When the map unloads, the engine releases the override: its handle then gives
    // SceneViewResult::kInvalidHandle, except to ReleaseSurfaceOverride, until it is released.
    virtual SceneViewResult CreateSurfaceOverride(const SurfaceOverrideDesc& desc, SurfaceOverrideHandle* surfaceOverride) noexcept = 0;

    // Releases a surface override; its faces show their own textures again. Returns true if the handle was of an
    // override, also one whose map is gone; false also when called back from a method of the service.
    virtual bool ReleaseSurfaceOverride(SurfaceOverrideHandle surfaceOverride) noexcept = 0;

    // Enables or disables a surface override: a disabled one leaves its faces their own textures. Enabling an override
    // whose faces another enabled override of the model replaces gives SceneViewResult::kFacesInUse.
    virtual SceneViewResult SetSurfaceOverrideEnabled(SurfaceOverrideHandle surfaceOverride, bool enabled) noexcept = 0;

    // Registers a callback the engine calls with the main camera of each frame that renders its main view, once the camera
    // is final and before the main view renders, outside any view: the time to render the scene views from it. The
    // client's V_CalcRefdef is too early for that: demo playback and chase_active move the camera after it returns.
    // Callbacks run in registration order. A callback may register and unregister callbacks; one registered during a
    // call first runs in the next frame. Returns kInvalidHookHandle for a null callback, when out of memory and when
    // called back from a method of the service. The engine unregisters the callbacks a client or plugin has not
    // unregistered when the client unloads or the plugins unload.
    virtual HookHandle RegisterMainCameraCallback(SceneViewMainCameraCallbackFn callback, void* userData) noexcept = 0;

    // Unregisters a callback. Returns true if the handle was active and removed; false also when called back from a
    // method of the service.
    virtual bool UnregisterMainCameraCallback(HookHandle handle) noexcept = 0;
};

} // namespace goldsrcext
