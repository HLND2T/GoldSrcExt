#pragma once

#include <GoldSrcExt/base_interface.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcVideoExtInterfaceName = "GoldSrcClientExt_Video_001";

// Opaque handle identifying a video player. Zero represents an invalid or destroyed one; the engine never gives a
// handle out twice.
using VideoPlayerHandle = std::uint64_t;

inline constexpr VideoPlayerHandle kInvalidVideoPlayerHandle = 0;

// The longest path a player opens, in bytes, terminator included.
inline constexpr std::uint32_t kMaxVideoPathBytes = 4096;

// The result of a video call.
enum class VideoResult : std::uint32_t
{
    kOk = 0,

    // The engine cannot play videos: it was built without video playback, or it is shutting down.
    kNotSupported = 1,

    // A null pointer, a path that is empty or kMaxVideoPathBytes long or longer, an unknown source, a volume that is not
    // a number from 0 to 1, or a negative time.
    kInvalidArgument = 2,

    // The handle is not one of a player that exists.
    kInvalidHandle = 3,

    // The file is missing, cannot be read, or is not where its source allows (see VideoSource).
    kFileNotFound = 4,

    // The file is not a WebM video the engine decodes: VP8 or VP9 video, with or without Vorbis or Opus audio.
    kUnsupportedFormat = 5,

    // The engine plays as many videos as it can, or their pictures would take more memory than it gives videos.
    kTooManyPlayers = 6,

    kOutOfMemory = 7,

    // The video cannot seek to that time.
    kSeekUnsupported = 8,

    // The file could not be read or decoded past its start.
    kDecodeError = 9,

    // The player was stopped (see IGoldSrcVideoExt::Stop), or could not decode on: it plays no more, and only
    // GetPlaybackInfo, GetVideoSurfaceAsset and DestroyPlayer are left to do with it.
    kPlayerStopped = 10,

    // The method was called from code the engine called back while it ran a method of the service (see
    // IGoldSrcVideoExt).
    kNotNow = 11,
};

// Where the path of a player's file is looked up.
enum class VideoSource : std::uint32_t
{
    // A game path (for example "media/intro.webm"), found along the game's search paths as the engine finds its own
    // files, packs included.
    kEngineFileSystem = 0,

    // An absolute path of a file a plugin has validated as one it may read, such as a file below its own plugin
    // directory. The engine opens it only when it is a regular file below the directory the engine is installed in
    // (IGoldSrcPluginHost's install root), once links are resolved.
    kValidatedLocalFile = 1,
};

// A player to create (see IGoldSrcVideoExt::CreatePlayerFromFile).
struct VideoOpenDesc
{
    // Null-terminated, in the narrow encoding the host uses for its file APIs (as PluginLoadInfo's paths) and shorter
    // than kMaxVideoPathBytes; read only during the call.
    const char* path;
    VideoSource source;

    // Plays the video from its start again each time it ends.
    bool loop;
    // Starts playing at once; otherwise the player starts paused on its first picture.
    bool autoPlay;
    // The engine may mute every player whatever this says, such as when it was started without sound.
    bool muted;
    // From 0 to 1.
    float volume;
};

enum class VideoPlaybackState : std::uint32_t
{
    // Not open. A player a plugin holds is never idle: one that fails to open gives no handle.
    kIdle = 0,

    kPlaying = 1,
    kPaused  = 2,

    // Stopped by IGoldSrcVideoExt::Stop.
    kStopped = 3,

    // Played to its end without looping.
    kEnded = 4,

    // Could not be decoded on; VideoPlaybackInfo::lastError tells why.
    kError = 5,
};

// The state of a player (see IGoldSrcVideoExt::GetPlaybackInfo).
struct VideoPlaybackInfo
{
    VideoPlaybackState state;
    // Why the state is kError; kOk otherwise.
    VideoResult lastError;

    // The size the picture is shown at, in pixels.
    std::uint32_t width;
    std::uint32_t height;

    // In nanoseconds: the length of the video (0 when the file does not tell), and where playback is in it, on the
    // player's clock (its audio's when it has audio), which also advances between pictures and stops while paused.
    std::int64_t durationNs;
    std::int64_t currentTimeNs;

    // The video surface holds a picture of the video; until then draws sampling it show opaque black.
    bool hasPicture;
    bool hasAudio;
    bool loop;
    bool muted;
    float volume;
};

// Client-side service playing WebM videos into video surfaces a plugin's UI samples, such as a video in a menu.
//
// The engine decodes each video on a thread of its own and plays its audio on its own audio device, clocked by the
// audio. Once a frame, before the frame draws, it advances every player and uploads the picture to show to the
// player's video surface when the picture changed.
//
// A player's video surface is an asset the engine creates on the render session (see IGoldSrcRenderSessionExt) for the
// player, and recreates with the session, keeping the player's state and showing its current picture again, so a
// plugin reads its id every frame (GetVideoSurfaceAsset). On HLND2T it is an AssetType::VideoSurface of the render
// bridge, which UI draws sample as a texture of opaque texels.
//
// Players a plugin has not destroyed when it unloads are destroyed by the engine after the plugin's Unload. The
// methods are called on the main thread.
//
// While a method of the service runs, or while the engine uploads the players' pictures, it may call back into a
// plugin, such as a console hook its logging runs. That code must not call the service: such a call does nothing and
// gives VideoResult::kNotNow, false from DestroyPlayer, or zero from GetVideoSurfaceAsset.
//
// Provided natively by compatible engines (e.g. HLND2T) via CreateInterface(), also when they play no videos, which
// then fail to open with VideoResult::kNotSupported.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - All methods are noexcept and do not abort the frame (see Host Frame Aborts in README.md).
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcVideoExt : public ::IBaseInterface
{
public:
    ~IGoldSrcVideoExt() noexcept override = default;

    // Opens the file desc names and creates a player of it, which sets *player; *player is left unchanged on failure.
    // Opening reads the file's headers, and the whole file for VideoSource::kEngineFileSystem.
    virtual VideoResult CreatePlayerFromFile(const VideoOpenDesc& desc, VideoPlayerHandle* player) noexcept = 0;

    // Stops and destroys a player and releases its video surface. Returns true if the handle was of a player, false
    // also when called back from a method of the service.
    virtual bool DestroyPlayer(VideoPlayerHandle player) noexcept = 0;

    // Plays from the time shown, or from the start once the video ended.
    virtual VideoResult Play(VideoPlayerHandle player) noexcept = 0;

    // Keeps showing the current picture.
    virtual VideoResult Pause(VideoPlayerHandle player) noexcept = 0;

    // Stops decoding for good and closes the file: the video surface keeps the last picture until the render session
    // is recreated, which shows it black, and every later control of the player (Play, Pause, Stop, Seek, SetLooping,
    // SetVolume, SetMuted) fails with VideoResult::kPlayerStopped. Pause and Seek to 0 instead to play the video again
    // later.
    virtual VideoResult Stop(VideoPlayerHandle player) noexcept = 0;

    // Goes to timeNs nanoseconds from the start, keeping the player playing or paused (an ended player pauses there).
    // The engine seeks only to the start (0) so far: other times are VideoResult::kSeekUnsupported.
    virtual VideoResult Seek(VideoPlayerHandle player, std::int64_t timeNs) noexcept = 0;

    virtual VideoResult SetLooping(VideoPlayerHandle player, bool loop) noexcept = 0;

    // volume is from 0 to 1.
    virtual VideoResult SetVolume(VideoPlayerHandle player, float volume) noexcept = 0;

    // The engine may keep the player muted regardless (see VideoOpenDesc::muted); GetPlaybackInfo reports whether it
    // is.
    virtual VideoResult SetMuted(VideoPlayerHandle player, bool muted) noexcept = 0;

    // Fills *info with the player's state; *info is left unchanged on failure.
    virtual VideoResult GetPlaybackInfo(VideoPlayerHandle player, VideoPlaybackInfo* info) const noexcept = 0;

    // The video surface showing the player's pictures, for the plugin's UI draws to sample. On HLND2T it is the asset
    // id of an AssetType::VideoSurface on the render bridge of IGoldSrcRenderSessionExt. Zero without a render
    // session, before the engine created it (on the frame after the player), for an invalid handle and when called
    // back from a method of the service. The surface
    // belongs to the player: a plugin never releases it.
    virtual std::uint64_t GetVideoSurfaceAsset(VideoPlayerHandle player) const noexcept = 0;
};

} // namespace goldsrcext
