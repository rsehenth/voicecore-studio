// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <span>
#include <type_traits>

namespace voicecore {

// One producer and one consumer. Only the consumer may discard existing data.
template<class T, unsigned Capacity>
class Ring {
    static_assert(Capacity > 0 && (Capacity & (Capacity - 1)) == 0);
    static_assert(std::is_trivially_copyable_v<T>);
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

public:
    unsigned push(std::span<const T> data) noexcept {
        const auto write = write_.load(std::memory_order_relaxed);
        const auto read = read_.load(std::memory_order_acquire);
        const auto count = std::min<std::size_t>(data.size(), Capacity - (write - read));
        const auto index = write & (Capacity - 1);
        const auto first = std::min(count, Capacity - index);
        std::copy_n(data.begin(), first, data_.begin() + index);
        std::copy_n(data.begin() + first, count - first, data_.begin());
        write_.store(write + count, std::memory_order_release);
        return static_cast<unsigned>(count);
    }

    unsigned available() const noexcept {
        const auto read = read_.load(std::memory_order_relaxed);
        return static_cast<unsigned>(write_.load(std::memory_order_acquire) - read);
    }

    // Call after acquiring the producer cursor through available().
    T peek(unsigned offset) const noexcept {
        return data_[(read_.load(std::memory_order_relaxed) + offset) & (Capacity - 1)];
    }

    void copyWindow(unsigned offset, std::span<T> destination) const noexcept {
        const auto index = (read_.load(std::memory_order_relaxed) + offset) & (Capacity - 1);
        const auto first = std::min<std::size_t>(destination.size(), Capacity - index);
        std::copy_n(data_.data() + index, first, destination.data());
        std::copy_n(data_.data(), destination.size() - first, destination.data() + first);
    }

    void discard(unsigned count) noexcept {
        read_.store(read_.load(std::memory_order_relaxed) + count, std::memory_order_release);
    }

    bool pop(T& value) noexcept {
        if (available() == 0)
            return false;
        value = peek(0);
        discard(1);
        return true;
    }

private:
    alignas(64) std::atomic<std::uint64_t> read_{};
    std::array<std::byte, 64 - sizeof(read_)> readPadding_{};
    alignas(64) std::atomic<std::uint64_t> write_{};
    std::array<std::byte, 64 - sizeof(write_)> writePadding_{};
    alignas(64) std::array<T, Capacity> data_{};
};

using AudioRing = Ring<float, 32768>;

} // namespace voicecore
