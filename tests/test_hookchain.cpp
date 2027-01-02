#include <GoldSrcExt/base_ui_ext.h>
#include <GoldSrcExt/client_dll_ext.h>
#include <GoldSrcExt/client_engine_factory.h>
#include <GoldSrcExt/client_vgui_ext.h>
#include <GoldSrcExt/command_ext.h>
#include <GoldSrcExt/data_blob.h>
#include <GoldSrcExt/download_ext.h>
#include <GoldSrcExt/entity_op_ext.h>
#include <GoldSrcExt/game_console_ext.h>
#include <GoldSrcExt/game_dll_proxy_host.h>
#include <GoldSrcExt/game_ui_ext.h>
#include <GoldSrcExt/hook_chain_host.h>
#include <GoldSrcExt/input_capture_ext.h>
#include <GoldSrcExt/native_game_ui_ext.h>
#include <GoldSrcExt/native_hud_ext.h>
#include <GoldSrcExt/options_dialog_ext.h>
#include <GoldSrcExt/plugin.h>
#include <GoldSrcExt/protobuf_ext.h>
#include <GoldSrcExt/render_session_ext.h>
#include <GoldSrcExt/scene_view_ext.h>
#include <GoldSrcExt/server_engine_factory.h>
#include <GoldSrcExt/server_physics_ext.h>
#include <GoldSrcExt/standalone_view_ext.h>
#include <GoldSrcExt/svencoop/server/angelscript_ext.h>
#include <GoldSrcExt/svencoop/server/angelscript_module_ext.h>
#include <GoldSrcExt/svencoop/server/entity_hooks_ext.h>
#include <GoldSrcExt/svencoop/server/entity_op_ext.h>
#include <GoldSrcExt/svencoop/server/playermove_ext.h>
#include <GoldSrcExt/user_message_ext.h>
#include <GoldSrcExt/vgui_menu_ext.h>
#include <GoldSrcExt/video_ext.h>
#include <GoldSrcExt/voice_tweak_ext.h>

#include <cstddef>
#include <iostream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#define CHECK(condition)                                         \
    do                                                           \
    {                                                            \
        if (!(condition))                                        \
        {                                                        \
            std::cerr << "FAILED line " << __LINE__ << ": "      \
                      << #condition << "\n";                     \
            return 1;                                            \
        }                                                        \
    } while (0)

namespace
{

using goldsrcext::CHookChainHost;
using goldsrcext::CommandSource;
using goldsrcext::GoldSrcOpaqueClient;
using goldsrcext::HookHandle;
using goldsrcext::IGameDllProxyHost;
using goldsrcext::IGoldSrcDownloadExt;
using goldsrcext::IHookChain;
using goldsrcext::kAltitudeHigh;
using goldsrcext::kAltitudeHighest;
using goldsrcext::kAltitudeLow;
using goldsrcext::kAltitudeLowest;
using goldsrcext::kAltitudeNormal;
using goldsrcext::kInvalidHookHandle;

int g_voidOriginalCalls = 0;

void VoidOriginal()
{
    ++g_voidOriginalCalls;
}

int AddOriginal(int a, int b)
{
    return a + b;
}

// Adds the int its context points to.
int AddWithContextOriginal(void* context, int a, int b)
{
    return a + b + *static_cast<int*>(context);
}

// Dispatches the host once more with its own context before forwarding, as a hook that dispatches another message.
struct NestedContextDispatch
{
    CHookChainHost<int, int, int>* host        = nullptr;
    int*                           context     = nullptr;
    int                            innerResult = 0;
    bool                           dispatched  = false;
};

int DispatchNestedThenForward(IHookChain<int, int, int>* chain, void* userData, int a, int b)
{
    auto* nested = static_cast<NestedContextDispatch*>(userData);
    if (!nested->dispatched)
    {
        nested->dispatched  = true;
        nested->innerResult = nested->host->InvokeWithOriginalContext(&AddWithContextOriginal, nested->context, 1, 1);
    }
    return chain->CallNext(a, b);
}

struct TraceContext
{
    std::vector<std::string>* log  = nullptr;
    const char*               name = nullptr;
};

void TraceVoidCallback(IHookChain<void>* chain, void* userData)
{
    auto* ctx = static_cast<TraceContext*>(userData);
    ctx->log->push_back(std::string(ctx->name) + ":pre");
    chain->CallNext();
    ctx->log->push_back(std::string(ctx->name) + ":post");
}

void SuppressVoidCallback(IHookChain<void>* /*chain*/, void* userData)
{
    auto* ctx = static_cast<TraceContext*>(userData);
    ctx->log->push_back(std::string(ctx->name) + ":suppress");
}

int MultiplyResultCallback(IHookChain<int, int, int>* chain, void* userData, int a, int b)
{
    const int factor = *static_cast<const int*>(userData);
    return chain->CallNext(a + 1, b) * factor;
}

int CallOriginalTwiceCallback(IHookChain<int, int, int>* chain, void* userData, int a, int b)
{
    auto* log = static_cast<std::vector<std::string>*>(userData);
    log->push_back("call_original_twice");
    const int first  = chain->CallOriginal(a, b);
    const int second = chain->CallOriginal(a * 10, b * 10);
    return first + second;
}

int CallNextTwiceCallback(IHookChain<int, int, int>* chain, void* userData, int a, int b)
{
    auto* log = static_cast<std::vector<std::string>*>(userData);
    log->push_back("call_next_twice");
    return chain->CallNext(a, b) + chain->CallNext(a + 1, b + 1);
}

int RecordAndForwardIntCallback(IHookChain<int, int, int>* chain, void* userData, int a, int b)
{
    auto* log = static_cast<std::vector<std::string>*>(userData);
    log->push_back("inner");
    return chain->CallNext(a, b);
}

struct MutationContext
{
    CHookChainHost<void>*     host          = nullptr;
    std::vector<std::string>* log           = nullptr;
    HookHandle                selfHandle    = kInvalidHookHandle;
    HookHandle                targetHandle  = kInvalidHookHandle;
    HookHandle                addedHandle   = kInvalidHookHandle;
    bool                      removeAdded   = false;
    bool                      triggerNested = false;
    int                       nestedBudget  = 0;
};

void DeferredCallback(IHookChain<void>* chain, void* userData)
{
    auto* log = static_cast<std::vector<std::string>*>(userData);
    log->push_back("deferred");
    chain->CallNext();
}

void UnregisterSelfAndForward(IHookChain<void>* chain, void* userData)
{
    auto* ctx = static_cast<MutationContext*>(userData);
    ctx->log->push_back("self_unreg");
    ctx->host->Unregister(ctx->selfHandle);
    chain->CallNext();
}

void UnregisterTargetAndForward(IHookChain<void>* chain, void* userData)
{
    auto* ctx = static_cast<MutationContext*>(userData);
    ctx->log->push_back("unreg_target");
    ctx->host->Unregister(ctx->targetHandle);
    chain->CallNext();
}

void RegisterDuringDispatch(IHookChain<void>* chain, void* userData)
{
    auto* ctx = static_cast<MutationContext*>(userData);
    ctx->log->push_back("reg_during");
    ctx->addedHandle = ctx->host->Register(&DeferredCallback, ctx->log, kAltitudeHighest);
    if (ctx->removeAdded)
        ctx->host->Unregister(ctx->addedHandle);
    chain->CallNext();
}

void NestedReentrantCallback(IHookChain<void>* chain, void* userData)
{
    auto* ctx = static_cast<MutationContext*>(userData);
    ctx->log->push_back("reentrant_enter");
    if (ctx->nestedBudget > 0)
    {
        --ctx->nestedBudget;
        ctx->host->Invoke();
    }
    chain->CallNext();
    ctx->log->push_back("reentrant_exit");
}

void ClearDuringDispatch(IHookChain<void>* chain, void* userData)
{
    auto* ctx = static_cast<MutationContext*>(userData);
    ctx->log->push_back("clear");
    ctx->host->Clear();
    chain->CallNext();
}

class CMockDownloadExt final : public IGoldSrcDownloadExt
{
public:
    explicit CMockDownloadExt(CHookChainHost<void>::OriginalFn original) noexcept :
        m_host(original)
    {
    }

    HookHandle RegisterBeginFileDownloadHook(
        goldsrcext::HookCallbackFn<void> callback,
        void*                            userData,
        std::int32_t                     altitude) noexcept override
    {
        return m_host.Register(callback, userData, altitude);
    }

    bool UnregisterBeginFileDownloadHook(HookHandle handle) noexcept override
    {
        return m_host.Unregister(handle);
    }

    CommandSource GetCommandSource() const noexcept override
    {
        return m_source;
    }

    GoldSrcOpaqueClient* GetHostClient() const noexcept override
    {
        return m_client;
    }

    edict_s* GetServerPlayerEdict() const noexcept override
    {
        return m_player;
    }

    void DropClient(GoldSrcOpaqueClient* client, bool crash, const char* reason) noexcept override
    {
        m_lastDroppedClient = client;
        m_lastDropCrash     = crash;
        m_lastDropReason    = reason ? reason : "";
        ++m_dropCount;
    }

    void Trigger() noexcept
    {
        m_host.Invoke();
    }

    CommandSource        m_source            = CommandSource::kClient;
    GoldSrcOpaqueClient* m_client            = nullptr;
    edict_s*             m_player            = nullptr;
    GoldSrcOpaqueClient* m_lastDroppedClient = nullptr;
    bool                 m_lastDropCrash     = false;
    std::string          m_lastDropReason;
    int                  m_dropCount = 0;

private:
    CHookChainHost<void> m_host;
};

int TestEmptyAndNullOriginal()
{
    g_voidOriginalCalls = 0;
    CHookChainHost<void> voidHost(&VoidOriginal);
    CHECK(voidHost.Empty());
    CHECK(voidHost.ActiveCount() == 0);
    voidHost.Invoke();
    CHECK(g_voidOriginalCalls == 1);

    CHookChainHost<void> nullVoidHost;
    nullVoidHost.Invoke();
    CHECK(g_voidOriginalCalls == 1);

    CHookChainHost<int, int, int> intHost(&AddOriginal);
    CHECK(intHost.Invoke(3, 4) == 7);

    CHookChainHost<int, int, int> nullIntHost;
    CHECK(nullIntHost.Invoke(3, 4) == 0);

    CHECK(voidHost.Register(nullptr, nullptr) == kInvalidHookHandle);
    CHECK(!voidHost.Unregister(kInvalidHookHandle));
    CHECK(!voidHost.Unregister(99999));

    return 0;
}

int TestAltitudeAndFifoOrder()
{
    g_voidOriginalCalls = 0;
    CHookChainHost<void>     host(&VoidOriginal);
    std::vector<std::string> log;

    TraceContext cLow{&log, "low"};
    TraceContext cNorm1{&log, "norm1"};
    TraceContext cNorm2{&log, "norm2"};
    TraceContext cHigh{&log, "high"};
    TraceContext cCustom{&log, "custom250"};
    TraceContext cHighest{&log, "highest"};
    TraceContext cLowest{&log, "lowest"};

    const HookHandle hNorm1   = host.Register(&TraceVoidCallback, &cNorm1, kAltitudeNormal);
    const HookHandle hLow     = host.Register(&TraceVoidCallback, &cLow, kAltitudeLow);
    const HookHandle hHigh    = host.Register(&TraceVoidCallback, &cHigh, kAltitudeHigh);
    const HookHandle hNorm2   = host.Register(&TraceVoidCallback, &cNorm2, kAltitudeNormal);
    const HookHandle hCustom  = host.Register(&TraceVoidCallback, &cCustom, 250);
    const HookHandle hLowest  = host.Register(&TraceVoidCallback, &cLowest, kAltitudeLowest);
    const HookHandle hHighest = host.Register(&TraceVoidCallback, &cHighest, kAltitudeHighest);

    CHECK(host.ActiveCount() == 7);
    host.Invoke();
    CHECK(g_voidOriginalCalls == 1);

    const std::vector<std::string> expected = {
        "highest:pre",
        "high:pre",
        "custom250:pre",
        "norm1:pre",
        "norm2:pre",
        "low:pre",
        "lowest:pre",
        "lowest:post",
        "low:post",
        "norm2:post",
        "norm1:post",
        "custom250:post",
        "high:post",
        "highest:post",
    };
    CHECK(log == expected);

    CHECK(host.Unregister(hNorm1));
    CHECK(!host.Unregister(hNorm1));
    CHECK(host.Unregister(hLow));
    CHECK(host.Unregister(hHigh));
    CHECK(host.Unregister(hNorm2));
    CHECK(host.Unregister(hCustom));
    CHECK(host.Unregister(hLowest));
    CHECK(host.Unregister(hHighest));
    CHECK(host.Empty());

    return 0;
}

int TestSuppressionAndReturnValueTransformation()
{
    g_voidOriginalCalls = 0;
    CHookChainHost<void>     voidHost(&VoidOriginal);
    std::vector<std::string> log;

    TraceContext cHigh{&log, "high"};
    TraceContext cStop{&log, "stop"};
    TraceContext cLow{&log, "low"};

    voidHost.Register(&TraceVoidCallback, &cHigh, kAltitudeHigh);
    voidHost.Register(&SuppressVoidCallback, &cStop, kAltitudeNormal);
    voidHost.Register(&TraceVoidCallback, &cLow, kAltitudeLow);

    voidHost.Invoke();
    CHECK(g_voidOriginalCalls == 0);
    const std::vector<std::string> expectedVoid = {"high:pre", "stop:suppress", "high:post"};
    CHECK(log == expectedVoid);

    // Return value & argument transformation
    CHookChainHost<int, int, int> intHost(&AddOriginal);
    int                           f1 = 2;
    int                           f2 = 3;
    intHost.Register(&MultiplyResultCallback, &f1, kAltitudeHigh);
    intHost.Register(&MultiplyResultCallback, &f2, kAltitudeNormal);
    // Input (3, 4) -> high passes (4, 4) -> normal passes (5, 4) -> original 9 -> normal 27 -> high 54
    CHECK(intHost.Invoke(3, 4) == 54);

    return 0;
}

int TestCallOriginalAndRepeatedCallNext()
{
    // CallOriginal bypasses lower-priority hooks and can be invoked multiple times
    CHookChainHost<int, int, int> host(&AddOriginal);
    std::vector<std::string>      log;

    host.Register(&CallOriginalTwiceCallback, &log, kAltitudeHigh);
    host.Register(&RecordAndForwardIntCallback, &log, kAltitudeLow);

    const int result = host.Invoke(2, 3);
    // (2 + 3) + (20 + 30) = 55; "inner" must NOT be called.
    CHECK(result == 55);
    CHECK(log.size() == 1 && log[0] == "call_original_twice");

    // Calling CallNext twice from the same callback must invoke the next hook both times
    host.Clear();
    log.clear();
    host.Register(&CallNextTwiceCallback, &log, kAltitudeHigh);
    host.Register(&RecordAndForwardIntCallback, &log, kAltitudeNormal);

    const int repeated = host.Invoke(2, 3);
    // (2 + 3) + (3 + 4) = 12; "inner" must be called twice.
    CHECK(repeated == 12);
    const std::vector<std::string> expectedRepeated = {"call_next_twice", "inner", "inner"};
    CHECK(log == expectedRepeated);

    return 0;
}

int TestOriginalContext()
{
    CHookChainHost<int, int, int> host;
    int                           outer = 100;

    // Without hooks the original gets the context directly.
    CHECK(host.InvokeWithOriginalContext(&AddWithContextOriginal, &outer, 2, 3) == 105);

    // CallOriginal passes it as CallNext does: (2 + 3 + 100) + (20 + 30 + 100) = 255.
    std::vector<std::string> log;
    host.Register(&CallOriginalTwiceCallback, &log, kAltitudeNormal);
    CHECK(host.InvokeWithOriginalContext(&AddWithContextOriginal, &outer, 2, 3) == 255);

    // A nested dispatch passes its own context, and the outer original still gets the outer one.
    host.Clear();
    int                   inner = 10;
    NestedContextDispatch nested{&host, &inner};
    host.Register(&DispatchNestedThenForward, &nested, kAltitudeNormal);
    CHECK(host.InvokeWithOriginalContext(&AddWithContextOriginal, &outer, 2, 3) == 105);
    CHECK(nested.innerResult == 12);

    return 0;
}

int TestReentrancyAndSelfModification()
{
    // 1. Unregister self during dispatch and forward
    {
        g_voidOriginalCalls = 0;
        CHookChainHost<void>     host(&VoidOriginal);
        std::vector<std::string> log;
        MutationContext          mut{&host, &log};
        TraceContext             tail{&log, "tail"};

        mut.selfHandle = host.Register(&UnregisterSelfAndForward, &mut, kAltitudeHigh);
        host.Register(&TraceVoidCallback, &tail, kAltitudeLow);

        host.Invoke();
        CHECK(g_voidOriginalCalls == 1);
        const std::vector<std::string> expectedFirst = {"self_unreg", "tail:pre", "tail:post"};
        CHECK(log == expectedFirst);
        CHECK(host.ActiveCount() == 1);

        log.clear();
        host.Invoke();
        CHECK(g_voidOriginalCalls == 2);
        const std::vector<std::string> expectedSecond = {"tail:pre", "tail:post"};
        CHECK(log == expectedSecond);
    }

    // 2. Unregister a lower-priority hook before CallNext -> skipped immediately
    {
        g_voidOriginalCalls = 0;
        CHookChainHost<void>     host(&VoidOriginal);
        std::vector<std::string> log;
        MutationContext          mut{&host, &log};
        TraceContext             victim{&log, "victim"};
        TraceContext             survivor{&log, "survivor"};

        host.Register(&UnregisterTargetAndForward, &mut, kAltitudeHigh);
        mut.targetHandle = host.Register(&TraceVoidCallback, &victim, kAltitudeNormal);
        host.Register(&TraceVoidCallback, &survivor, kAltitudeLow);

        host.Invoke();
        CHECK(g_voidOriginalCalls == 1);
        const std::vector<std::string> expected = {"unreg_target", "survivor:pre", "survivor:post"};
        CHECK(log == expected);
        CHECK(host.ActiveCount() == 2);
    }

    // 3. Register during dispatch -> deferred until outermost dispatch finishes
    {
        g_voidOriginalCalls = 0;
        CHookChainHost<void>     host(&VoidOriginal);
        std::vector<std::string> log;
        MutationContext          mut{&host, &log};

        host.Register(&RegisterDuringDispatch, &mut, kAltitudeNormal);
        host.Invoke();
        CHECK(mut.addedHandle != kInvalidHookHandle);
        CHECK(log == std::vector<std::string>{"reg_during"});
        CHECK(host.ActiveCount() == 2);

        // Next dispatch runs the newly added highest-altitude hook first
        log.clear();
        host.Invoke();
        CHECK(log.size() == 2 && log[0] == "deferred" && log[1] == "reg_during");
    }

    // 4. Register AND unregister the pending hook within the same dispatch
    {
        g_voidOriginalCalls = 0;
        CHookChainHost<void>     host(&VoidOriginal);
        std::vector<std::string> log;
        MutationContext          mut{&host, &log};
        mut.removeAdded = true;

        host.Register(&RegisterDuringDispatch, &mut, kAltitudeNormal);
        host.Invoke();
        CHECK(host.ActiveCount() == 1);

        log.clear();
        host.Invoke();
        CHECK(log == std::vector<std::string>{"reg_during"});
    }

    // 5. Nested reentrant dispatch + Clear during dispatch
    {
        g_voidOriginalCalls = 0;
        CHookChainHost<void>     host(&VoidOriginal);
        std::vector<std::string> log;
        MutationContext          mut{&host, &log};
        mut.nestedBudget = 1;
        TraceContext tail{&log, "tail"};

        host.Register(&NestedReentrantCallback, &mut, kAltitudeHigh);
        host.Register(&TraceVoidCallback, &tail, kAltitudeLow);

        host.Invoke();
        CHECK(g_voidOriginalCalls == 2);
        const std::vector<std::string> expected = {
            "reentrant_enter",
            "reentrant_enter",
            "tail:pre",
            "tail:post",
            "reentrant_exit",
            "tail:pre",
            "tail:post",
            "reentrant_exit",
        };
        CHECK(log == expected);

        // Clear during dispatch skips remaining hooks and leaves host empty afterwards
        host.Clear();
        log.clear();
        g_voidOriginalCalls = 0;
        host.Register(&ClearDuringDispatch, &mut, kAltitudeHigh);
        host.Register(&TraceVoidCallback, &tail, kAltitudeLow);
        host.Invoke();
        CHECK(log == std::vector<std::string>{"clear"});
        CHECK(g_voidOriginalCalls == 1);
        CHECK(host.Empty());
    }

    return 0;
}

// A host frame abort unwinds through hook callbacks: neither the callbacks nor the chain's calls are noexcept.
static_assert(!std::is_nothrow_invocable_v<goldsrcext::HookCallbackFn<void>, IHookChain<void>*, void*>,
              "Hook callbacks must let a host frame abort through");
static_assert(!noexcept(std::declval<IHookChain<void>&>().CallNext()),
              "IHookChain::CallNext must let a host frame abort through");
static_assert(!noexcept(std::declval<IHookChain<void>&>().CallOriginal()),
              "IHookChain::CallOriginal must let a host frame abort through");

#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
// What a host throws to abort its frame: like HLND2T's HostAbortServer, not a std::exception.
struct TestFrameAbort
{
};

void AbortingOriginal()
{
    throw TestFrameAbort();
}

int AbortingAddOriginal(int /*a*/, int /*b*/)
{
    throw TestFrameAbort();
}

// Records when a callback's frame ends, as a plugin's RAII restore would.
struct ExitLog
{
    std::vector<std::string>* log  = nullptr;
    const char*               name = nullptr;

    ~ExitLog()
    {
        log->push_back(std::string(name) + ":exit");
    }
};

void ExitLoggingCallback(IHookChain<void>* chain, void* userData)
{
    auto*         ctx = static_cast<TraceContext*>(userData);
    const ExitLog exitLog{ctx->log, ctx->name};
    ctx->log->push_back(std::string(ctx->name) + ":pre");
    chain->CallNext();
    ctx->log->push_back(std::string(ctx->name) + ":post");
}

template <typename Fn>
bool ThrowsFrameAbort(Fn&& fn)
{
    try
    {
        fn();
    }
    catch (const TestFrameAbort&)
    {
        return true;
    }
    return false;
}

int TestFrameAbortUnwindsThroughHooks()
{
    // 1. An abort raised by the original reaches the caller through every hook: their destructors run, their code
    //    after CallNext does not.
    {
        CHookChainHost<void>     host(&AbortingOriginal);
        std::vector<std::string> log;
        TraceContext             high{&log, "high"};
        TraceContext             low{&log, "low"};

        host.Register(&ExitLoggingCallback, &high, kAltitudeHigh);
        host.Register(&ExitLoggingCallback, &low, kAltitudeLow);

        CHECK(ThrowsFrameAbort([&host]() {
            host.Invoke();
        }));
        const std::vector<std::string> expected = {"high:pre", "low:pre", "low:exit", "high:exit"};
        CHECK(log == expected);
    }

    // 2. The aborted dispatch still finishes: a hook registered during it runs in the next dispatch.
    {
        g_voidOriginalCalls = 0;
        CHookChainHost<void>     host(&AbortingOriginal);
        std::vector<std::string> log;
        MutationContext          mut{&host, &log};

        host.Register(&RegisterDuringDispatch, &mut, kAltitudeNormal);
        CHECK(ThrowsFrameAbort([&host]() {
            host.Invoke();
        }));
        CHECK(log == std::vector<std::string>{"reg_during"});

        log.clear();
        host.InvokeWithOriginal(&VoidOriginal);
        CHECK(log.size() == 2 && log[0] == "deferred" && log[1] == "reg_during");
        CHECK(g_voidOriginalCalls == 1);
    }

    // 3. CallOriginal lets the abort through as CallNext does.
    {
        CHookChainHost<int, int, int> host(&AbortingAddOriginal);
        std::vector<std::string>      log;

        host.Register(&CallOriginalTwiceCallback, &log, kAltitudeNormal);
        CHECK(ThrowsFrameAbort([&host]() {
            host.Invoke(2, 3);
        }));
        CHECK(log == std::vector<std::string>{"call_original_twice"});
    }

    return 0;
}
#endif

int TestDownloadExtAbiAndBaseInterface()
{
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcDownloadExt>,
                  "IGoldSrcDownloadExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcDownloadExt>,
                  "IGoldSrcDownloadExt must be a pure virtual interface");

    g_voidOriginalCalls = 0;
    CMockDownloadExt mock(&VoidOriginal);

    // Single-inheritance vtable check: casting via IBaseInterface* must not shift the pointer.
    ::IBaseInterface*    basePtr = &mock;
    IGoldSrcDownloadExt* extPtr  = static_cast<IGoldSrcDownloadExt*>(basePtr);
    CHECK(static_cast<void*>(basePtr) == static_cast<void*>(extPtr));

    int                 dummyClientStorage = 42;
    auto*               dummyClient        = reinterpret_cast<GoldSrcOpaqueClient*>(&dummyClientStorage);
    mock.m_source                          = CommandSource::kClient;
    mock.m_client                          = dummyClient;

    struct HookState
    {
        IGoldSrcDownloadExt* ext     = nullptr;
        bool                 drop    = false;
        int                  invoked = 0;
    };

    HookState state{extPtr, true, 0};

    const HookHandle handle = extPtr->RegisterBeginFileDownloadHook(
        [](IHookChain<void>* chain, void* userData)
        {
            auto* s = static_cast<HookState*>(userData);
            ++s->invoked;
            if (s->drop && s->ext->GetCommandSource() == CommandSource::kClient && s->ext->GetHostClient() != nullptr)
            {
                s->ext->DropClient(s->ext->GetHostClient(), false, "blocked");
                return;
            }
            chain->CallNext();
        },
        &state,
        kAltitudeNormal);

    CHECK(handle != kInvalidHookHandle);

    mock.Trigger();
    CHECK(state.invoked == 1);
    CHECK(g_voidOriginalCalls == 0);
    CHECK(mock.m_dropCount == 1);
    CHECK(mock.m_lastDroppedClient == dummyClient);
    CHECK(!mock.m_lastDropCrash);
    CHECK(mock.m_lastDropReason == "blocked");

    state.drop = false;
    mock.Trigger();
    CHECK(state.invoked == 2);
    CHECK(g_voidOriginalCalls == 1);

    CHECK(extPtr->UnregisterBeginFileDownloadHook(handle));
    CHECK(!extPtr->UnregisterBeginFileDownloadHook(handle));

    mock.Trigger();
    CHECK(state.invoked == 2);
    CHECK(g_voidOriginalCalls == 2);

    // IGameDllProxyHost ABI / single-inheritance base check
    static_assert(std::is_base_of_v<::IBaseInterface, IGameDllProxyHost>,
                  "IGameDllProxyHost must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGameDllProxyHost>,
                  "IGameDllProxyHost must be a pure virtual interface");

    class CMockProxyHost final : public IGameDllProxyHost
    {
    public:
        bool RegisterRealGameDll(void* moduleHandle, const char* modulePath) noexcept override
        {
            if (!moduleHandle)
                return false;
            m_handle = moduleHandle;
            m_path   = modulePath ? modulePath : "";
            return true;
        }

        void UnregisterRealGameDll() noexcept override
        {
            m_handle = nullptr;
            m_path.clear();
        }

        void*       m_handle = nullptr;
        std::string m_path;
    };

    CMockProxyHost    proxyHost;
    ::IBaseInterface* proxyBase = &proxyHost;
    auto*             proxyPtr  = static_cast<IGameDllProxyHost*>(proxyBase);
    CHECK(static_cast<void*>(proxyBase) == static_cast<void*>(proxyPtr));
    CHECK(!proxyPtr->RegisterRealGameDll(nullptr, "hl.dll"));
    int fakeModule = 1;
    CHECK(proxyPtr->RegisterRealGameDll(&fakeModule, "valve/dlls/hl.dll"));
    CHECK(proxyHost.m_handle == &fakeModule);
    CHECK(proxyHost.m_path == "valve/dlls/hl.dll");
    proxyPtr->UnregisterRealGameDll();
    CHECK(proxyHost.m_handle == nullptr);
    CHECK(proxyHost.m_path.empty());

    // ISvenCoopAngelScriptExt ABI / POD / single-inheritance base check
    using goldsrcext::svencoop::ASDictIteratorStorage;
    using goldsrcext::svencoop::ASDirInitCallbackFn;
    using goldsrcext::svencoop::ASDocInitCallbackFn;
    using goldsrcext::svencoop::ASFuncPtrDesc;
    using goldsrcext::svencoop::ASScriptBuilderDefineCallbackFn;
    using goldsrcext::svencoop::ISvenCoopAngelScriptExt;

    static_assert(std::is_base_of_v<::IBaseInterface, ISvenCoopAngelScriptExt>,
                  "ISvenCoopAngelScriptExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<ISvenCoopAngelScriptExt>,
                  "ISvenCoopAngelScriptExt must be a pure virtual interface");
    static_assert(std::is_standard_layout_v<ASFuncPtrDesc>,
                  "ASFuncPtrDesc must be standard layout");
    static_assert(std::is_trivially_copyable_v<ASFuncPtrDesc>,
                  "ASFuncPtrDesc must be trivially copyable");
    static_assert(std::is_standard_layout_v<ASDictIteratorStorage>,
                  "ASDictIteratorStorage must be standard layout");
    static_assert(sizeof(ASDictIteratorStorage) == sizeof(void*) * 2,
                  "ASDictIteratorStorage must hold two pointers");

    // The methods that run script code let a host frame abort raised in the script through.
    static_assert(!noexcept(std::declval<ISvenCoopAngelScriptExt&>().CallHookV(nullptr, 0, std::declval<std::va_list&>())),
                  "ISvenCoopAngelScriptExt::CallHookV must let a host frame abort through");
    static_assert(!noexcept(std::declval<ISvenCoopAngelScriptExt&>().CallCallableV(nullptr, 0, std::declval<std::va_list&>())),
                  "ISvenCoopAngelScriptExt::CallCallableV must let a host frame abort through");
    static_assert(!noexcept(std::declval<ISvenCoopAngelScriptExt&>().DictSet(nullptr, nullptr, nullptr, 0)),
                  "ISvenCoopAngelScriptExt::DictSet must let a host frame abort through");
    static_assert(!noexcept(std::declval<ISvenCoopAngelScriptExt&>().DictGet(nullptr, nullptr, nullptr, 0)),
                  "ISvenCoopAngelScriptExt::DictGet must let a host frame abort through");
    static_assert(!noexcept(std::declval<ISvenCoopAngelScriptExt&>().DictIterGetValue(nullptr, nullptr, 0)),
                  "ISvenCoopAngelScriptExt::DictIterGetValue must let a host frame abort through");

    CHECK(std::string(goldsrcext::svencoop::kSvenCoopAngelScriptExtInterfaceName) == "SvenCoopServerExt_AngelScript_003");

    class CMockSvenCoopASExt final : public ISvenCoopAngelScriptExt
    {
    public:
        HookHandle RegisterDocInitCallback(ASDocInitCallbackFn cb, void* ud, std::int32_t) noexcept override
        {
            if (m_docInit || !cb)
                return kInvalidHookHandle;
            m_docCb = cb;
            m_docUd = ud;
            return 1;
        }
        bool UnregisterDocInitCallback(HookHandle h) noexcept override { return h == 1; }
        bool IsDocInitialized() const noexcept override { return m_docInit; }

        HookHandle RegisterDirInitCallback(ASDirInitCallbackFn, void*, std::int32_t) noexcept override { return kInvalidHookHandle; }
        bool       UnregisterDirInitCallback(HookHandle) noexcept override { return false; }
        bool       IsDirInitialized() const noexcept override { return false; }

        HookHandle RegisterScriptBuilderDefineCallback(ASScriptBuilderDefineCallbackFn, void*, std::int32_t) noexcept override { return kInvalidHookHandle; }
        bool       UnregisterScriptBuilderDefineCallback(HookHandle) noexcept override { return false; }

        void RegisterObjectType(CASDocumentation*, const char*, const char*, int, std::uint32_t) noexcept override {}
        void RegisterObjectProperty(CASDocumentation*, const char*, const char*, const char*, int) noexcept override {}
        void RegisterGlobalProperty(CASDocumentation*, const char*, const char*, void*) noexcept override {}
        void RegisterGlobalFunction(CASDocumentation*, const char*, const char*, void*, std::uint32_t) noexcept override {}
        void RegisterObjectMethod(CASDocumentation*, const char*, const char*, const char*, void*, std::uint32_t) noexcept override {}
        void RegisterObjectMethodEx(CASDocumentation*, const char*, const char*, const char*, const ASFuncPtrDesc*, std::uint32_t) noexcept override {}
        void RegisterObjectBehaviour(CASDocumentation*, const char*, const char*, int, const char*, void*, std::uint32_t) noexcept override {}
        void RegisterObjectBehaviourEx(CASDocumentation*, const char*, const char*, int, const char*, const ASFuncPtrDesc*, std::uint32_t) noexcept override {}
        void RegisterFuncDef(CASDocumentation*, const char*, const char*) noexcept override {}
        void RegisterEnum(CASDocumentation*, const char*, const char*, int) noexcept override {}
        void RegisterEnumValue(CASDocumentation*, const char*, const char*, const char*, int) noexcept override {}
        void SetDefaultNamespace(CASDocumentation*, const char*) noexcept override {}

        void CreateVirtualDirectory(CASDirectoryList*, const char*, std::uint8_t, std::uint8_t, std::uint8_t, std::uint8_t) noexcept override {}
        void ScriptBuilderDefineWord(CScriptBuilder*, const char*) noexcept override {}

        CASServerManager* GetServerManager() noexcept override { return nullptr; }
        asIScriptEngine*  GetScriptEngine() noexcept override { return nullptr; }
        CASModule*        GetCurrentModule() noexcept override { return nullptr; }
        asIScriptContext* GetCurrentContext() noexcept override { return nullptr; }
        asITypeInfo*      GetTypeInfoByName(const char*) noexcept override { return nullptr; }

        CASHook*     RegisterHook(const char*, int, std::uint8_t, std::uint8_t, const char*, const char*, const char*) noexcept override { return nullptr; }
        bool         CallHookV(CASHook*, int, std::va_list) override { return false; }
        CASFunction* CreateCASFunction(asIScriptFunction*, CASModule*, bool) noexcept override { return nullptr; }
        bool         CallCallableV(CASFunction*, int, std::va_list) override { return false; }
        void         ReleaseCASFunction(CASFunction*) noexcept override {}
        bool         RefCountedInternalRelease(void*) noexcept override { return false; }

        void               CStringAssign(CString*, const char*, std::size_t) noexcept override {}
        void               CStringDestroy(CString*) noexcept override {}
        const char*        CStringData(const CString*) noexcept override { return ""; }
        std::size_t        CStringLength(const CString*) noexcept override { return 0; }
        void               ScriptAnyRelease(CScriptAny*) noexcept override {}
        void               ScriptArrayRelease(CScriptArray*) noexcept override {}
        bool               ScriptArrayGetBuffer(CScriptArray*, void**, std::size_t*) noexcept override { return false; }
        bool               BlobGetData(const CASBLOB*, const void**, std::size_t*) noexcept override { return false; }
        CScriptDictionary* DictCreate(asIScriptEngine*) noexcept override { return nullptr; }
        void               DictAddRef(CScriptDictionary*) noexcept override {}
        void               DictRelease(CScriptDictionary*) noexcept override {}
        void               DictSet(CScriptDictionary*, const CString*, const void*, int) override {}
        bool               DictGet(CScriptDictionary*, const CString*, void*, int) override { return false; }
        bool               DictExists(CScriptDictionary*, const CString*) noexcept override { return false; }
        bool               DictIsEmpty(CScriptDictionary*) noexcept override { return true; }
        std::uint32_t      DictGetSize(CScriptDictionary*) noexcept override { return 0; }
        bool               DictDelete(CScriptDictionary*, const CString*) noexcept override { return false; }
        void               DictDeleteAll(CScriptDictionary*) noexcept override {}
        void               DictBegin(CScriptDictionary*, ASDictIteratorStorage*) noexcept override {}
        void               DictEnd(CScriptDictionary*, ASDictIteratorStorage*) noexcept override {}
        bool               DictIterNotEqual(const ASDictIteratorStorage*, const ASDictIteratorStorage*) noexcept override { return false; }
        bool               DictIterGetValue(const ASDictIteratorStorage*, void*, int) override { return false; }
        const CString*     DictIterGetKey(const ASDictIteratorStorage*) noexcept override { return nullptr; }
        void               DictIterIncrement(ASDictIteratorStorage*) noexcept override {}

        HookHandle RegisterMapInitHook(goldsrcext::HookCallbackFn<bool> cb, void* ud, std::int32_t alt) noexcept override
        {
            return m_mapInit.Register(cb, ud, alt);
        }
        bool       UnregisterMapInitHook(HookHandle h) noexcept override { return m_mapInit.Unregister(h); }
        HookHandle RegisterMapActivateHook(goldsrcext::HookCallbackFn<bool> cb, void* ud, std::int32_t alt) noexcept override
        {
            return m_mapActivate.Register(cb, ud, alt);
        }
        bool       UnregisterMapActivateHook(HookHandle h) noexcept override { return m_mapActivate.Unregister(h); }
        HookHandle RegisterMapStartHook(goldsrcext::HookCallbackFn<bool> cb, void* ud, std::int32_t alt) noexcept override
        {
            return m_mapStart.Register(cb, ud, alt);
        }
        bool UnregisterMapStartHook(HookHandle h) noexcept override { return m_mapStart.Unregister(h); }

        bool TriggerMapInit() noexcept
        {
            return m_mapInit.InvokeWithOriginal([]() noexcept { return true; });
        }

        void FireDocInit(CASDocumentation* docs)
        {
            m_docInit = true;
            if (m_docCb)
                m_docCb(docs, m_docUd);
        }

        bool                 m_docInit = false;
        ASDocInitCallbackFn  m_docCb   = nullptr;
        void*                m_docUd   = nullptr;
        CHookChainHost<bool> m_mapInit;
        CHookChainHost<bool> m_mapActivate;
        CHookChainHost<bool> m_mapStart;
    };

    CMockSvenCoopASExt asMock;
    ::IBaseInterface*  asBase = &asMock;
    auto*              asPtr  = static_cast<ISvenCoopAngelScriptExt*>(asBase);
    CHECK(static_cast<void*>(asBase) == static_cast<void*>(asPtr));
    int docCalls = 0;
    auto docCb   = [](CASDocumentation*, void* ud) noexcept { ++(*static_cast<int*>(ud)); };
    const HookHandle docHandle = asPtr->RegisterDocInitCallback(docCb, &docCalls);
    CHECK(docHandle != kInvalidHookHandle);
    CHECK(!asPtr->IsDocInitialized());
    asMock.FireDocInit(nullptr);
    CHECK(asPtr->IsDocInitialized());
    CHECK(docCalls == 1);
    CHECK(asPtr->RegisterDocInitCallback(docCb, &docCalls) == kInvalidHookHandle);

    // ISvenCoopAngelScriptModuleExt ABI / single-inheritance base check
    using goldsrcext::svencoop::ASModuleDiscardCallbackFn;
    using goldsrcext::svencoop::ISvenCoopAngelScriptModuleExt;

    static_assert(std::is_base_of_v<::IBaseInterface, ISvenCoopAngelScriptModuleExt>,
                  "ISvenCoopAngelScriptModuleExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<ISvenCoopAngelScriptModuleExt>,
                  "ISvenCoopAngelScriptModuleExt must be a pure virtual interface");

    CHECK(std::string(goldsrcext::svencoop::kSvenCoopAngelScriptModuleExtInterfaceName) == "SvenCoopServerExt_AngelScriptModule_001");

    class CMockSvenCoopASModuleExt final : public ISvenCoopAngelScriptModuleExt
    {
    public:
        struct Entry
        {
            ASModuleDiscardCallbackFn cb;
            void*                     ud;
            std::int32_t              alt;
            HookHandle                handle;
        };

        HookHandle RegisterModuleDiscardCallback(ASModuleDiscardCallbackFn cb, void* ud, std::int32_t alt) noexcept override
        {
            if (!cb)
                return kInvalidHookHandle;
            auto it = m_entries.begin();
            while (it != m_entries.end() && it->alt >= alt)
                ++it;
            const HookHandle handle = ++m_nextHandle;
            m_entries.insert(it, Entry{cb, ud, alt, handle});
            return handle;
        }

        bool UnregisterModuleDiscardCallback(HookHandle h) noexcept override
        {
            for (auto it = m_entries.begin(); it != m_entries.end(); ++it)
            {
                if (it->handle == h)
                {
                    m_entries.erase(it);
                    return true;
                }
            }
            return false;
        }

        // Snapshot handles so callbacks may unregister during dispatch; skip removed ones.
        void FireDiscard(CASModule* module, asIScriptModule* scriptModule)
        {
            std::vector<HookHandle> order;
            for (const Entry& e : m_entries)
                order.push_back(e.handle);
            for (HookHandle h : order)
            {
                for (const Entry& e : m_entries)
                {
                    if (e.handle == h)
                    {
                        e.cb(module, scriptModule, e.ud);
                        break;
                    }
                }
            }
        }

        std::vector<Entry> m_entries;
        HookHandle         m_nextHandle = kInvalidHookHandle;
    };

    struct DiscardTrace
    {
        std::vector<std::string>*      log          = nullptr;
        const char*                    name         = nullptr;
        ISvenCoopAngelScriptModuleExt* ext          = nullptr;
        HookHandle                     unregisterMe = kInvalidHookHandle;
    };

    CMockSvenCoopASModuleExt asModMock;
    ::IBaseInterface*        asModBase = &asModMock;
    auto*                    asModPtr  = static_cast<ISvenCoopAngelScriptModuleExt*>(asModBase);
    CHECK(static_cast<void*>(asModBase) == static_cast<void*>(asModPtr));
    CHECK(asModPtr->RegisterModuleDiscardCallback(nullptr, nullptr) == kInvalidHookHandle);

    std::vector<std::string> discardLog;
    auto discardCb = [](CASModule*, asIScriptModule*, void* ud) noexcept {
        auto* trace = static_cast<DiscardTrace*>(ud);
        trace->log->push_back(trace->name);
        if (trace->unregisterMe != kInvalidHookHandle)
            trace->ext->UnregisterModuleDiscardCallback(trace->unregisterMe);
    };
    DiscardTrace     discardHigh{&discardLog, "high", asModPtr};
    DiscardTrace     discardNormal{&discardLog, "normal", asModPtr};
    DiscardTrace     discardLow{&discardLog, "low", asModPtr};
    const HookHandle discardNormalHandle = asModPtr->RegisterModuleDiscardCallback(discardCb, &discardNormal);
    const HookHandle discardLowHandle    = asModPtr->RegisterModuleDiscardCallback(discardCb, &discardLow, kAltitudeLow);
    const HookHandle discardHighHandle   = asModPtr->RegisterModuleDiscardCallback(discardCb, &discardHigh, kAltitudeHigh);
    CHECK(discardNormalHandle != kInvalidHookHandle);
    CHECK(discardLowHandle != kInvalidHookHandle);
    CHECK(discardHighHandle != kInvalidHookHandle);

    // The high-altitude callback unregisters the low one mid-dispatch: it must be skipped.
    discardHigh.unregisterMe = discardLowHandle;
    asModMock.FireDiscard(nullptr, nullptr);
    CHECK(discardLog.size() == 2);
    CHECK(discardLog[0] == "high");
    CHECK(discardLog[1] == "normal");
    CHECK(!asModPtr->UnregisterModuleDiscardCallback(discardLowHandle));
    CHECK(asModPtr->UnregisterModuleDiscardCallback(discardHighHandle));
    CHECK(asModPtr->UnregisterModuleDiscardCallback(discardNormalHandle));

    // IGoldSrcServerPhysicsExt ABI / POD / single-inheritance base check
    using goldsrcext::GoldSrcTrace;
    using goldsrcext::IGoldSrcServerPhysicsExt;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcServerPhysicsExt>,
                  "IGoldSrcServerPhysicsExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcServerPhysicsExt>,
                  "IGoldSrcServerPhysicsExt must be a pure virtual interface");
    static_assert(std::is_standard_layout_v<GoldSrcTrace>,
                  "GoldSrcTrace must be standard layout");
    static_assert(std::is_trivially_copyable_v<GoldSrcTrace>,
                  "GoldSrcTrace must be trivially copyable");
    static_assert(offsetof(GoldSrcTrace, ent) == 48,
                  "GoldSrcTrace::ent must sit at offset 48 on both 32-bit and 64-bit");
    static_assert(sizeof(GoldSrcTrace) == (sizeof(void*) == 8 ? 64 : 56),
                  "GoldSrcTrace size must match HLSDK trace_t");

    CHECK(std::string(goldsrcext::kGoldSrcServerPhysicsExtInterfaceName) == "GoldSrcServerExt_Physics_002");

    class CMockServerPhysicsExt final : public IGoldSrcServerPhysicsExt
    {
    public:
        HookHandle RegisterPhysicsHook(goldsrcext::HookCallbackFn<void, double> cb, void* ud, std::int32_t alt) noexcept override
        {
            return m_physics.Register(cb, ud, alt);
        }
        bool UnregisterPhysicsHook(HookHandle h) noexcept override { return m_physics.Unregister(h); }

        HookHandle RegisterPushEntityHook(goldsrcext::HookCallbackFn<void, edict_s*, const float*, GoldSrcTrace*> cb, void* ud, std::int32_t alt) noexcept override
        {
            return m_pushEntity.Register(cb, ud, alt);
        }
        bool UnregisterPushEntityHook(HookHandle h) noexcept override { return m_pushEntity.Unregister(h); }

        HookHandle RegisterPushMoveHook(goldsrcext::HookCallbackFn<void, edict_s*, float> cb, void* ud, std::int32_t alt) noexcept override
        {
            return m_pushMove.Register(cb, ud, alt);
        }
        bool UnregisterPushMoveHook(HookHandle h) noexcept override { return m_pushMove.Unregister(h); }

        HookHandle RegisterPushRotateHook(goldsrcext::HookCallbackFn<int, edict_s*, float> cb, void* ud, std::int32_t alt) noexcept override
        {
            return m_pushRotate.Register(cb, ud, alt);
        }
        bool UnregisterPushRotateHook(HookHandle h) noexcept override { return m_pushRotate.Unregister(h); }

        HookHandle RegisterWriteMovevarsHook(goldsrcext::HookCallbackFn<void, void*, movevars_s*> cb, void* ud, std::int32_t alt) noexcept override
        {
            return m_writeMovevars.Register(cb, ud, alt);
        }
        bool UnregisterWriteMovevarsHook(HookHandle h) noexcept override { return m_writeMovevars.Unregister(h); }

        int         GetBuildNumber() const noexcept override { return 10991; }
        double      GetHostFrametime() const noexcept override { return 0.01; }
        int         GetMaxPrecachedModels() const noexcept override { return 8192; }
        model_s*    GetPrecachedModelByIndex(int) const noexcept override { return nullptr; }
        movevars_s* GetServerMoveVars() noexcept override { return nullptr; }

        void PushEntity(edict_s* ent, const float push[3], GoldSrcTrace* outTrace) noexcept override
        {
            m_pushEntity.InvokeWithOriginal(
                [](edict_s*, const float*, GoldSrcTrace* tr)
                {
                    if (tr)
                        tr->fraction = 0.5f;
                },
                ent, push, outTrace);
        }

        edict_s* TestEntityPositionEx(edict_s* ent) noexcept override { return ent; }

        void TriggerPhysics(double dt) noexcept { m_physics.Invoke(dt); }

    private:
        CHookChainHost<void, double>                               m_physics;
        CHookChainHost<void, edict_s*, const float*, GoldSrcTrace*> m_pushEntity;
        CHookChainHost<void, edict_s*, float>                      m_pushMove;
        CHookChainHost<int, edict_s*, float>                       m_pushRotate;
        CHookChainHost<void, void*, movevars_s*>                   m_writeMovevars;
    };

    CMockServerPhysicsExt     physMock;
    ::IBaseInterface*         physBase = &physMock;
    IGoldSrcServerPhysicsExt* physPtr  = static_cast<IGoldSrcServerPhysicsExt*>(physBase);
    CHECK(static_cast<void*>(physBase) == static_cast<void*>(physPtr));
    CHECK(physPtr->GetBuildNumber() == 10991);
    CHECK(physPtr->GetMaxPrecachedModels() == 8192);

    int              physCalls = 0;
    const HookHandle physH     = physPtr->RegisterPhysicsHook(
        [](IHookChain<void, double>* chain, void* ud, double dt)
        {
            ++(*static_cast<int*>(ud));
            chain->CallNext(dt);
        },
        &physCalls);
    CHECK(physH != kInvalidHookHandle);
    physMock.TriggerPhysics(0.016);
    CHECK(physCalls == 1);
    CHECK(physPtr->UnregisterPhysicsHook(physH));

    GoldSrcTrace trace{};
    const float  pushVec[3] = {1.0f, 2.0f, 3.0f};
    physPtr->PushEntity(nullptr, pushVec, &trace);
    CHECK(trace.fraction == 0.5f);

    // ISvenCoopPlayerMoveExt ABI / single-inheritance base check
    using goldsrcext::svencoop::ISvenCoopPlayerMoveExt;
    static_assert(std::is_base_of_v<::IBaseInterface, ISvenCoopPlayerMoveExt>,
                  "ISvenCoopPlayerMoveExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<ISvenCoopPlayerMoveExt>,
                  "ISvenCoopPlayerMoveExt must be a pure virtual interface");
    CHECK(std::string(goldsrcext::svencoop::kSvenCoopPlayerMoveExtInterfaceName) == "SvenCoopServerExt_PlayerMove_002");

    class CMockPlayerMoveExt final : public ISvenCoopPlayerMoveExt
    {
    public:
        HookHandle RegisterPlayStepSoundHook(
            goldsrcext::HookCallbackFn<void, playermove_s*, int, float, bool> cb,
            void*                                                             ud,
            std::int32_t                                                      alt) noexcept override
        {
            return m_step.Register(cb, ud, alt);
        }
        bool UnregisterPlayStepSoundHook(HookHandle h) noexcept override { return m_step.Unregister(h); }

        HookHandle RegisterPlaySoundFXHook(
            goldsrcext::HookCallbackFn<void, int, float*, int, const char*, float, float, int, int> cb,
            void*                                                                                   ud,
            std::int32_t                                                                            alt) noexcept override
        {
            return m_fx.Register(cb, ud, alt);
        }
        bool UnregisterPlaySoundFXHook(HookHandle h) noexcept override { return m_fx.Unregister(h); }

        void TriggerStep(playermove_s* pm, int stepType, float vol, bool isJump) noexcept
        {
            m_step.Invoke(pm, stepType, vol, isJump);
        }

    private:
        CHookChainHost<void, playermove_s*, int, float, bool>                       m_step;
        CHookChainHost<void, int, float*, int, const char*, float, float, int, int> m_fx;
    };

    CMockPlayerMoveExt      pmMock;
    ::IBaseInterface*       pmBase = &pmMock;
    ISvenCoopPlayerMoveExt* pmPtr  = static_cast<ISvenCoopPlayerMoveExt*>(pmBase);
    CHECK(static_cast<void*>(pmBase) == static_cast<void*>(pmPtr));

    int              stepCalls = 0;
    const HookHandle stepH     = pmPtr->RegisterPlayStepSoundHook(
        [](IHookChain<void, playermove_s*, int, float, bool>* chain, void* ud, playermove_s* pm, int stepType, float vol, bool isJump)
        {
            ++(*static_cast<int*>(ud));
            chain->CallNext(pm, stepType, vol, isJump);
        },
        &stepCalls);
    CHECK(stepH != kInvalidHookHandle);
    pmMock.TriggerStep(nullptr, 1, 0.5f, false);
    CHECK(stepCalls == 1);
    CHECK(pmPtr->UnregisterPlayStepSoundHook(stepH));

    // ISvenCoopEntityHooksExt ABI / single-inheritance base check
    using goldsrcext::svencoop::EntityTraceAttackKind;
    using goldsrcext::svencoop::ISvenCoopEntityHooksExt;
    using goldsrcext::svencoop::MonsterScheduleKind;
    using goldsrcext::svencoop::MonsterTakeDamageKind;
    static_assert(std::is_base_of_v<::IBaseInterface, ISvenCoopEntityHooksExt>,
                  "ISvenCoopEntityHooksExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<ISvenCoopEntityHooksExt>,
                  "ISvenCoopEntityHooksExt must be a pure virtual interface");
    CHECK(std::string(goldsrcext::svencoop::kSvenCoopEntityHooksExtInterfaceName) == "SvenCoopServerExt_EntityHooks_002");

    class CMockEntityHooksExt final : public ISvenCoopEntityHooksExt
    {
    public:
        HookHandle RegisterTraceAttackHook(
            goldsrcext::HookCallbackFn<void, EntityTraceAttackKind, void*, edict_s*, entvars_s*, float, const float*, void*, int> cb,
            void*                                                                                                                 ud,
            std::int32_t                                                                                                          alt) noexcept override
        {
            return m_traceAttack.Register(cb, ud, alt);
        }
        bool UnregisterTraceAttackHook(HookHandle h) noexcept override { return m_traceAttack.Unregister(h); }

        HookHandle RegisterBreakableTakeDamageHook(
            goldsrcext::HookCallbackFn<int, void*, entvars_s*, entvars_s*, float, int> cb,
            void*                                                                      ud,
            std::int32_t                                                               alt) noexcept override
        {
            return m_breakableTakeDamage.Register(cb, ud, alt);
        }
        bool UnregisterBreakableTakeDamageHook(HookHandle h) noexcept override { return m_breakableTakeDamage.Unregister(h); }

        HookHandle RegisterBreakableKilledHook(
            goldsrcext::HookCallbackFn<void, void*, entvars_s*, int> cb,
            void*                                                    ud,
            std::int32_t                                             alt) noexcept override
        {
            return m_breakableKilled.Register(cb, ud, alt);
        }
        bool UnregisterBreakableKilledHook(HookHandle h) noexcept override { return m_breakableKilled.Unregister(h); }

        HookHandle RegisterPlayerTakeDamageHook(
            goldsrcext::HookCallbackFn<int, void*, entvars_s*, entvars_s*, float, int> cb,
            void*                                                                      ud,
            std::int32_t                                                               alt) noexcept override
        {
            return m_playerTakeDamage.Register(cb, ud, alt);
        }
        bool UnregisterPlayerTakeDamageHook(HookHandle h) noexcept override { return m_playerTakeDamage.Unregister(h); }

        HookHandle RegisterPlayerTakeHealthHook(
            goldsrcext::HookCallbackFn<bool, void*, float, int, int> cb,
            void*                                                    ud,
            std::int32_t                                             alt) noexcept override
        {
            return m_playerTakeHealth.Register(cb, ud, alt);
        }
        bool UnregisterPlayerTakeHealthHook(HookHandle h) noexcept override { return m_playerTakeHealth.Unregister(h); }

        HookHandle RegisterEntityRelationshipHook(
            goldsrcext::HookCallbackFn<int, void*, void*, bool> cb,
            void*                                               ud,
            std::int32_t                                        alt) noexcept override
        {
            return m_relationship.Register(cb, ud, alt);
        }
        bool UnregisterEntityRelationshipHook(HookHandle h) noexcept override { return m_relationship.Unregister(h); }

        HookHandle RegisterGrappleGetMonsterTypeHook(
            goldsrcext::HookCallbackFn<int, void*, void*> cb,
            void*                                         ud,
            std::int32_t                                  alt) noexcept override
        {
            return m_grapple.Register(cb, ud, alt);
        }
        bool UnregisterGrappleGetMonsterTypeHook(HookHandle h) noexcept override { return m_grapple.Unregister(h); }

        HookHandle RegisterMonsterTakeDamageHook(
            goldsrcext::HookCallbackFn<int, MonsterTakeDamageKind, void*, edict_s*, entvars_s*, entvars_s*, float, int> cb,
            void*                                                                                                       ud,
            std::int32_t                                                                                                alt) noexcept override
        {
            return m_monsterTakeDamage.Register(cb, ud, alt);
        }
        bool UnregisterMonsterTakeDamageHook(HookHandle h) noexcept override { return m_monsterTakeDamage.Unregister(h); }

        HookHandle RegisterFireBulletsHook(
            goldsrcext::HookCallbackFn<void, void*, edict_s*, std::uint32_t, const float*, const float*, const float*, float, int, int, int, entvars_s*, int> cb,
            void*                                                                                                                                              ud,
            std::int32_t                                                                                                                                       alt) noexcept override
        {
            return m_fireBullets.Register(cb, ud, alt);
        }
        bool UnregisterFireBulletsHook(HookHandle h) noexcept override { return m_fireBullets.Unregister(h); }

        HookHandle RegisterMonsterGetScheduleOfTypeHook(
            goldsrcext::HookCallbackFn<void*, MonsterScheduleKind, void*, edict_s*, int> cb,
            void*                                                                        ud,
            std::int32_t                                                                 alt) noexcept override
        {
            return m_schedule.Register(cb, ud, alt);
        }
        bool UnregisterMonsterGetScheduleOfTypeHook(HookHandle h) noexcept override { return m_schedule.Unregister(h); }

        HookHandle RegisterPlayerAmmoAddHook(
            goldsrcext::HookCallbackFn<bool, void*, edict_s*, void*, edict_s*> cb,
            void*                                                              ud,
            std::int32_t                                                       alt) noexcept override
        {
            return m_ammoAdd.Register(cb, ud, alt);
        }
        bool UnregisterPlayerAmmoAddHook(HookHandle h) noexcept override { return m_ammoAdd.Unregister(h); }

        bool TriggerPlayerTakeHealth(void* player, float hp, int bits, int cap) noexcept
        {
            return m_playerTakeHealth.InvokeWithOriginal(
                [](void*, float h, int, int) noexcept { return h > 0.0f; },
                player, hp, bits, cap);
        }

        int TriggerRelationship(void* ent, void* other, bool ignoreNoTarget) noexcept
        {
            return m_relationship.InvokeWithOriginal(
                [](void*, void*, bool) noexcept { return 1; },
                ent, other, ignoreNoTarget);
        }

    private:
        CHookChainHost<void, EntityTraceAttackKind, void*, edict_s*, entvars_s*, float, const float*, void*, int>                             m_traceAttack;
        CHookChainHost<int, void*, entvars_s*, entvars_s*, float, int>                                                                        m_breakableTakeDamage;
        CHookChainHost<void, void*, entvars_s*, int>                                                                                          m_breakableKilled;
        CHookChainHost<int, void*, entvars_s*, entvars_s*, float, int>                                                                        m_playerTakeDamage;
        CHookChainHost<bool, void*, float, int, int>                                                                                          m_playerTakeHealth;
        CHookChainHost<int, void*, void*, bool>                                                                                               m_relationship;
        CHookChainHost<int, void*, void*>                                                                                                     m_grapple;
        CHookChainHost<int, MonsterTakeDamageKind, void*, edict_s*, entvars_s*, entvars_s*, float, int>                                       m_monsterTakeDamage;
        CHookChainHost<void, void*, edict_s*, std::uint32_t, const float*, const float*, const float*, float, int, int, int, entvars_s*, int> m_fireBullets;
        CHookChainHost<void*, MonsterScheduleKind, void*, edict_s*, int>                                                                      m_schedule;
        CHookChainHost<bool, void*, edict_s*, void*, edict_s*>                                                                                m_ammoAdd;
    };

    CMockEntityHooksExt      ehMock;
    ::IBaseInterface*        ehBase = &ehMock;
    ISvenCoopEntityHooksExt* ehPtr  = static_cast<ISvenCoopEntityHooksExt*>(ehBase);
    CHECK(static_cast<void*>(ehBase) == static_cast<void*>(ehPtr));

    const HookHandle relH = ehPtr->RegisterEntityRelationshipHook(
        [](IHookChain<int, void*, void*, bool>*, void*, void*, void*, bool) { return 4; },
        nullptr);
    CHECK(relH != kInvalidHookHandle);
    CHECK(ehMock.TriggerRelationship(nullptr, nullptr, false) == 4);
    CHECK(ehPtr->UnregisterEntityRelationshipHook(relH));
    CHECK(ehMock.TriggerRelationship(nullptr, nullptr, false) == 1);
    CHECK(ehMock.TriggerPlayerTakeHealth(nullptr, 25.0f, 0, 100));

    // Verify IGoldSrcEntityOpExt and ISvenCoopEntityOpExt single-inheritance ABI.
    using goldsrcext::IGoldSrcEntityOpExt;
    using goldsrcext::svencoop::ISvenCoopEntityOpExt;

    static_assert(std::is_base_of<::IBaseInterface, IGoldSrcEntityOpExt>::value,
                  "IGoldSrcEntityOpExt must derive from ::IBaseInterface");
    static_assert(std::is_base_of<IGoldSrcEntityOpExt, ISvenCoopEntityOpExt>::value,
                  "ISvenCoopEntityOpExt must single-inherit from IGoldSrcEntityOpExt");
    static_assert(std::is_abstract<IGoldSrcEntityOpExt>::value,
                  "IGoldSrcEntityOpExt must be a pure virtual interface");
    static_assert(std::is_abstract<ISvenCoopEntityOpExt>::value,
                  "ISvenCoopEntityOpExt must be a pure virtual interface");

    class CMockSvenEntityOpExt final : public ISvenCoopEntityOpExt
    {
    public:
        edict_s* PrivateDataToEdict(const void* privateData) const noexcept override
        {
            return privateData ? fakeEdict : nullptr;
        }
        bool IsPlayer(const edict_s* entity) const noexcept override { return entity != nullptr && isPlayer; }
        bool IsAlive(const edict_s* entity) const noexcept override { return entity != nullptr && isAlive; }
        void Precache(edict_s* entity) noexcept override
        {
            if (entity)
                ++precacheCalls;
        }
        void TraceAttack(edict_s* entity, entvars_s*, float damage, const float* direction, void* traceResult, int bits) noexcept override
        {
            if (!entity || !traceResult)
                return;
            lastTraceDamage = damage;
            lastTraceBits   = bits;
            if (direction)
            {
                lastTraceDir[0] = direction[0];
                lastTraceDir[1] = direction[1];
                lastTraceDir[2] = direction[2];
            }
        }
        int TakeDamage(edict_s* entity, entvars_s*, entvars_s*, float damage, int) noexcept override
        {
            if (!entity)
                return 0;
            lastDamage = damage;
            return damage > 0.0f ? 1 : 0;
        }
        bool TakeHealth(edict_s* entity, float health, int bits) noexcept override
        {
            return TakeHealthCap(entity, health, bits, 0);
        }
        void Killed(edict_s* entity, entvars_s*, int gib) noexcept override
        {
            if (entity)
                lastGib = gib;
        }
        edict_s* Respawn(edict_s* entity) noexcept override { return entity; }
        void     Use(edict_s* entity, edict_s*, edict_s*, int useType, float value) noexcept override
        {
            if (entity)
            {
                lastUseType  = useType;
                lastUseValue = value;
            }
        }
        bool TakeHealthCap(edict_s* entity, float health, int, int healthCap) noexcept override
        {
            if (!entity)
                return false;
            lastHealth    = health;
            lastHealthCap = healthCap;
            return health > 0.0f;
        }
        bool TakeArmor(edict_s* entity, float armor, int, int armorCap) noexcept override
        {
            if (!entity)
                return false;
            lastArmor    = armor;
            lastArmorCap = armorCap;
            return armor > 0.0f;
        }
        bool IsRevivable(const edict_s* entity) const noexcept override { return entity != nullptr && revivable; }
        void BeginRevive(edict_s* entity, float timeUntilRevive) noexcept override
        {
            if (entity)
                lastReviveTime = timeUntilRevive;
        }
        void EndRevive(edict_s* entity, float timeUntilRevive) noexcept override
        {
            if (entity)
                lastEndReviveTime = timeUntilRevive;
        }
        bool IsMonster(const edict_s* entity) const noexcept override { return entity != nullptr && isMonster; }
        int  Classify(const edict_s* entity) const noexcept override { return entity ? classify : 0; }
        bool BodyTarget(const edict_s* entity, const float posSrc[3], float outTarget[3]) const noexcept override
        {
            if (!entity || !outTarget)
                return false;
            outTarget[0] = posSrc ? posSrc[0] : 0.0f;
            outTarget[1] = posSrc ? posSrc[1] : 0.0f;
            outTarget[2] = (posSrc ? posSrc[2] : 0.0f) + 32.0f;
            return true;
        }
        int IRelationship(const edict_s* entity, const edict_s* other, bool) const noexcept override
        {
            return (entity && other) ? relationship : 0;
        }
        bool FVisible(const edict_s* entity, const edict_s* other, bool) const noexcept override
        {
            return entity != nullptr && other != nullptr;
        }
        bool IsFacing(const edict_s* entity, const entvars_s* pevOther, float) const noexcept override
        {
            return entity != nullptr && pevOther != nullptr;
        }
        int GiveAmmo(edict_s* entity, int amount, const char* name, int, bool) noexcept override
        {
            if (!entity || !name)
                return -1;
            lastAmmoAmount = amount;
            return amount;
        }
        const char* GetMonsterFormattedName(const edict_s* monster) const noexcept override
        {
            return monster ? "Alien Grunt" : "";
        }
        edict_s* GetMonsterEnemy(const edict_s* monster) const noexcept override { return monster ? monsterEnemy : nullptr; }
        void     SetMonsterEnemy(edict_s* monster, edict_s* enemy) noexcept override
        {
            if (monster)
                monsterEnemy = enemy;
        }
        float GetMonsterFieldOfView(const edict_s* monster) const noexcept override { return monster ? monsterFov : 0.0f; }
        void  SetMonsterFieldOfView(edict_s* monster, float fov) noexcept override
        {
            if (monster)
                monsterFov = fov;
        }
        float GetMonsterDistTooFar(const edict_s* monster) const noexcept override { return monster ? monsterDistTooFar : 0.0f; }
        void  SetMonsterDistTooFar(edict_s* monster, float dist) noexcept override
        {
            if (monster)
                monsterDistTooFar = dist;
        }
        float GetMonsterDistLook(const edict_s* monster) const noexcept override { return monster ? monsterDistLook : 0.0f; }
        void  SetMonsterDistLook(edict_s* monster, float dist) noexcept override
        {
            if (monster)
                monsterDistLook = dist;
        }

        edict_s* fakeEdict         = reinterpret_cast<edict_s*>(static_cast<std::uintptr_t>(0x1000));
        bool     isPlayer          = true;
        bool     isAlive           = true;
        bool     revivable         = true;
        bool     isMonster         = true;
        int      classify          = 5;
        int      relationship      = 3;
        int      lastAmmoAmount    = 0;
        edict_s* monsterEnemy      = nullptr;
        float    monsterFov        = 0.5f;
        float    monsterDistTooFar = 1024.0f;
        float    monsterDistLook   = 2048.0f;
        int      precacheCalls     = 0;
        float    lastTraceDamage   = 0.0f;
        int      lastTraceBits     = 0;
        float    lastTraceDir[3]   = {0.0f, 0.0f, 0.0f};
        float    lastDamage        = 0.0f;
        float    lastHealth        = 0.0f;
        int      lastHealthCap     = -1;
        float    lastArmor         = 0.0f;
        int      lastArmorCap      = -1;
        int      lastGib           = -1;
        int      lastUseType       = -1;
        float    lastUseValue      = 0.0f;
        float    lastReviveTime    = -1.0f;
        float    lastEndReviveTime = -1.0f;
    };

    CMockSvenEntityOpExt  opMock;
    ::IBaseInterface*     opRoot = &opMock;
    IGoldSrcEntityOpExt*  opBase = static_cast<IGoldSrcEntityOpExt*>(opRoot);
    ISvenCoopEntityOpExt* opSven = static_cast<ISvenCoopEntityOpExt*>(opRoot);
    CHECK(static_cast<void*>(opRoot) == static_cast<void*>(opBase));
    CHECK(static_cast<void*>(opBase) == static_cast<void*>(opSven));
    CHECK(std::string(goldsrcext::kGoldSrcEntityOpExtInterfaceName) == "GoldSrcServerExt_EntityOp_002");
    CHECK(std::string(goldsrcext::svencoop::kSvenCoopEntityOpExtInterfaceName) == "SvenCoopServerExt_EntityOp_002");

    edict_s* const fakeEnt = opMock.fakeEdict;
    CHECK(opBase->PrivateDataToEdict(nullptr) == nullptr);
    CHECK(opBase->PrivateDataToEdict(&opMock) == fakeEnt);
    CHECK(opBase->IsPlayer(fakeEnt));
    CHECK(opBase->IsAlive(fakeEnt));
    opBase->Precache(fakeEnt);
    CHECK(opMock.precacheCalls == 1);
    const float traceDir[3] = {1.0f, 0.0f, -1.0f};
    int         fakeTrace   = 0;
    opBase->TraceAttack(fakeEnt, nullptr, 12.5f, traceDir, &fakeTrace, 4);
    CHECK(opMock.lastTraceDamage == 12.5f && opMock.lastTraceBits == 4 && opMock.lastTraceDir[0] == 1.0f && opMock.lastTraceDir[2] == -1.0f);
    CHECK(opBase->TakeDamage(fakeEnt, nullptr, nullptr, 15.0f, 0) == 1);
    CHECK(opMock.lastDamage == 15.0f);
    CHECK(opBase->TakeHealth(fakeEnt, 20.0f, 0));
    CHECK(opMock.lastHealth == 20.0f && opMock.lastHealthCap == 0);
    opBase->Killed(fakeEnt, nullptr, 2);
    CHECK(opMock.lastGib == 2);
    CHECK(opBase->Respawn(fakeEnt) == fakeEnt);
    opBase->Use(fakeEnt, fakeEnt, fakeEnt, 3, 1.5f);
    CHECK(opMock.lastUseType == 3 && opMock.lastUseValue == 1.5f);

    CHECK(opSven->TakeHealthCap(fakeEnt, 30.0f, 0, 150));
    CHECK(opMock.lastHealth == 30.0f && opMock.lastHealthCap == 150);
    CHECK(opSven->TakeArmor(fakeEnt, 50.0f, 0, 100));
    CHECK(opMock.lastArmor == 50.0f && opMock.lastArmorCap == 100);
    CHECK(opSven->IsRevivable(fakeEnt));
    opSven->BeginRevive(fakeEnt, 2.5f);
    CHECK(opMock.lastReviveTime == 2.5f);
    opSven->EndRevive(fakeEnt, 0.5f);
    CHECK(opMock.lastEndReviveTime == 0.5f);

    CHECK(opSven->IsMonster(fakeEnt));
    CHECK(opSven->Classify(fakeEnt) == 5);
    const float srcPos[3] = {1.0f, 2.0f, 3.0f};
    float       outPos[3] = {0.0f, 0.0f, 0.0f};
    CHECK(opSven->BodyTarget(fakeEnt, srcPos, outPos) && outPos[2] == 35.0f);
    CHECK(opSven->IRelationship(fakeEnt, fakeEnt, true) == 3);
    CHECK(opSven->FVisible(fakeEnt, fakeEnt, false));
    CHECK(opSven->GiveAmmo(fakeEnt, 30, "762nato", 300, false) == 30 && opMock.lastAmmoAmount == 30);
    CHECK(std::string(opSven->GetMonsterFormattedName(fakeEnt)) == "Alien Grunt");
    opSven->SetMonsterEnemy(fakeEnt, fakeEnt);
    CHECK(opSven->GetMonsterEnemy(fakeEnt) == fakeEnt);
    opSven->SetMonsterFieldOfView(fakeEnt, -1.0f);
    CHECK(opSven->GetMonsterFieldOfView(fakeEnt) == -1.0f);
    opSven->SetMonsterDistTooFar(fakeEnt, 1536.0f);
    CHECK(opSven->GetMonsterDistTooFar(fakeEnt) == 1536.0f);
    opSven->SetMonsterDistLook(fakeEnt, 3072.0f);
    CHECK(opSven->GetMonsterDistLook(fakeEnt) == 3072.0f);

    int              mapInitCalls = 0;
    const HookHandle mapInitH     = asPtr->RegisterMapInitHook(
        [](IHookChain<bool>* chain, void* ud)
        {
            ++(*static_cast<int*>(ud));
            return chain->CallNext();
        },
        &mapInitCalls);
    CHECK(mapInitH != kInvalidHookHandle);
    CHECK(asMock.TriggerMapInit() && mapInitCalls == 1);
    CHECK(asPtr->UnregisterMapInitHook(mapInitH));

    return 0;
}

class CMockPlugin final : public goldsrcext::IGoldSrcPlugin
{
public:
    goldsrcext::PluginLoadResult Load(const goldsrcext::PluginLoadInfo& info) noexcept override
    {
        if (!info.hostFactory || !info.name || !info.directory)
            return goldsrcext::PluginLoadResult::kFailed;

        auto* host = static_cast<goldsrcext::IGoldSrcPluginHost*>(
            info.hostFactory(goldsrcext::kGoldSrcPluginHostInterfaceName, nullptr));
        if (!host)
            return goldsrcext::PluginLoadResult::kFailed;
        if (host->IsDedicatedServer())
            return goldsrcext::PluginLoadResult::kDeclined;

        m_loaded = true;
        return goldsrcext::PluginLoadResult::kLoaded;
    }

    void Unload() noexcept override
    {
        m_loaded = false;
    }

    bool m_loaded = false;
};

class CMockPluginHost final : public goldsrcext::IGoldSrcPluginHost
{
public:
    const char* GetBaseDirectory() const noexcept override
    {
        return "/games/halflife";
    }

    const char* GetGameDirectory() const noexcept override
    {
        return "valve";
    }

    const char* GetBasePluginsDirectory() const noexcept override
    {
        return "/games/halflife/hlnd/plugins";
    }

    const char* GetGamePluginsDirectory() const noexcept override
    {
        return "";
    }

    bool IsDedicatedServer() const noexcept override
    {
        return m_dedicated;
    }

    goldsrcext::InterfaceFactoryFn GetPluginFactory(const char* name) const noexcept override
    {
        return (name && std::string(name) == "Mock") ? m_pluginFactory : nullptr;
    }

    const char* CheckParm(const char* name, const char** value) const noexcept override
    {
        const bool found = name && std::string(name) == "-mock";
        if (value)
            *value = found ? "on" : nullptr;
        return found ? "-mock" : nullptr;
    }

    bool                           m_dedicated     = false;
    goldsrcext::InterfaceFactoryFn m_pluginFactory = nullptr;
};

CMockPluginHost g_mockPluginHost;

void* MockHostFactory(const char* name, int* returnCode)
{
    const bool found = name && std::string(name) == goldsrcext::kGoldSrcPluginHostInterfaceName;
    if (returnCode)
        *returnCode = found ? 0 : 1;
    return found ? static_cast<goldsrcext::IGoldSrcPluginHost*>(&g_mockPluginHost) : nullptr;
}

int TestPluginContract()
{
    using goldsrcext::IGoldSrcPlugin;
    using goldsrcext::IGoldSrcPluginHost;
    using goldsrcext::PluginLoadInfo;
    using goldsrcext::PluginLoadResult;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcPlugin>,
                  "IGoldSrcPlugin must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcPlugin>,
                  "IGoldSrcPlugin must be a pure virtual interface");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcPluginHost>,
                  "IGoldSrcPluginHost must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcPluginHost>,
                  "IGoldSrcPluginHost must be a pure virtual interface");
    static_assert(std::is_standard_layout_v<PluginLoadInfo>,
                  "PluginLoadInfo must be standard layout");
    static_assert(std::is_trivially_copyable_v<PluginLoadInfo>,
                  "PluginLoadInfo must be trivially copyable");
    static_assert(sizeof(PluginLoadInfo) == sizeof(void*) * 3,
                  "PluginLoadInfo must hold exactly three pointers");
    static_assert(sizeof(PluginLoadResult) == sizeof(std::int32_t),
                  "PluginLoadResult must be a 32-bit value");
    // Valve's CreateInterfaceFn as the engine declares it, so the host passes its factories without converting them.
    static_assert(std::is_same_v<goldsrcext::InterfaceFactoryFn, void* (*)(const char*, int*)>,
                  "InterfaceFactoryFn must return void*");

    CHECK(std::string(goldsrcext::kGoldSrcPluginInterfaceName) == "GoldSrcExtPlugin_002");
    CHECK(std::string(goldsrcext::kGoldSrcPluginHostInterfaceName) == "GoldSrcExtPluginHost_003");

    CMockPlugin       plugin;
    ::IBaseInterface* pluginBase = &plugin;
    auto*             pluginPtr  = static_cast<IGoldSrcPlugin*>(pluginBase);
    CHECK(static_cast<void*>(pluginBase) == static_cast<void*>(pluginPtr));

    ::IBaseInterface* hostBase = &g_mockPluginHost;
    auto*             hostPtr  = static_cast<IGoldSrcPluginHost*>(hostBase);
    CHECK(static_cast<void*>(hostBase) == static_cast<void*>(hostPtr));
    CHECK(std::string(hostPtr->GetBaseDirectory()) == "/games/halflife");
    CHECK(std::string(hostPtr->GetGameDirectory()) == "valve");
    CHECK(std::string(hostPtr->GetBasePluginsDirectory()) == "/games/halflife/hlnd/plugins");
    CHECK(std::string(hostPtr->GetGamePluginsDirectory()).empty());
    CHECK(hostPtr->GetPluginFactory("Mock") == nullptr);
    CHECK(hostPtr->GetPluginFactory(nullptr) == nullptr);

    // PluginHost_003: a parameter of the command line and the value after it.
    const char* value = "unset";
    CHECK(std::string(hostPtr->CheckParm("-mock", &value)) == "-mock");
    CHECK(std::string(value) == "on");
    CHECK(hostPtr->CheckParm("-other", &value) == nullptr);
    CHECK(value == nullptr);
    CHECK(hostPtr->CheckParm(nullptr) == nullptr);

    // Incomplete load info is a failure, not a crash.
    PluginLoadInfo info;
    CHECK(pluginPtr->Load(info) == PluginLoadResult::kFailed);

    info.hostFactory = &MockHostFactory;
    info.name        = "Mock";
    info.directory   = "/games/halflife/hlnd/plugins/Mock";

    // A plugin can decline to run in a host it has no use in.
    g_mockPluginHost.m_dedicated = true;
    CHECK(pluginPtr->Load(info) == PluginLoadResult::kDeclined);
    CHECK(!plugin.m_loaded);

    g_mockPluginHost.m_dedicated = false;
    CHECK(pluginPtr->Load(info) == PluginLoadResult::kLoaded);
    CHECK(plugin.m_loaded);

    pluginPtr->Unload();
    CHECK(!plugin.m_loaded);

    int returnCode = 0;
    CHECK(MockHostFactory("Unknown_001", &returnCode) == nullptr);
    CHECK(returnCode != 0);

    return 0;
}

// HUD_TempEntUpdate's hook passes the engine's functions through the chain: arguments of function pointer type reach
// the original unchanged, and a hook may replace one.
using TempEntAddFn   = int (*)(cl_entity_s*);
using TempEntSoundFn = void (*)(tempent_s*, float);

int g_tempEntAdds = 0;

int CountTempEntAdd(cl_entity_s* /*entity*/)
{
    return ++g_tempEntAdds;
}

int ReplacementTempEntAdd(cl_entity_s* /*entity*/)
{
    return -1;
}

void IgnoreTempEntSound(tempent_s* /*tempEntity*/, float /*damp*/)
{
}

void TempEntUpdateOriginal(double /*frametime*/, double /*clientTime*/, double /*gravity*/, tempent_s** /*ppFree*/, tempent_s** /*ppActive*/, TempEntAddFn pfnAdd, TempEntSoundFn /*pfnSound*/)
{
    pfnAdd(nullptr);
}

void ReplaceTempEntAddCallback(IHookChain<void, double, double, double, tempent_s**, tempent_s**, TempEntAddFn, TempEntSoundFn>* chain,
                               void* /*userData*/,
                               double         frametime,
                               double         clientTime,
                               double         gravity,
                               tempent_s**    ppFree,
                               tempent_s**    ppActive,
                               TempEntAddFn   pfnAdd,
                               TempEntSoundFn pfnSound)
{
    chain->CallNext(frametime, clientTime, gravity, ppFree, ppActive, pfnAdd == &CountTempEntAdd ? &ReplacementTempEntAdd : pfnAdd, pfnSound);
}

// The Protobuf messaging services of both sides and the game DLL's engine factory.
int TestProtobufContracts()
{
    using goldsrcext::IGoldSrcProtobufExt;
    using goldsrcext::IGoldSrcServerEngineFactory;
    using goldsrcext::ProtobufRecordFlags;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcServerEngineFactory>,
                  "IGoldSrcServerEngineFactory must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcServerEngineFactory>,
                  "IGoldSrcServerEngineFactory must be a pure virtual interface");
    static_assert(noexcept(std::declval<IGoldSrcServerEngineFactory&>().SetEngineFactory(nullptr)),
                  "SetEngineFactory must not throw: the engine calls it while it loads the game DLL");

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcProtobufExt>,
                  "IGoldSrcProtobufExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcProtobufExt>,
                  "IGoldSrcProtobufExt must be a pure virtual interface");
    static_assert(goldsrcext::kProtobufMaxMessageNameBytes == 127, "Protocol names take at most 127 bytes");
    static_assert(sizeof(goldsrcext::ProtobufHandle) == sizeof(std::uint64_t),
                  "ProtobufHandle must be a 64-bit value");
    static_assert(sizeof(ProtobufRecordFlags) == sizeof(std::uint32_t),
                  "ProtobufRecordFlags must be a 32-bit value");
    static_assert(std::is_same_v<decltype(&IGoldSrcProtobufExt::RegisterSender),
                                 goldsrcext::ProtobufHandle (IGoldSrcProtobufExt::*)(std::uint16_t, const char*, std::uint32_t, std::uint32_t) noexcept>,
                  "RegisterSender takes the name after the ID and must not throw");
    static_assert(std::is_same_v<decltype(&IGoldSrcProtobufExt::RegisterReceiver),
                                 goldsrcext::ProtobufHandle (IGoldSrcProtobufExt::*)(std::uint16_t, const char*, std::uint32_t, std::uint32_t, goldsrcext::ProtobufReceiverOptions,
                                                                                     goldsrcext::ProtobufValidateFn, goldsrcext::ProtobufReceiveFn, void*) noexcept>,
                  "RegisterReceiver takes its options after maxPayloadBytes and must not throw");
    static_assert(noexcept(std::declval<IGoldSrcProtobufExt&>().Unregister(0)),
                  "Unregister must not throw");
    static_assert(std::is_same_v<decltype(&IGoldSrcProtobufExt::GetPeerReceiver),
                                 bool (IGoldSrcProtobufExt::*)(std::int32_t, std::uint16_t, const char*, ProtobufRecordFlags, std::uint32_t*) const noexcept>,
                  "GetPeerReceiver reports the peer's payload limit through a pointer and must not throw");
    static_assert(std::is_same_v<decltype(&IGoldSrcProtobufExt::Send),
                                 bool (IGoldSrcProtobufExt::*)(goldsrcext::ProtobufHandle, std::int32_t, ProtobufRecordFlags,
                                                               const std::uint8_t*, std::uint32_t)>,
                  "Send may abort the host frame, so it is not noexcept");

    // The record bits are part of the frozen contract.
    static_assert(goldsrcext::kProtobufRecordReliableGame == 1u << 0, "kProtobufRecordReliableGame is bit 0");
    static_assert(goldsrcext::kProtobufRecordRealtimeGame == 1u << 1, "kProtobufRecordRealtimeGame is bit 1");
    static_assert(goldsrcext::kProtobufRecordRealtimeEvents == 1u << 2, "kProtobufRecordRealtimeEvents is bit 2");
    static_assert(goldsrcext::kProtobufRecordAll == (goldsrcext::kProtobufRecordReliableGame | goldsrcext::kProtobufRecordRealtimeGame | goldsrcext::kProtobufRecordRealtimeEvents),
                  "kProtobufRecordAll combines every record");

    // Receiver options are a separate set of bits, never a record.
    static_assert(sizeof(goldsrcext::ProtobufReceiverOptions) == sizeof(std::uint32_t),
                  "ProtobufReceiverOptions must be a 32-bit value");
    static_assert(goldsrcext::kProtobufReceiverOptionsNone == 0, "kProtobufReceiverOptionsNone is zero");
    static_assert(goldsrcext::kProtobufReceiverExcludeFromDemo == 1u << 0, "kProtobufReceiverExcludeFromDemo is bit 0");

    CHECK(std::string(goldsrcext::kGoldSrcServerEngineFactoryInterfaceName) == "GoldSrcServerDll_EngineFactory_001");

    // The Lane 1 object additions of _005: phase bits, 32-bit enums and frozen method signatures.
    static_assert(goldsrcext::kProtobufObjectPhaseSignon == 1u << 0, "kProtobufObjectPhaseSignon is bit 0");
    static_assert(goldsrcext::kProtobufObjectPhaseActive == 1u << 1, "kProtobufObjectPhaseActive is bit 1");
    static_assert(goldsrcext::kProtobufObjectPhaseAll == (goldsrcext::kProtobufObjectPhaseSignon | goldsrcext::kProtobufObjectPhaseActive),
                  "kProtobufObjectPhaseAll combines every phase");
    static_assert(sizeof(goldsrcext::ProtobufObjectSendResult) == sizeof(std::uint32_t),
                  "ProtobufObjectSendResult must be a 32-bit value");
    static_assert(sizeof(goldsrcext::ProtobufObjectStatus) == sizeof(std::uint32_t),
                  "ProtobufObjectStatus must be a 32-bit value");
    static_assert(sizeof(goldsrcext::ProtobufObjectDelivery) == sizeof(std::uint32_t),
                  "ProtobufObjectDelivery must be a 32-bit value");

    using Ext                    = goldsrcext::IGoldSrcProtobufExt;
    using Handle                 = goldsrcext::ProtobufHandle;
    using RegisterObjectSenderFn = Handle (Ext::*)(
        std::uint16_t,
        const char*,
        std::uint32_t,
        std::uint32_t,
        goldsrcext::ProtobufObjectStatusFn,
        void*) noexcept;
    using RegisterObjectReceiverFn = Handle (Ext::*)(
        std::uint16_t,
        const char*,
        std::uint32_t,
        std::uint32_t,
        goldsrcext::ProtobufObjectDelivery,
        goldsrcext::ProtobufValidateFn,
        goldsrcext::ProtobufObjectReceiveFn,
        goldsrcext::ProtobufObjectStatusFn,
        void*) noexcept;
    using GetPeerObjectReceiverFn = bool (Ext::*)(std::int32_t, std::uint16_t, const char*, std::uint32_t*) const noexcept;
    using SendObjectFn            = goldsrcext::ProtobufObjectSendResult (Ext::*)(
        Handle,
        std::int32_t,
        const std::uint8_t*,
        std::uint32_t,
        std::uint32_t*) noexcept;
    using ObjectControlFn = bool (Ext::*)(Handle, std::int32_t, std::uint32_t) noexcept;
    using Blob            = goldsrcext::IGoldSrcDataBlob;
    using Writer          = goldsrcext::IGoldSrcMutableDataBlob;
    using Factory         = goldsrcext::IGoldSrcDataBlobFactory;
    using SendBlobFn      = goldsrcext::ProtobufObjectSendResult (Ext::*)(Handle, std::int32_t, Blob*, std::uint32_t*) noexcept;
    using CreateFn        = bool (Factory::*)(std::uint32_t, Writer**) noexcept;
    using CopyFn          = bool (Factory::*)(const void*, std::uint32_t, Blob**) noexcept;
    static_assert(std::is_abstract_v<Factory> && std::is_base_of_v<::IBaseInterface, Factory>, "IGoldSrcDataBlobFactory is an IBaseInterface");
    static_assert(std::is_abstract_v<Blob> && std::is_base_of_v<::IBaseInterface, Blob>, "IGoldSrcDataBlob is an IBaseInterface");
    static_assert(std::is_base_of_v<Blob, Writer> && !std::is_destructible_v<Writer> && !std::is_destructible_v<Blob>, "blobs are released, never deleted by callers");
    static_assert(std::is_same_v<decltype(&Blob::AddRef), void (Blob::*)() noexcept>, "AddRef signature is frozen");
    static_assert(std::is_same_v<decltype(&Blob::Release), void (Blob::*)() noexcept>, "Release signature is frozen");
    static_assert(std::is_same_v<decltype(&Blob::GetSize), std::uint32_t (Blob::*)() const noexcept>, "GetSize signature is frozen");
    static_assert(std::is_same_v<decltype(&Blob::GetConstDataPtr), const void* (Blob::*)() const noexcept>, "GetConstDataPtr signature is frozen");
    static_assert(std::is_same_v<decltype(&Blob::IsSealed), bool (Blob::*)() const noexcept>, "IsSealed signature is frozen");
    static_assert(std::is_same_v<decltype(&Writer::GetDataPtr), void* (Writer::*)() noexcept>, "GetDataPtr signature is frozen");
    static_assert(std::is_same_v<decltype(&Writer::Seal), void (Writer::*)() noexcept>, "Seal signature is frozen");
    static_assert(std::is_same_v<decltype(&Factory::Create), CreateFn>, "Create signature is frozen");
    static_assert(std::is_same_v<decltype(&Factory::CreateCopy), CopyFn>, "CreateCopy signature is frozen");
    static_assert(std::is_same_v<decltype(&Ext::SendObjectBlob), SendBlobFn>, "SendObjectBlob signature is frozen");
    static_assert(std::is_same_v<decltype(&Ext::RegisterObjectSender), RegisterObjectSenderFn>, "RegisterObjectSender signature is frozen");
    static_assert(std::is_same_v<decltype(&Ext::RegisterObjectReceiver), RegisterObjectReceiverFn>, "RegisterObjectReceiver signature is frozen");
    static_assert(std::is_same_v<decltype(&Ext::GetPeerObjectReceiver), GetPeerObjectReceiverFn>, "GetPeerObjectReceiver signature is frozen");
    static_assert(std::is_same_v<decltype(&Ext::SendObject), SendObjectFn>, "SendObject signature is frozen");
    static_assert(std::is_same_v<decltype(&Ext::CancelObject), ObjectControlFn>, "CancelObject signature is frozen");
    static_assert(std::is_same_v<decltype(&Ext::AwaitObject), ObjectControlFn>, "AwaitObject signature is frozen");

    CHECK(std::string(goldsrcext::kGoldSrcDataBlobFactoryInterfaceName) == "GoldSrcDataBlobFactory_001");
    CHECK(std::string(goldsrcext::kGoldSrcClientProtobufExtInterfaceName) == "GoldSrcClientExt_Protobuf_006");
    CHECK(std::string(goldsrcext::kGoldSrcServerProtobufExtInterfaceName) == "GoldSrcServerExt_Protobuf_006");
    return 0;
}

int TestFunctionPointerArguments()
{
    CHookChainHost<void, double, double, double, tempent_s**, tempent_s**, TempEntAddFn, TempEntSoundFn> host;

    host.InvokeWithOriginal(&TempEntUpdateOriginal, 0.0, 0.0, 0.0, nullptr, nullptr, &CountTempEntAdd, &IgnoreTempEntSound);
    CHECK(g_tempEntAdds == 1);

    const HookHandle handle = host.Register(&ReplaceTempEntAddCallback, nullptr);
    CHECK(handle != kInvalidHookHandle);

    host.InvokeWithOriginal(&TempEntUpdateOriginal, 0.0, 0.0, 0.0, nullptr, nullptr, &CountTempEntAdd, &IgnoreTempEntSound);
    CHECK(g_tempEntAdds == 1);

    CHECK(host.Unregister(handle));
    host.InvokeWithOriginal(&TempEntUpdateOriginal, 0.0, 0.0, 0.0, nullptr, nullptr, &CountTempEntAdd, &IgnoreTempEntSound);
    CHECK(g_tempEntAdds == 2);
    return 0;
}

// The prediction data as far as the test needs it: the client DLL copies the predicted weapons into the received ones,
// and a hook after CallNext sees them.
struct weapon_data_s
{
    int m_iId;
};

constexpr int s_PredictedWeapon = 7;

void TxferPredictionDataOriginal(entity_state_s* /*ps*/, const entity_state_s* /*pps*/, clientdata_s* /*pcd*/, const clientdata_s* /*ppcd*/, weapon_data_s* wd, const weapon_data_s* pwd)
{
    wd[s_PredictedWeapon].m_iId = pwd[s_PredictedWeapon].m_iId;
}

int g_txferSeenWeapon = 0;

void ObserveTxferCallback(IHookChain<void, entity_state_s*, const entity_state_s*, clientdata_s*, const clientdata_s*, weapon_data_s*, const weapon_data_s*>* chain,
                          void* /*userData*/,
                          entity_state_s*       ps,
                          const entity_state_s* pps,
                          clientdata_s*         pcd,
                          const clientdata_s*   ppcd,
                          weapon_data_s*        wd,
                          const weapon_data_s*  pwd)
{
    chain->CallNext(ps, pps, pcd, ppcd, wd, pwd);
    g_txferSeenWeapon = wd[s_PredictedWeapon].m_iId;
}

int TestTxferPredictionDataHook()
{
    CHookChainHost<void, entity_state_s*, const entity_state_s*, clientdata_s*, const clientdata_s*, weapon_data_s*, const weapon_data_s*> host;

    weapon_data_s received[s_PredictedWeapon + 1]  = {};
    weapon_data_s predicted[s_PredictedWeapon + 1] = {};

    predicted[s_PredictedWeapon].m_iId = s_PredictedWeapon;

    const HookHandle handle = host.Register(&ObserveTxferCallback, nullptr);
    CHECK(handle != kInvalidHookHandle);

    host.InvokeWithOriginal(&TxferPredictionDataOriginal, nullptr, nullptr, nullptr, nullptr, received, predicted);
    CHECK(received[s_PredictedWeapon].m_iId == s_PredictedWeapon);
    CHECK(g_txferSeenWeapon == s_PredictedWeapon);
    CHECK(host.Unregister(handle));
    return 0;
}

int TestClientUIContracts()
{
    using goldsrcext::IGoldSrcBaseUIExt;
    using goldsrcext::IGoldSrcClientDllExt;
    using goldsrcext::IGoldSrcClientVGUIExt;
    using goldsrcext::IGoldSrcCommandExt;
    using goldsrcext::IGoldSrcGameUIExt;
    using goldsrcext::IGoldSrcInputCaptureExt;
    using goldsrcext::IGoldSrcRenderSessionExt;
    using goldsrcext::IGoldSrcUserMessageExt;
    using goldsrcext::RenderSessionEvent;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcBaseUIExt>,
                  "IGoldSrcBaseUIExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcBaseUIExt>,
                  "IGoldSrcBaseUIExt must be a pure virtual interface");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcClientDllExt>,
                  "IGoldSrcClientDllExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcClientDllExt>,
                  "IGoldSrcClientDllExt must be a pure virtual interface");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcUserMessageExt>,
                  "IGoldSrcUserMessageExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcUserMessageExt>,
                  "IGoldSrcUserMessageExt must be a pure virtual interface");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcGameUIExt>,
                  "IGoldSrcGameUIExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcGameUIExt>,
                  "IGoldSrcGameUIExt must be a pure virtual interface");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcClientVGUIExt>,
                  "IGoldSrcClientVGUIExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcClientVGUIExt>,
                  "IGoldSrcClientVGUIExt must be a pure virtual interface");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcInputCaptureExt>,
                  "IGoldSrcInputCaptureExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcInputCaptureExt>,
                  "IGoldSrcInputCaptureExt must be a pure virtual interface");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcRenderSessionExt>,
                  "IGoldSrcRenderSessionExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcRenderSessionExt>,
                  "IGoldSrcRenderSessionExt must be a pure virtual interface");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcCommandExt>,
                  "IGoldSrcCommandExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcCommandExt>,
                  "IGoldSrcCommandExt must be a pure virtual interface");
    static_assert(sizeof(goldsrcext::InputCaptureHandle) == sizeof(std::uint64_t),
                  "InputCaptureHandle must be a 64-bit value");
    static_assert(goldsrcext::kInputCaptureAll == (goldsrcext::kInputCaptureMouse | goldsrcext::kInputCaptureKeyboard),
                  "kInputCaptureAll must name every capture flag");
    static_assert(sizeof(RenderSessionEvent) == sizeof(std::int32_t),
                  "RenderSessionEvent must be a 32-bit value");

    CHECK(std::string(goldsrcext::kGoldSrcRenderSessionExtInterfaceName) == "GoldSrcClientExt_RenderSession_002");
    CHECK(std::string(goldsrcext::kGoldSrcClientDllExtInterfaceName) == "GoldSrcClientExt_ClientDll_007");
    CHECK(std::string(goldsrcext::kGoldSrcUserMessageExtInterfaceName) == "GoldSrcClientExt_UserMessage_003");
    static_assert(std::is_same_v<goldsrcext::UserMessageInfoFn, void (*)(void*, const char*, std::int32_t, std::int32_t) noexcept>,
                  "UserMessageInfoFn must take the user data, the name, the number and the size");

    // The native HUD: the engine's service for plugins and what a client DLL provides for it.
    using goldsrcext::IGoldSrcClientNativeHud;
    using goldsrcext::IGoldSrcNativeHudExt;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcNativeHudExt>,
                  "IGoldSrcNativeHudExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcNativeHudExt>,
                  "IGoldSrcNativeHudExt must be a pure virtual interface");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcClientNativeHud>,
                  "IGoldSrcClientNativeHud must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcClientNativeHud>,
                  "IGoldSrcClientNativeHud must be a pure virtual interface");
    static_assert(sizeof(goldsrcext::NativeHudSuppressionHandle) == sizeof(std::uint64_t),
                  "NativeHudSuppressionHandle must be a 64-bit value");
    static_assert(goldsrcext::kNativeHudAll == (1u << 13) - 1,
                  "kNativeHudAll must name every native HUD element and nothing else");

    CHECK(std::string(goldsrcext::kGoldSrcNativeHudExtInterfaceName) == "GoldSrcClientExt_NativeHud_001");
    CHECK(std::string(goldsrcext::kGoldSrcClientNativeHudInterfaceName) == "GoldSrcClientDll_NativeHud_001");

    // The client DLL's VGUI menus: the hook plugins register and the dispatch the client DLL calls.
    using goldsrcext::IGoldSrcVGUIMenuExt;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcVGUIMenuExt>,
                  "IGoldSrcVGUIMenuExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcVGUIMenuExt>,
                  "IGoldSrcVGUIMenuExt must be a pure virtual interface");
    static_assert(noexcept(std::declval<IGoldSrcVGUIMenuExt&>().ShowVGUIMenu(0, nullptr)),
                  "ShowVGUIMenu must not abort: the client DLL calls it");

    CHECK(std::string(goldsrcext::kGoldSrcVGUIMenuExtInterfaceName) == "GoldSrcClientExt_VGUIMenu_001");

    // The engine's factory, which the engine hands a client DLL that provides IGoldSrcClientEngineFactory.
    using goldsrcext::IGoldSrcClientEngineFactory;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcClientEngineFactory>,
                  "IGoldSrcClientEngineFactory must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcClientEngineFactory>,
                  "IGoldSrcClientEngineFactory must be a pure virtual interface");
    static_assert(std::is_same_v<goldsrcext::EngineFactoryFn, void* (*)(const char*, int*)>,
                  "EngineFactoryFn must have the signature of Valve's CreateInterfaceFn");
    static_assert(noexcept(std::declval<IGoldSrcClientEngineFactory&>().SetEngineFactory(nullptr)),
                  "SetEngineFactory must not throw: the engine calls it while it loads the client DLL");

    CHECK(std::string(goldsrcext::kGoldSrcClientEngineFactoryInterfaceName) == "GoldSrcClientDll_EngineFactory_001");

    // The voice controls of a plugin's voice settings, numbered as HLSDK's VoiceTweakControl.
    using goldsrcext::IGoldSrcVoiceTweakExt;
    using goldsrcext::VoiceTweakControl;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcVoiceTweakExt>,
                  "IGoldSrcVoiceTweakExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcVoiceTweakExt>,
                  "IGoldSrcVoiceTweakExt must be a pure virtual interface");
    static_assert(sizeof(VoiceTweakControl) == sizeof(std::uint32_t),
                  "VoiceTweakControl must be a 32-bit value");
    static_assert(static_cast<std::uint32_t>(VoiceTweakControl::MicrophoneVolume) == 0 &&
                      static_cast<std::uint32_t>(VoiceTweakControl::OtherSpeakerScale) == 1 &&
                      static_cast<std::uint32_t>(VoiceTweakControl::MicBoost) == 2,
                  "VoiceTweakControl must number the controls as HLSDK's VoiceTweakControl");

    CHECK(std::string(goldsrcext::kGoldSrcVoiceTweakExtInterfaceName) == "GoldSrcClientExt_VoiceTweak_002");

    // The scene views, and the main camera the engine passes to their callbacks across the module boundary.
    using goldsrcext::IGoldSrcSceneViewExt;
    using goldsrcext::SceneViewMainCamera;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcSceneViewExt>,
                  "IGoldSrcSceneViewExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcSceneViewExt>,
                  "IGoldSrcSceneViewExt must be a pure virtual interface");
    static_assert(std::is_standard_layout_v<SceneViewMainCamera> && std::is_trivially_copyable_v<SceneViewMainCamera>,
                  "SceneViewMainCamera must be plain data");

    CHECK(std::string(goldsrcext::kGoldSrcSceneViewExtInterfaceName) == "GoldSrcClientExt_SceneView_002");

    // The GameUI: hooks around the engine's calls into IGameUI and IGameConsole, and the suppression of its panels.
    using goldsrcext::IGoldSrcGameConsoleExt;
    using goldsrcext::IGoldSrcNativeGameUIExt;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcGameConsoleExt>,
                  "IGoldSrcGameConsoleExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcGameConsoleExt>,
                  "IGoldSrcGameConsoleExt must be a pure virtual interface");
    static_assert(std::is_same_v<goldsrcext::GameConsoleHistoryFn,
                                 void (*)(void*, goldsrcext::GameConsoleTextKind, const char*) noexcept>,
                  "GameConsoleHistoryFn must keep its published signature");
    static_assert(static_cast<std::int32_t>(goldsrcext::GameConsoleTextKind::kDPrintf) == 1,
                  "GameConsoleTextKind values are part of the ABI");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcNativeGameUIExt>,
                  "IGoldSrcNativeGameUIExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcNativeGameUIExt>,
                  "IGoldSrcNativeGameUIExt must be a pure virtual interface");
    static_assert(sizeof(goldsrcext::NativeGameUISuppressionHandle) == sizeof(std::uint64_t),
                  "NativeGameUISuppressionHandle must be a 64-bit value");

    CHECK(std::string(goldsrcext::kGoldSrcBaseUIExtInterfaceName) == "GoldSrcClientExt_BaseUI_004");
    CHECK(std::string(goldsrcext::kGoldSrcGameUIExtInterfaceName) == "GoldSrcClientExt_GameUI_003");
    CHECK(std::string(goldsrcext::kGoldSrcGameConsoleExtInterfaceName) == "GoldSrcClientExt_GameConsole_003");
    CHECK(std::string(goldsrcext::kGoldSrcNativeGameUIExtInterfaceName) == "GoldSrcClientExt_NativeGameUI_002");

    // Standalone views: plain data crosses the interface, and the draw interface lives only inside its callback.
    using goldsrcext::IGoldSrcStandaloneViewDraw;
    using goldsrcext::IGoldSrcStandaloneViewExt;
    using goldsrcext::StandaloneStudioModelDraw;
    using goldsrcext::StandaloneViewCamera;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcStandaloneViewExt>,
                  "IGoldSrcStandaloneViewExt must derive from ::IBaseInterface");
    static_assert(std::is_abstract_v<IGoldSrcStandaloneViewExt>,
                  "IGoldSrcStandaloneViewExt must be a pure virtual interface");
    static_assert(std::is_abstract_v<IGoldSrcStandaloneViewDraw> && !std::is_destructible_v<IGoldSrcStandaloneViewDraw>,
                  "IGoldSrcStandaloneViewDraw must be a pure virtual interface a plugin cannot destroy");
    static_assert(std::is_standard_layout_v<StandaloneViewCamera> && std::is_trivially_copyable_v<StandaloneViewCamera>,
                  "StandaloneViewCamera must be plain data");
    static_assert(std::is_standard_layout_v<StandaloneStudioModelDraw> && std::is_trivially_copyable_v<StandaloneStudioModelDraw>,
                  "StandaloneStudioModelDraw must be plain data");
    static_assert(std::is_standard_layout_v<goldsrcext::StandaloneViewCreateInfo> && std::is_trivially_copyable_v<goldsrcext::StandaloneViewCreateInfo>,
                  "StandaloneViewCreateInfo must be plain data");
    static_assert(sizeof(goldsrcext::StandaloneRenderPipeline) == sizeof(std::uint32_t) &&
                      sizeof(goldsrcext::StandalonePathTracingMode) == sizeof(std::uint32_t) &&
                      sizeof(goldsrcext::StandaloneReconstruction) == sizeof(std::uint32_t) &&
                      sizeof(goldsrcext::StandaloneReconstructionQuality) == sizeof(std::uint32_t) &&
                      sizeof(goldsrcext::StandaloneTargetAlpha) == sizeof(std::uint32_t),
                  "The standalone view quality tier enums must be 32-bit values");
    static_assert(std::is_standard_layout_v<goldsrcext::StandaloneViewQualityTier> && std::is_trivially_copyable_v<goldsrcext::StandaloneViewQualityTier>,
                  "StandaloneViewQualityTier must be plain data");
    static_assert(sizeof(goldsrcext::StandaloneViewHandle) == sizeof(std::uint64_t) &&
                      sizeof(goldsrcext::StandaloneStudioModelHandle) == sizeof(std::uint64_t),
                  "Standalone view and model handles must be 64-bit values");
    static_assert(std::is_same_v<goldsrcext::StandaloneViewSetupFn, bool (*)(void*, StandaloneViewCamera*) noexcept> &&
                      std::is_same_v<goldsrcext::StandaloneViewDrawFn, void (*)(void*, IGoldSrcStandaloneViewDraw*) noexcept>,
                  "The standalone view callbacks must keep their published signatures");

    CHECK(std::string(goldsrcext::kGoldSrcStandaloneViewExtInterfaceName) == "GoldSrcClientExt_StandaloneView_005");

    // The options dialog: GameUI lends the dialog and its pages to the hooks, which add their pages after GameUI's.
    using goldsrcext::IGoldSrcOptionsDialog;
    using goldsrcext::IGoldSrcOptionsDialogExt;
    using goldsrcext::IGoldSrcOptionsPage;
    using goldsrcext::OptionsCheckItemDesc;
    using goldsrcext::OptionsComboItemDesc;
    using goldsrcext::OptionsItemHandle;
    using goldsrcext::OptionsPageDesc;
    using goldsrcext::OptionsSliderItemDesc;
    using goldsrcext::OptionsTextItemDesc;

    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcOptionsDialogExt> && std::is_abstract_v<IGoldSrcOptionsDialogExt>,
                  "IGoldSrcOptionsDialogExt must be a pure virtual interface deriving from ::IBaseInterface");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcOptionsDialog> && std::is_abstract_v<IGoldSrcOptionsDialog>,
                  "IGoldSrcOptionsDialog must be a pure virtual interface deriving from ::IBaseInterface");
    static_assert(std::is_base_of_v<::IBaseInterface, IGoldSrcOptionsPage> && std::is_abstract_v<IGoldSrcOptionsPage>,
                  "IGoldSrcOptionsPage must be a pure virtual interface deriving from ::IBaseInterface");
    static_assert(std::is_standard_layout_v<OptionsPageDesc> && std::is_trivially_copyable_v<OptionsPageDesc>,
                  "OptionsPageDesc must be plain data");
    static_assert(std::is_standard_layout_v<goldsrcext::OptionsItemDesc> && std::is_trivially_copyable_v<goldsrcext::OptionsItemDesc> &&
                      std::is_standard_layout_v<OptionsCheckItemDesc> && std::is_trivially_copyable_v<OptionsCheckItemDesc> &&
                      std::is_standard_layout_v<OptionsComboItemDesc> && std::is_trivially_copyable_v<OptionsComboItemDesc> &&
                      std::is_standard_layout_v<OptionsSliderItemDesc> && std::is_trivially_copyable_v<OptionsSliderItemDesc> &&
                      std::is_standard_layout_v<OptionsTextItemDesc> && std::is_trivially_copyable_v<OptionsTextItemDesc>,
                  "The options item descriptions must be plain data");
    static_assert(sizeof(OptionsItemHandle) == sizeof(std::uint64_t), "Options item handles must be 64-bit values");
    static_assert(std::is_same_v<goldsrcext::OptionsPageApplyFn, goldsrcext::OptionsPageApplyResult (*)(void*, IGoldSrcOptionsPage*) noexcept>,
                  "OptionsPageApplyFn must keep its published signature");
    static_assert(std::is_same_v<goldsrcext::OptionsPageNeedsRestartFn, bool (*)(void*, IGoldSrcOptionsPage*) noexcept>,
                  "OptionsPageNeedsRestartFn must keep its published signature");
    static_assert(std::is_same_v<std::underlying_type_t<goldsrcext::OptionsPageApplyResult>, std::uint32_t> &&
                      static_cast<std::uint32_t>(goldsrcext::OptionsPageApplyResult::Failed) == 0 &&
                      static_cast<std::uint32_t>(goldsrcext::OptionsPageApplyResult::Applied) == 1 &&
                      static_cast<std::uint32_t>(goldsrcext::OptionsPageApplyResult::Restart) == 2,
                  "OptionsPageApplyResult must keep its published values");

    CHECK(std::string(goldsrcext::kGoldSrcOptionsDialogExtInterfaceName) == "GoldSrcClientExt_OptionsDialog_004");

    // A dialog that records its pages' titles in order, and one page lent for each.
    class CRecordingPage final : public IGoldSrcOptionsPage
    {
    public:
        OptionsItemHandle AddCheckItem(const OptionsCheckItemDesc&) noexcept override
        {
            return ++lastItem;
        }

        OptionsItemHandle AddComboItem(const OptionsComboItemDesc&) noexcept override
        {
            return ++lastItem;
        }

        OptionsItemHandle AddSliderItem(const OptionsSliderItemDesc&) noexcept override
        {
            return ++lastItem;
        }

        OptionsItemHandle AddTextItem(const OptionsTextItemDesc&) noexcept override
        {
            return ++lastItem;
        }

        bool IsItemChecked(OptionsItemHandle) noexcept override
        {
            return false;
        }

        bool GetItemSelection(OptionsItemHandle, std::uint32_t*) noexcept override
        {
            return false;
        }

        bool GetItemValue(OptionsItemHandle, float*) noexcept override
        {
            return false;
        }

        bool GetItemText(OptionsItemHandle, char*, std::uint32_t) noexcept override
        {
            return false;
        }

        OptionsItemHandle lastItem = goldsrcext::kInvalidOptionsItemHandle;
    };

    class CRecordingDialog final : public IGoldSrcOptionsDialog
    {
    public:
        IGoldSrcOptionsPage* AddPage(const OptionsPageDesc& desc) noexcept override
        {
            if (!desc.title || !desc.apply)
                return nullptr;

            titles += desc.title;
            titles += ';';
            return &page;
        }

        std::string    titles;
        CRecordingPage page;
    };

    static constexpr goldsrcext::OptionsPageApplyFn pfnApply = [](void*, IGoldSrcOptionsPage*) noexcept -> goldsrcext::OptionsPageApplyResult
    {
        return goldsrcext::OptionsPageApplyResult::Applied;
    };

    CHookChainHost<void, IGoldSrcOptionsDialog*> addPages(
        [](IGoldSrcOptionsDialog* dialog)
        {
            OptionsPageDesc native;

            native.title = "#GameUI_Video";
            native.apply = pfnApply;
            dialog->AddPage(native);
        });

    // What the plugin's hook got back from AddPage: a page for its page, none for a page without an apply callback.
    struct PageResults
    {
        bool bPluginPage   = false;
        bool bRejectedPage = false;
    };

    PageResults pageResults;

    const HookHandle pagesHandle = addPages.Register(
        [](IHookChain<void, IGoldSrcOptionsDialog*>* chain, void* userData, IGoldSrcOptionsDialog* dialog)
        {
            auto* results = static_cast<PageResults*>(userData);

            chain->CallNext(dialog);

            OptionsPageDesc plugin;

            plugin.title         = "RmlUI";
            plugin.apply         = pfnApply;
            results->bPluginPage = dialog->AddPage(plugin) != nullptr;

            OptionsPageDesc withoutApply;

            withoutApply.title     = "None";
            results->bRejectedPage = dialog->AddPage(withoutApply) == nullptr;
        },
        &pageResults);

    CRecordingDialog dialog;

    CHECK(pagesHandle != kInvalidHookHandle);
    addPages.Invoke(&dialog);
    CHECK(dialog.titles == "#GameUI_Video;RmlUI;");
    CHECK(pageResults.bPluginPage);
    CHECK(pageResults.bRejectedPage);

    // A Key_Event hook keeps a key from the game by reporting it handled without the original.
    struct KeyState
    {
        int blockedKey = 0;
        int seenKeys   = 0;
    };

    CHookChainHost<int, int, int, const char*> keyEvent(
        [](int, int, const char*) -> int
        {
            return 0;
        });

    KeyState state{'w', 0};

    const HookHandle handle = keyEvent.Register(
        [](IHookChain<int, int, int, const char*>* chain, void* userData, int down, int keynum, const char* binding) -> int
        {
            auto* s = static_cast<KeyState*>(userData);
            ++s->seenKeys;
            if (keynum == s->blockedKey)
                return 1;
            return chain->CallNext(down, keynum, binding);
        },
        &state);

    CHECK(handle != kInvalidHookHandle);
    CHECK(keyEvent.Invoke(1, 'w', "+forward") == 1);
    CHECK(keyEvent.Invoke(1, 'a', "+moveleft") == 0);
    CHECK(state.seenKeys == 2);

    return 0;
}

} // namespace

int main()
{
    if (TestEmptyAndNullOriginal() != 0)
        return 1;
    if (TestAltitudeAndFifoOrder() != 0)
        return 1;
    if (TestSuppressionAndReturnValueTransformation() != 0)
        return 1;
    if (TestCallOriginalAndRepeatedCallNext() != 0)
        return 1;
    if (TestOriginalContext() != 0)
        return 1;
    if (TestReentrancyAndSelfModification() != 0)
        return 1;
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    if (TestFrameAbortUnwindsThroughHooks() != 0)
        return 1;
#endif
    if (TestDownloadExtAbiAndBaseInterface() != 0)
        return 1;
    if (TestPluginContract() != 0)
        return 1;
    if (TestClientUIContracts() != 0)
        return 1;
    if (TestProtobufContracts() != 0)
        return 1;
    if (TestFunctionPointerArguments() != 0)
        return 1;
    if (TestTxferPredictionDataHook() != 0)
        return 1;

    std::cout << "All GoldSrcExt tests passed.\n";
    return 0;
}
