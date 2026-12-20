#pragma once

#include <GoldSrcExt/base_interface.h>

#include <cstdint>

namespace goldsrcext
{

// Query the local side's service through the engine factory. Either service may be absent.
inline constexpr const char* kGoldSrcClientProtobufExtInterfaceName = "GoldSrcClientExt_Protobuf_002";
inline constexpr const char* kGoldSrcServerProtobufExtInterfaceName = "GoldSrcServerExt_Protobuf_002";

using ProtobufHandle = std::uint64_t;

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

    // Client RegisterReceiver only. Combine with at least one record to exclude this
    // type from demo recording and playback, including its validation callback.
    kProtobufRecordNoDemoRecording = 1u << 3,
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
// Both ends agree on the schema and nonzero ID per direction before use. Registration is local,
// without peer discovery. Unknown optional messages are skipped by supporting receivers.
// The engine reserves client-to-server ID 1 for Move. A listen server registers each side
// independently. Each side can register one sender and one receiver per ID.
// Virtual slots and signatures under these version strings are frozen.
class IGoldSrcProtobufExt : public ::IBaseInterface
{
public:
    ~IGoldSrcProtobufExt() noexcept override = default;

    // Zero means failure. records combines ProtobufRecordFlags. maxPayloadBytes excludes the envelope.
    // Both callbacks are required. Client receivers allow demo recording and playback by default.
    virtual ProtobufHandle RegisterSender(std::uint16_t id, std::uint32_t records, std::uint32_t maxPayloadBytes) noexcept = 0;
    virtual ProtobufHandle RegisterReceiver(
        std::uint16_t      id,
        std::uint32_t      records,
        std::uint32_t      maxPayloadBytes,
        ProtobufValidateFn validate,
        ProtobufReceiveFn  receive,
        void*              userData) noexcept = 0;

    // Unregister before unloading or freeing userData. May be called from receive. Already
    // copied outbound bytes remain queued. A stale or foreign handle returns false.
    // When the client or game DLL unloads, the engine releases every registration left on that
    // side, including those of plugins. This is only a safety net and does not cover plugins
    // that unload earlier.
    virtual bool Unregister(ProtobufHandle handle) noexcept = 0;

    // Copies a complete serialized message for an active SNS player. True means queued locally.
    // False includes unsupported transport, wrong side, invalid handle, disallowed record,
    // oversize or no room. No automatic fragmentation or fallback. May abort the host frame.
    virtual bool Send(
        ProtobufHandle      sender,
        std::int32_t        player,
        ProtobufRecordFlags record,
        const std::uint8_t* payload,
        std::uint32_t       bytes) = 0;
};

} // namespace goldsrcext
