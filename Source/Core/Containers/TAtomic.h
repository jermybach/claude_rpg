#pragma once
#include "Core/CoreTypes.h"
// Policy note (docs/05 §3): <atomic> is the wrapped implementation detail here —
// this header is the sanctioned boundary, exactly like a third-party wrap module.
// Engine code uses TAtomic, never std::atomic directly.
#include <atomic>

template <typename T>
class TAtomic {
    static_assert(sizeof(T) <= 8, "TAtomic is for word-sized types");
public:
    TAtomic() = default;
    explicit TAtomic(T v) : m_v(v) {}
    SDLRPG_NO_COPY(TAtomic);

    T    Load() const            { return m_v.load(std::memory_order_acquire); }
    T    LoadRelaxed() const     { return m_v.load(std::memory_order_relaxed); }
    void Store(T v)              { m_v.store(v, std::memory_order_release); }
    T    Exchange(T v)           { return m_v.exchange(v, std::memory_order_acq_rel); }
    T    FetchAdd(T v)           { return m_v.fetch_add(v, std::memory_order_acq_rel); }
    T    FetchSub(T v)           { return m_v.fetch_sub(v, std::memory_order_acq_rel); }
    bool CompareExchange(T& expected, T desired)
    {
        return m_v.compare_exchange_strong(expected, desired, std::memory_order_acq_rel);
    }

private:
    std::atomic<T> m_v{};
};
