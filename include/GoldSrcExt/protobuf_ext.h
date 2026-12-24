#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/data_blob.h>

#include <cstdint>

namespace goldsrcext
{

// Query the local side's service through the engine factory. Either service may be absent.
inline constexpr const char* kGoldSrcClientProtobufExtInterfaceName = "GoldSrcClientExt_Protobuf_006";
inline constexpr const char* kGoldSrcServerProtobufExtInterfaceName = "GoldSrcServerExt_Protobuf_006";

using ProtobufHandle = std::uint64_t;

inline constexpr std::uint32_t kProtobufMaxMessageNameBytes = 127;

// The SNS game records a message can travel in. Registration combines them with bitwise or;
// each send and each receive names exactly one.
enum ProtobufRecordFlags : std::uint32_t
{
    // Ordered with other reliable game commands.
    kProtobufRecordReliableGame = 1u << 0,

    // Attached to the next Move or snapshot. May be lost with it or omitted for space.
    kProtobufRecordRealtimeGame = 1u << 1,

    // Independent unreliable events.
    kProtobufRecordRealtimeEvents = 1u << 2,

    kProtobufRecordAll = kProtobufRecordReliableGame | kProtobufRecordRealtimeGame | kProtobufRecordRealtimeEvents,
};

// Local policies of a client receiver, combined with bitwise or. They never select a record,
// never reach the peer and never appear in a callback. Server receivers pass none.
enum ProtobufReceiverOptions : std::uint32_t
{
    kProtobufReceiverOptionsNone = 0,

    // Keeps this type out of demos: recording omits it, and playback skips it without calling
    // validate or receive. Use it for session, private or diagnostic data.
    kProtobufReceiverExcludeFromDemo = 1u << 0,
};

// Parse and validate one serialized message without side effects. A false result rejects
// the peer's record. A validated message may still be discarded with its enclosing frame.
using ProtobufValidateFn = bool (*)(void* userData, const std::uint8_t* payload, std::uint32_t bytes) noexcept;

// player is a one-based player index on the server and zero on the client. sequence is the
// frame or event sequence, zero for reliable commands. The payload is borrowed for each call.
// A handler calling back into the engine must allow host frame aborts to unwind through it.
using ProtobufReceiveFn = void (*)(
    void*               userData,
    std::int32_t        player,
    ProtobufRecordFlags record,
    std::uint32_t       sequence,
    const std::uint8_t* payload,
    std::uint32_t       bytes);

// The phases in which a Lane 1 object may start. An accepted transfer can span the
// transition to active play. A map change ends all transfers and references.
enum ProtobufObjectPhaseFlags : std::uint32_t
{
    kProtobufObjectPhaseSignon = 1u << 0,
    kProtobufObjectPhaseActive = 1u << 1,
    kProtobufObjectPhaseAll = kProtobufObjectPhaseSignon | kProtobufObjectPhaseActive,
};

inline constexpr std::uint32_t kProtobufMaxObjectBytes = 8u * 1024u * 1024u;

enum class ProtobufObjectSendResult : std::uint32_t
{
    Queued,
    Unsupported,
    InvalidHandle,
    InvalidPlayer,
    InvalidPhase,
    TooLarge,
    Backpressure,
    Failed
};

// A sender sees Submitted, Cancelled, TimedOut or Disconnected. A receiver sees Cancelled
// or TimedOut from the sender, Failed for a rejected or invalid object or reference, and
// Disconnected. A receiver never sees Submitted, and a sender never sees Failed.
enum class ProtobufObjectStatus : std::uint32_t
{
    Submitted, // All records handed to the local transport. No remote acknowledgement.
    Cancelled,
    TimedOut,
    Disconnected, // Includes a map change.
    Failed
};

enum class ProtobufObjectDelivery : std::uint32_t
{
    Immediate,
    Referenced // Wait for AwaitObject from a separate game message.
};

// The complete decoded payload is borrowed during receive. Object IDs are scoped to
// one connection, map and direction. Only receive may unwind through the engine.
using ProtobufObjectReceiveFn = void (*)(
    void*               userData,
    std::int32_t        player,
    std::uint32_t       objectId,
    const std::uint8_t* payload,
    std::uint32_t       bytes);

using ProtobufObjectStatusFn = void (*)(
    void*                userData,
    std::int32_t         player,
    std::uint32_t        objectId,
    ProtobufObjectStatus status) noexcept;

// Main thread only. Generated types and their runtimes stay in the modules that own them.
// Each direction pairs a nonzero ID with a stable, case-sensitive protocol name. Use 1 to
// kProtobufMaxMessageNameBytes ASCII letters, digits, underscores or dots. Registration copies
// the NUL-terminated name. Both ends must agree on the schema. Give incompatible changes a new
// name and ID. Receivers are advertised to the peer. Senders stay local. In-flight commands and
// demos carry only the ID. Never reassign it, even after unregistering.
// The engine reserves client-to-server IDs 1 (Move) and 2 (cvar response), and server-to-client
// IDs 1 (cvar query) and 2 (resource list). A listen server registers each side independently.
// Each side can register one sender and one receiver per ID.
// Virtual slots and signatures under these version strings are frozen.
class IGoldSrcProtobufExt : public ::IBaseInterface
{
public:
    ~IGoldSrcProtobufExt() noexcept override = default;

    // Zero means failure. records combines ProtobufRecordFlags. maxPayloadBytes excludes the envelope.
    virtual ProtobufHandle RegisterSender(
        std::uint16_t id,
        const char*   messageName,
        std::uint32_t records,
        std::uint32_t maxPayloadBytes) noexcept = 0;

    // Same as RegisterSender, and both callbacks are required. options combines
    // ProtobufReceiverOptions. A client receiver without kProtobufReceiverExcludeFromDemo is
    // recorded in demos and replayed from them. Opting in by default keeps playback complete.
    // A server receiver passes kProtobufReceiverOptionsNone, and any other value fails.
    virtual ProtobufHandle RegisterReceiver(
        std::uint16_t           id,
        const char*             messageName,
        std::uint32_t           records,
        std::uint32_t           maxPayloadBytes,
        ProtobufReceiverOptions options,
        ProtobufValidateFn      validate,
        ProtobufReceiveFn       receive,
        void*                   userData) noexcept = 0;

    // Unregister before unloading or freeing userData. May be called from receive. Already
    // copied outbound bytes remain queued. A stale or foreign handle returns false.
    // When the client or game DLL unloads, the engine releases every registration left on that
    // side, including those of plugins. This is only a safety net and does not cover plugins
    // that unload earlier.
    virtual bool Unregister(ProtobufHandle handle) noexcept = 0;

    // Match both id and messageName for a single record on the active peer. player is zero on the
    // client and one-based on the server, as in ProtobufReceiveFn. On success, a non-null maxPayloadBytes
    // receives the advertised limit, which may be zero for an empty message. Returns false, leaving
    // *maxPayloadBytes unchanged, when the player has no SNS peer or the peer has no such receiver.
    // Choose the legacy encoding then. Send checks the local sender and the queue space separately.
    virtual bool GetPeerReceiver(
        std::int32_t        player,
        std::uint16_t       id,
        const char*         messageName,
        ProtobufRecordFlags record,
        std::uint32_t*      maxPayloadBytes) const noexcept = 0;

    // Copies a complete serialized message for an active SNS player. True means queued locally.
    // False includes unsupported transport, wrong side, invalid handle, disallowed record,
    // missing peer receiver, oversize or no room. No automatic fragmentation or fallback.
    // May abort the host frame.
    virtual bool Send(
        ProtobufHandle      sender,
        std::int32_t        player,
        ProtobufRecordFlags record,
        const std::uint8_t* payload,
        std::uint32_t       bytes) = 0;

    // HSNW V9. Register independently of the three game records, with the same ID/name
    // binding. maxObjectBytes covers the serialized, uncompressed bytes (1..kProtobufMaxObjectBytes).
    // phases combines ProtobufObjectPhaseFlags. status and userData may be null.
    // Unregister also retires pending work and suppresses callbacks to the old registration.
    virtual ProtobufHandle RegisterObjectSender(
        std::uint16_t          id,
        const char*            messageName,
        std::uint32_t          maxObjectBytes,
        std::uint32_t          phases,
        ProtobufObjectStatusFn status,
        void*                  userData) noexcept = 0;

    // Both validate and receive are required. All objects are excluded from demos.
    // Optional status reports a failed, cancelled or expired reception or reference.
    virtual ProtobufHandle RegisterObjectReceiver(
        std::uint16_t           id,
        const char*             messageName,
        std::uint32_t           maxObjectBytes,
        std::uint32_t           phases,
        ProtobufObjectDelivery  delivery,
        ProtobufValidateFn      validate,
        ProtobufObjectReceiveFn receive,
        ProtobufObjectStatusFn  status,
        void*                   userData) noexcept = 0;

    // Checks the peer's current phase and name. Only writes the optional limit on success.
    virtual bool GetPeerObjectReceiver(
        std::int32_t   player,
        std::uint16_t  id,
        const char*    messageName,
        std::uint32_t* maxObjectBytes) const noexcept = 0;

    // Copies a complete message. Only Queued writes the required nonzero object ID.
    // Backpressure is retryable. A sender status callback reports the local outcome.
    virtual ProtobufObjectSendResult SendObject(
        ProtobufHandle      sender,
        std::int32_t        player,
        const std::uint8_t* payload,
        std::uint32_t       bytes,
        std::uint32_t*      objectId) noexcept = 0;

    // Cancels a pending send owned by this sender. Already submitted data cannot be recalled.
    virtual bool CancelObject(ProtobufHandle sender, std::int32_t player, std::uint32_t objectId) noexcept = 0;

    // Bind a game reference to a Referenced receiver once. Either lane can arrive first.
    // True reserves the reference. Delivery takes place on the host thread after both arrive.
    // False includes stale, duplicate, unsupported and over-budget references.
    virtual bool AwaitObject(ProtobufHandle receiver, std::int32_t player, std::uint32_t objectId) noexcept = 0;

    // Same limits and status contract as SendObject. Borrows a sealed blob from this
    // engine's factory. Only Queued retains the bytes and writes objectId. Keep the
    // caller's reference for retries or additional players, or release it immediately.
    // Null, empty, unsealed and foreign blobs fail without queuing.
    virtual ProtobufObjectSendResult SendObjectBlob(
        ProtobufHandle    sender,
        std::int32_t      player,
        IGoldSrcDataBlob* blob,
        std::uint32_t*    objectId) noexcept = 0;
};

} // namespace goldsrcext
