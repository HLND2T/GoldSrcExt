#pragma once

#include <GoldSrcExt/hook_chain.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>
#include <vector>

namespace goldsrcext
{

// Header-only host-side dispatcher for whole-function hook chains.
//
// Used both by native engine hosts (e.g. HLND2T) and by legacy plugin bridges
// wrapping inline detours on original 32-bit GoldSrc.
//
// Properties:
// - Ordering: descending altitude, FIFO tie-break for equal altitudes.
// - Reentrancy-safe: Register() and Unregister() may be called from inside a
//   hook callback or nested reentrant dispatch. Removals take effect
//   immediately via tombstones; additions are buffered and merged in sorted
//   order once the outermost dispatch finishes.
// - Exception-neutral: an exception thrown by a callback or the original (an
//   abort of the host's frame) reaches the caller of Invoke(). The dispatch
//   still finishes as if it had returned.
// - Compiles cleanly with -fno-exceptions and -fno-rtti.
template <typename Ret, typename... Args>
class CHookChainHost
{
public:
    using ChainType    = IHookChain<Ret, Args...>;
    using CallbackType = HookCallbackFn<Ret, Args...>;
    using OriginalFn   = Ret (*)(Args...);
    // An original that also receives the context its caller passed to InvokeWithOriginalContext().
    using OriginalWithContextFn = Ret (*)(void* context, Args...);

    CHookChainHost() noexcept = default;

    explicit CHookChainHost(OriginalFn original) noexcept :
        m_original(original)
    {
    }

    void SetOriginal(OriginalFn original) noexcept
    {
        m_original = original;
    }

    OriginalFn GetOriginal() const noexcept
    {
        return m_original;
    }

    HookHandle Register(CallbackType callback, void* userData, std::int32_t altitude = kAltitudeNormal) noexcept
    {
        if (!callback)
            return kInvalidHookHandle;

        HookHandle handle = m_nextHandle++;
        if (handle == kInvalidHookHandle)
            handle = m_nextHandle++;

        Entry entry;
        entry.handle   = handle;
        entry.callback = callback;
        entry.userData = userData;
        entry.altitude = altitude;
        entry.order    = m_nextOrder++;
        entry.removed  = false;

#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
        try
        {
            if (m_dispatchDepth > 0)
            {
                m_pendingAdds.push_back(entry);
            }
            else
            {
                InsertSorted(entry);
            }
        }
        catch (const std::bad_alloc&)
        {
            return kInvalidHookHandle;
        }
#else
        if (m_dispatchDepth > 0)
        {
            m_pendingAdds.push_back(entry);
        }
        else
        {
            InsertSorted(entry);
        }
#endif

        return handle;
    }

    bool Unregister(HookHandle handle) noexcept
    {
        if (handle == kInvalidHookHandle)
            return false;

        for (auto it = m_entries.begin(); it != m_entries.end(); ++it)
        {
            if (it->handle == handle && !it->removed)
            {
                if (m_dispatchDepth > 0)
                {
                    it->removed    = true;
                    m_needsCompact = true;
                }
                else
                {
                    m_entries.erase(it);
                }
                return true;
            }
        }

        for (auto it = m_pendingAdds.begin(); it != m_pendingAdds.end(); ++it)
        {
            if (it->handle == handle)
            {
                m_pendingAdds.erase(it);
                return true;
            }
        }

        return false;
    }

    void Clear() noexcept
    {
        m_pendingAdds.clear();

        if (m_dispatchDepth > 0)
        {
            for (Entry& entry : m_entries)
                entry.removed = true;
            m_needsCompact = !m_entries.empty();
        }
        else
        {
            m_entries.clear();
            m_needsCompact = false;
        }
    }

    std::size_t ActiveCount() const noexcept
    {
        std::size_t count = m_pendingAdds.size();
        for (const Entry& entry : m_entries)
        {
            if (!entry.removed)
                ++count;
        }
        return count;
    }

    bool Empty() const noexcept
    {
        return ActiveCount() == 0;
    }

    // Dispatch using the stored original function.
    Ret Invoke(Args... args)
    {
        return InvokeWithOriginal(m_original, args...);
    }

    // Dispatch using an explicit original function for this invocation.
    Ret InvokeWithOriginal(OriginalFn original, Args... args)
    {
        return Dispatch(Original{original, nullptr, nullptr}, args...);
    }

    // Dispatch using an explicit original function that also receives context, for an original that needs state of
    // this invocation the hooks' arguments do not carry. The hooks do not see the context, and a nested dispatch
    // passes its own.
    Ret InvokeWithOriginalContext(OriginalWithContextFn original, void* context, Args... args)
    {
        return Dispatch(Original{nullptr, original, context}, args...);
    }

private:
    // The original of one dispatch: a plain function, or one that receives the caller's context.
    struct Original
    {
        OriginalFn            function            = nullptr;
        OriginalWithContextFn functionWithContext = nullptr;
        void*                 context             = nullptr;
    };

    struct Entry
    {
        HookHandle    handle   = kInvalidHookHandle;
        CallbackType  callback = nullptr;
        void*         userData = nullptr;
        std::int32_t  altitude = kAltitudeNormal;
        std::uint64_t order    = 0;
        bool          removed  = false;
    };

    static bool EntryPrecedes(const Entry& lhs, const Entry& rhs) noexcept
    {
        if (lhs.altitude != rhs.altitude)
            return lhs.altitude > rhs.altitude;
        return lhs.order < rhs.order;
    }

    Ret Dispatch(const Original& original, Args... args)
    {
        if (m_entries.empty())
            return CallOriginalImpl(original, args...);

        CDispatchGuard guard(*this);
        CFrame         rootFrame(*this, original, 0);
        return rootFrame.CallNext(args...);
    }

    static Ret CallOriginalImpl(const Original& original, Args... args)
    {
        if (original.functionWithContext)
            return original.functionWithContext(original.context, args...);

        if (original.function)
            return original.function(args...);

        if constexpr (std::is_void_v<Ret>)
            return;
        else
            return Ret{};
    }

    void InsertSorted(const Entry& entry)
    {
        auto pos = std::upper_bound(m_entries.begin(), m_entries.end(), entry, EntryPrecedes);
        m_entries.insert(pos, entry);
    }

    void FinalizeDispatch() noexcept
    {
        if (m_needsCompact)
        {
            m_entries.erase(
                std::remove_if(m_entries.begin(), m_entries.end(), [](const Entry& e) noexcept { return e.removed; }),
                m_entries.end());
            m_needsCompact = false;
        }

        if (!m_pendingAdds.empty())
        {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
            try
            {
                m_entries.reserve(m_entries.size() + m_pendingAdds.size());
                for (const Entry& pending : m_pendingAdds)
                    InsertSorted(pending);
            }
            catch (const std::bad_alloc&)
            {
            }
#else
            m_entries.reserve(m_entries.size() + m_pendingAdds.size());
            for (const Entry& pending : m_pendingAdds)
                InsertSorted(pending);
#endif
            m_pendingAdds.clear();
        }
    }

    class CDispatchGuard
    {
    public:
        explicit CDispatchGuard(CHookChainHost& host) noexcept :
            m_host(host)
        {
            ++m_host.m_dispatchDepth;
        }

        ~CDispatchGuard() noexcept
        {
            if (--m_host.m_dispatchDepth == 0)
                m_host.FinalizeDispatch();
        }

        CDispatchGuard(const CDispatchGuard&)            = delete;
        CDispatchGuard& operator=(const CDispatchGuard&) = delete;

    private:
        CHookChainHost& m_host;
    };

    class CFrame final : public ChainType
    {
    public:
        CFrame(CHookChainHost& host, const Original& original, std::size_t startIndex) noexcept :
            m_host(host),
            m_original(original),
            m_startIndex(startIndex)
        {
        }

        Ret CallNext(Args... args) override
        {
            for (std::size_t i = m_startIndex; i < m_host.m_entries.size(); ++i)
            {
                if (m_host.m_entries[i].removed)
                    continue;

                const CallbackType callback = m_host.m_entries[i].callback;
                void* const        userData = m_host.m_entries[i].userData;
                CFrame             nextFrame(m_host, m_original, i + 1);
                return callback(&nextFrame, userData, args...);
            }

            return CallOriginalImpl(m_original, args...);
        }

        Ret CallOriginal(Args... args) override
        {
            return CallOriginalImpl(m_original, args...);
        }

    private:
        CHookChainHost&   m_host;
        const Original    m_original;
        const std::size_t m_startIndex;
    };

    OriginalFn         m_original      = nullptr;
    std::vector<Entry> m_entries;
    std::vector<Entry> m_pendingAdds;
    HookHandle         m_nextHandle    = 1;
    std::uint64_t      m_nextOrder     = 1;
    std::size_t        m_dispatchDepth = 0;
    bool               m_needsCompact  = false;
};

} // namespace goldsrcext
