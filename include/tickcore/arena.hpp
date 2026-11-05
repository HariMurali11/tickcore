#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace tickcore {

template <typename T>
class ObjectPool {
public:
    explicit ObjectPool(std::size_t capacity) : storage_(capacity), free_list_(capacity) {
        for (std::size_t i = 0; i < capacity; ++i) {
            free_list_[i] = capacity - 1 - i;
        }
        free_top_ = capacity;
    }

    T* allocate() noexcept {
        if (free_top_ == 0) return nullptr;
        return &storage_[free_list_[--free_top_]];
    }

    void deallocate(T* ptr) noexcept {
        const std::size_t idx = static_cast<std::size_t>(ptr - storage_.data());
        free_list_[free_top_++] = idx;
    }

    std::size_t available() const noexcept { return free_top_; }

private:
    std::vector<T> storage_;
    std::vector<std::size_t> free_list_;
    std::size_t free_top_{0};
};

} // namespace tickcore