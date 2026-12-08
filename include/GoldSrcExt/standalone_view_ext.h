#pragma once

#include <GoldSrcExt/base_interface.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcStandaloneViewExtInterfaceName = "GoldSrcClientExt_StandaloneView_003";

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
    // Path traced with the renderer's reference path tracer, accumulating while the camera and the models keep still.
    // The view is opaque: where the camera sees no model it sees StandaloneViewCreateInfo::backgroundColor.
    kPathTracing = 2,
};

// What a view renders with when the renderer cannot render the pipeline it asks for.
enum class StandalonePipelineFallback : std::uint32_t
{
    // The view is not rendered: its target stays transparent.
    kNone = 0,

    // The view renders with the Legacy pipeline, which every renderer has.
    kLegacy = 1,
};

// A view to create (see IGoldSrcStandaloneViewExt::CreateView).
struct StandaloneViewCreateInfo
{
    // Each of width and height is 1 to the renderer's largest texture size.
    std::uint32_t width;
    std::uint32_t height;

    StandaloneRenderPipeline   pipeline;
    StandalonePipelineFallback fallback;

    // The scene-linear radiance the camera of a PathTracing view sees where it sees no model, directly or only through
    // mirrors and glass. It lights nothing, and the view's exposure and tone mapping apply to it, so its displayed
    // color is not exactly this one. Every pipeline requires it to be finite and not negative; the other pipelines
    // ignore it and leave the target transparent there.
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
// inside the frame, which cannot abort there; they may not create or destroy views.
//
// A view's target is a render target the engine creates on the render session (see IGoldSrcRenderSessionExt) at the
// view's size, and recreates with the session, so a plugin reads its id every frame (GetViewRenderTarget). Its
// content is premultiplied, with coverage in alpha; a PathTracing view covers all of it.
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

    // Creates a view of info's size, rendered every frame with info's pipeline through its setup and draw, or with
    // its fallback (see GetViewPipeline). Returns kInvalidStandaloneViewHandle for an invalid size, pipeline, fallback,
    // background color or callback, and from inside a view's callbacks.
    virtual StandaloneViewHandle CreateView(const StandaloneViewCreateInfo& info) noexcept = 0;

    // Destroys a view and releases its target. Returns true if the handle was active and the view destroyed; false
    // from inside a view's callbacks.
    virtual bool DestroyView(StandaloneViewHandle view) noexcept = 0;

    // Changes the size of a view; its target is recreated at that size from the next frame. Returns false for an
    // invalid handle or size.
    virtual bool ResizeView(StandaloneViewHandle view, std::uint32_t width, std::uint32_t height) noexcept = 0;

    // The render target the view renders into, for the plugin's UI draws to sample. On HLND2T it is the asset id of
    // an AssetType::RenderTarget on the render bridge of IGoldSrcRenderSessionExt. Zero without a render session and
    // for an invalid handle. The target belongs to the view: a plugin never releases it.
    virtual std::uint64_t GetViewRenderTarget(StandaloneViewHandle view) const noexcept = 0;

    // Sets *pipeline to the pipeline the view renders with: the one it asked for when the renderer can render it, the
    // Legacy pipeline when it cannot and the view falls back to it. The engine resolves it once per render session,
    // when the view first renders. Returns false, leaving *pipeline unchanged, when:
    // - the handle or the pointer is invalid;
    // - the pipeline is not resolved yet;
    // - the view is not rendered for want of its pipeline.
    virtual bool GetViewPipeline(StandaloneViewHandle view, StandaloneRenderPipeline* pipeline) const noexcept = 0;

    // Loads and validates a studio model by its game path (for example "models/player/gordon/gordon.mdl") for views
    // to draw. Load a model when it changes, not from a view's callbacks: loading reads the file. Returns
    // kInvalidStandaloneStudioModelHandle when the model is missing or invalid. Handles stay valid while the engine
    // runs.
    virtual StandaloneStudioModelHandle LoadStudioModel(const char* path) noexcept = 0;

    // Loads the model the client draws for a player model name (the "model" user info, for example "gordon") as
    // LoadStudioModel does.
    virtual StandaloneStudioModelHandle LoadPlayerModel(const char* name) noexcept = 0;
};

} // namespace goldsrcext
