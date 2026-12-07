#ifndef VERSIONFOREST_DYNAMIC_ARRAY_H
#define VERSIONFOREST_DYNAMIC_ARRAY_H

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

// Each slot holds a default-constructed T. Append and growth assign into slots.
template <typename T>
class DynamicArray {
public:
    DynamicArray() = default;

    DynamicArray(const DynamicArray& other)
        : size_(other.size_), capacity_(other.capacity_) {
        if (capacity_ != 0) {
            elements_.reset(new T[capacity_]);
            std::copy_n(other.elements_.get(), size_, elements_.get());
        }
    }

    DynamicArray& operator=(const DynamicArray& other) {
        if (this != &other) {
            DynamicArray copy(other);
            swap(copy);
        }
        return *this;
    }

    DynamicArray(DynamicArray&& other) noexcept {
        swap(other);
    }

    DynamicArray& operator=(DynamicArray&& other) noexcept {
        if (this != &other) {
            clear();
            swap(other);
        }
        return *this;
    }

    // Taking the value first also makes append(array[index]) safe during growth.
    void append(T value) {
        if (size_ == capacity_) {
            grow();
        }
        elements_[size_] = std::move(value);
        ++size_;
    }

    void popBack() {
        if (size_ == 0) {
            throw std::out_of_range("Cannot remove the last element of an empty DynamicArray");
        }
        elements_[size_ - 1] = T{};
        --size_;
    }

    T& operator[](std::size_t index) {
        checkIndex(index);
        return elements_[index];
    }

    const T& operator[](std::size_t index) const {
        checkIndex(index);
        return elements_[index];
    }

    T* data() noexcept { return elements_.get(); }
    const T* data() const noexcept { return elements_.get(); }
    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return capacity_; }

    void clear() noexcept {
        elements_.reset();
        size_ = 0;
        capacity_ = 0;
    }

private:
    std::unique_ptr<T[]> elements_;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;

    void checkIndex(std::size_t index) const {
        if (index >= size_) {
            throw std::out_of_range("DynamicArray index out of bounds");
        }
    }

    void swap(DynamicArray& other) noexcept {
        elements_.swap(other.elements_);
        std::swap(size_, other.size_);
        std::swap(capacity_, other.capacity_);
    }

    void grow() {
        constexpr std::size_t maxCapacity = std::numeric_limits<std::size_t>::max() / sizeof(T);
        if (capacity_ == maxCapacity) {
            throw std::length_error("DynamicArray capacity limit reached");
        }

        std::size_t newCapacity = 1;
        if (capacity_ != 0) {
            newCapacity = capacity_ > maxCapacity / 2 ? maxCapacity : capacity_ * 2;
        }
        std::unique_ptr<T[]> expanded(new T[newCapacity]);
        for (std::size_t index = 0; index < size_; ++index) {
            if constexpr (std::is_nothrow_move_assignable_v<T> || !std::is_copy_assignable_v<T>) {
                expanded[index] = std::move(elements_[index]);
            } else {
                expanded[index] = elements_[index];
            }
        }
        elements_.swap(expanded);
        capacity_ = newCapacity;
    }
};

#endif
