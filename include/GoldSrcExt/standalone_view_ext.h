#pragma once

#include <GoldSrcExt/base_interface.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcStandaloneViewExtInterfaceName = "GoldSrcClientExt_StandaloneView_005";

// Opaque handle identifying a standalone view. Zero represents an invalid or destroyed one.
using StandaloneViewHandle = std::uint64_t;

inline constexpr StandaloneViewHandle kInvalidStandaloneViewHandle = 0;

// Opaque handle identifying a studio model the engine has loaded for standalone views. Zero represents none.
using StandaloneStudioModelHandle = std::uint64_t;

inline constexpr StandaloneStudioModelHandle kInvalidStandaloneStudioModelHandle = 0;

// The camera of a standalone view for one frame, in world units and degrees, as the engine's refdef has them.
struct StandaloneViewCamera
{
    float origin[3];
    // Pitch, yaw and roll.
    float angles[3];
    // Horizontal field of view; the vertical one follows from the view's aspect ratio.
    float fovX;
    // 0 < nearDistance < farDistance.
    float nearDistance;
    float farDistance;
    // The view's own clock in seconds, by which the view's models are animated instead of by the client's clock.
    // Animation advances by the difference to the time of the view's previous frame.
    double time;
};

// The lighting a studio model is drawn with instead of the world's, as the engine's alight_t has it.
struct StandaloneStudioLighting
{
    // Clipped at 128.
    std::int32_t ambientLight;
    // Clipped at 192 - ambientLight.
    std::int32_t shadeLight;
    // 0..1 per channel.
    float color[3];
    // The direction the light travels in, in world coordinates; normalized before use.
    float direction[3];
};

// A studio model a standalone view draws: the entity the engine builds from these values and draws. The engine owns
// that entity, its state, its animation from frame to frame and the player information the client's studio code reads
// (and a legacy studio renderer writes back), so a draw never touches a real entity or player.
struct StandaloneStudioModelDraw
{
    StandaloneStudioModelHandle model;
    float                       origin[3];
    // Pitch, yaw and roll.
    float angles[3];
    // The sequence played, at frame when the view's clock (see StandaloneViewCamera::time) was animTime, advancing
    // at frameRate since.
    std::int32_t sequence;
    float        frame;
    float        frameRate;
    double       animTime;
    std::uint8_t controller[4];
    std::uint8_t blending[2];
    std::int32_t body;
    std::int32_t skin;
    // True draws a player as the client draws its players, as the local player with the values below; false draws an
    // ordinary model.
    bool player;
    // Players only: the movement sequence the legs play (0 for none), and the remap colors (hues, 0..255).
    std::int32_t             gaitSequence;
    std::int32_t             topColor;
    std::int32_t             bottomColor;
    StandaloneStudioLighting lighting;
};

// Draws into the standalone view being rendered. Passed to StandaloneViewDrawFn and valid only until it returns.
class IGoldSrcStandaloneViewDraw
{
public:
    // Draws a studio model with STUDIO_RENDER only: no events fire and no real entity gets attachments, and the
    // client's shadows and team models (Counter-Strike's cl_shadows and cl_minmodels) are off, so a player is drawn
    // with the given model. The engine draws it through the Studio V2 interface it negotiated with the client, or its
    // own for a client without a studio interface; a client that exports only the legacy studio interface, or a draw
    // that Studio V2 declines, is drawn through the client's StudioDrawPlayer or StudioDrawModel. The animation of a
    // draw carries over to the draw of the same order among the view's draws in the next frame while it draws the same
    // model, so draw a view's models in the same order every frame. Returns false when nothing was drawn: an invalid
    // model handle, or the client hid or declined the model.
    virtual bool DrawStudioModel(const StandaloneStudioModelDraw& draw) noexcept = 0;

protected:
    ~IGoldSrcStandaloneViewDraw() = default;
};

// Fills the camera of a view for this frame. Returning false skips the view this frame, which leaves its target
// transparent. `userData` is the opaque pointer supplied when the view was created.
using StandaloneViewSetupFn = bool (*)(void* userData, StandaloneViewCamera* camera) noexcept;

// Draws the content of a view for this frame through `draw`.
using StandaloneViewDrawFn = void (*)(void* userData, IGoldSrcStandaloneViewDraw* draw) noexcept;

// The pipeline a standalone view renders with, as the engine's r_pipeline selects one for its own views. Legacy draws
// models with the lighting of each draw (StandaloneStudioModelDraw::lighting); ForwardPlus and PathTracing draw them in
// the scene's physical light, which a standalone view has none of yet, so models drawn with those pipelines are black.
enum class StandaloneRenderPipeline : std::uint32_t
{
    kLegacy      = 0,
    kForwardPlus = 1,
    // Path traced, with the mode of StandaloneViewQualityTier::pathTracingMode. The view is opaque (its tiers declare
    // StandaloneTargetAlpha::kOpaque): where the camera sees no model it sees the view's background color
    // (StandaloneViewCreateInfo::backgroundColor).
    kPathTracing = 2,
};

// How a PathTracing view turns the one sample it traces per pixel and frame into its image, as the engine's r_pt_mode
// selects it for its own views.
enum class StandalonePathTracingMode : std::uint32_t
{
    // Accumulates while the camera, the models and the background color keep still; restarts when any of them changes.
    kReference = 0,
    // The noisy samples of each frame.
    kRealtimeRaw = 1,
    // Each frame's samples denoised with the history of the previous frames; the only mode that reconstructs.
    kRealtimeDenoised = 2,
};

// What a view reconstructs its image with, as the engine's r_sr and r_rr select it for its own views. The renderer
// chooses the provider of super resolution.
enum class StandaloneReconstruction : std::uint32_t
{
    kNone = 0,
    // ForwardPlus, or PathTracing in kRealtimeDenoised: renders at a smaller size and upscales to the view's.
    kSuperResolution = 1,
    // PathTracing in kRealtimeDenoised only: reconstructs the denoised image in place of the denoiser.
    kRayReconstruction = 2,
};

// The quality of a view's reconstruction. kNative reconstructs at the view's size; the others render at a smaller one.
enum class StandaloneReconstructionQuality : std::uint32_t
{
    kNative      = 0,
    kQuality     = 1,
    kBalanced    = 2,
    kPerformance = 3,
};

// What a view's target holds where the view shows no model.
enum class StandaloneTargetAlpha : std::uint32_t
{
    // Transparent: the target's alpha is the view's coverage. Legacy and ForwardPlus.
    kCoverage = 0,
    // Opaque: the view's background color (StandaloneViewCreateInfo::backgroundColor). ForwardPlus and PathTracing.
    kOpaque = 1,
};

// One way a view may render: its pipeline, path tracing mode, reconstruction and what its target holds where it shows
// no model. Each field a tier's pipeline and reconstruction do not use is zero (its first value): pathTracingMode for
// Legacy and ForwardPlus, and reconstructionQuality without a reconstruction. targetAlpha is kCoverage for Legacy and
// kOpaque for PathTracing. A ForwardPlus tier may be either: the renderer keeps the coverage of super resolution with
// fewer providers than it upscales with, so a caller can list a kCoverage tier and then a kOpaque one of the same
// quality.
struct StandaloneViewQualityTier
{
    StandaloneRenderPipeline        pipeline;
    StandalonePathTracingMode       pathTracingMode;
    StandaloneReconstruction        reconstruction;
    StandaloneReconstructionQuality reconstructionQuality;
    StandaloneTargetAlpha           targetAlpha;
};

// The largest number of quality tiers a view may have.
inline constexpr std::uint32_t kMaxStandaloneViewQualityTiers = 8;

// A view to create (see IGoldSrcStandaloneViewExt::CreateView).
struct StandaloneViewCreateInfo
{
    // Each of width and height is 1 to the renderer's largest texture size.
    std::uint32_t width;
    std::uint32_t height;

    // The ways the view may render, from the most preferred to the least: 1 to kMaxStandaloneViewQualityTiers tiers,
    // which CreateView copies. The view renders with the first tier the renderer can render at the view's size (see
    // GetViewQualityTier), and not at all when it can render none, leaving its target transparent. A Legacy tier, which
    // every renderer that draws can render, is a fallback that always holds; a renderer that draws nothing (HLND2T's
    // Dummy backend) can render no tier.
    const StandaloneViewQualityTier* tiers;
    std::uint32_t                    tierCount;

    // The scene-linear radiance a view rendering with a StandaloneTargetAlpha::kOpaque tier shows where it shows no
    // model: what the camera of a PathTracing view sees there, directly or only through mirrors and glass, and what a
    // ForwardPlus view starts with. It lights nothing, and the view's exposure and tone mapping apply to it, so its
    // displayed color is not exactly this one. Every tier requires it to be finite and not negative; kCoverage tiers
    // ignore it and leave the target transparent there. SetViewBackgroundColor changes it.
    float backgroundColor[3]{};

    StandaloneViewSetupFn setup;
    StandaloneViewDrawFn  draw;
    // The opaque pointer passed to setup and draw.
    void* userData;
};

// Client-side service rendering views of a plugin's own models into render targets its UI then samples, such as a
// player model preview in a menu. It works with or without a map loaded.
//
// Every frame, before the main view and any UI, the engine renders each view into its target in creation order: it
// asks setup for the camera, clears the target to transparent and calls draw. The callbacks run on the main thread
// inside the frame, which cannot abort there; they may not create or destroy views, nor load models.
//
// The engine's work for the service runs a plugin's console hook when it logs: DestroyView, LoadStudioModel and
// LoadPlayerModel, and outside the callbacks, the creating and releasing of the views' targets and scenes and the
// queries of what the renderer can render at a view's size, before a frame and when a render session ends. Code run
// from that work must not call the service: such a call is refused (kInvalidStandaloneViewHandle,
// kInvalidStandaloneStudioModelHandle, false or zero) and changes nothing.
//
// A view's target is a render target the engine creates on the render session (see IGoldSrcRenderSessionExt) at the
// view's size, and recreates with the session, so a plugin reads its id every frame (GetViewRenderTarget). Its
// content is premultiplied, with coverage in alpha; a view rendering with a StandaloneTargetAlpha::kOpaque tier
// covers all of it.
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
class IGoldSrcStandaloneViewExt : public ::IBaseInterface
{
public:
    ~IGoldSrcStandaloneViewExt() noexcept override = default;

    // Creates a view of info's size, rendered every frame through its setup and draw with the first of info's quality
    // tiers the renderer can render (see GetViewQualityTier). Returns kInvalidStandaloneViewHandle for an invalid size,
    // tier list, background color or callback, from inside a view's callbacks, and from the engine's work for the
    // service (see above). A tier list is invalid when it is empty or longer than kMaxStandaloneViewQualityTiers, or a
    // tier has a value outside its enum, a field its pipeline and reconstruction do not use that is not zero, or a
    // reconstruction its pipeline and mode do not have.
    virtual StandaloneViewHandle CreateView(const StandaloneViewCreateInfo& info) noexcept = 0;

    // Destroys a view and releases its target. Returns true if the handle was active and the view destroyed; false
    // from inside a view's callbacks and from the engine's work for the service (see above).
    virtual bool DestroyView(StandaloneViewHandle view) noexcept = 0;

    // Changes the size of a view; its target is recreated at that size from the next frame, and its quality tier is
    // resolved again at that size. Returns false for an invalid handle or size.
    virtual bool ResizeView(StandaloneViewHandle view, std::uint32_t width, std::uint32_t height) noexcept = 0;

    // Changes the background color a view renders with (see StandaloneViewCreateInfo::backgroundColor). Returns false
    // for an invalid handle or pointer, or a color that is not finite or is negative.
    virtual bool SetViewBackgroundColor(StandaloneViewHandle view, const float color[3]) noexcept = 0;

    // The render target the view renders into, for the plugin's UI draws to sample. On HLND2T it is the asset id of
    // an AssetType::RenderTarget on the render bridge of IGoldSrcRenderSessionExt. Zero without a render session and
    // for an invalid handle. The target belongs to the view: a plugin never releases it.
    virtual std::uint64_t GetViewRenderTarget(StandaloneViewHandle view) const noexcept = 0;

    // Sets *tierIndex to the index, in the view's tier list, of the quality tier the view renders with: the first the
    // renderer can render at the view's size. The engine resolves it when the view first renders in a render session,
    // and again after ResizeView. Returns false, leaving *tierIndex unchanged, when:
    // - the handle or the pointer is invalid;
    // - the tier is not resolved yet;
    // - the view is not rendered because the renderer can render none of its tiers.
    virtual bool GetViewQualityTier(StandaloneViewHandle view, std::uint32_t* tierIndex) const noexcept = 0;

    // Loads and validates a studio model by its game path (for example "models/player/gordon/gordon.mdl") for views
    // to draw. Load a model when it changes: loading reads the file. Returns kInvalidStandaloneStudioModelHandle when
    // the model is missing or invalid, from inside a view's callbacks, and from the engine's work for the service (see
    // above). Handles stay valid while the engine runs.
    virtual StandaloneStudioModelHandle LoadStudioModel(const char* path) noexcept = 0;

    // Loads the model the client draws for a player model name (the "model" user info, for example "gordon") as
    // LoadStudioModel does.
    virtual StandaloneStudioModelHandle LoadPlayerModel(const char* name) noexcept = 0;
};

} // namespace goldsrcext
