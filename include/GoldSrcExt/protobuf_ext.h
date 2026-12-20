#pragma once

#include <GoldSrcExt/base_interface.h>

#include <cstdint>

namespace goldsrcext
{

// Query the local side's service through the engine factory. Either service may be absent.
inline constexpr const char* kGoldSrcClientProtobufExtInterfaceName = "GoldSrcClientExt_Protobuf_004";
inline constexpr const char* kGoldSrcServerProtobufExtInterfaceName = "GoldSrcServerExt_Protobuf_004";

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

// Main thread only. Generated types and their runtimes stay in the modules that own them.
// Each direction pairs a nonzero ID with a stable, case-sensitive protocol name. Use 1 to
// kProtobufMaxMessageNameBytes ASCII letters, digits, underscores or dots. Registration copies
// the NUL-terminated name. Both ends must agree on the schema. Give incompatible changes a new
// name and ID. Receivers are advertised to the peer. Senders stay local. In-flight commands and
// demos carry only the ID. Never reassign it, even after unregistering.
// The engine reserves client-to-server IDs 1 (Move) and 2 (cvar response), and server-to-client
// ID 1 (cvar query). A listen server registers each side independently. Each side can register
// one sender and one receiver per ID.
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
};

} // namespace goldsrcext
