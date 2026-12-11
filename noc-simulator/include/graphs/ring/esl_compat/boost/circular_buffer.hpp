#pragma once
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <deque>
#include <iterator>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace boost {

template <typename T>
class circular_buffer {
  public:
    using value_type = T;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;

    template <bool IsConst>
    class Iter {
      public:
        using iterator_category = std::random_access_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = std::conditional_t<IsConst, const T*, T*>;
        using reference = std::conditional_t<IsConst, const T&, T&>;
        using Owner = std::conditional_t<IsConst, const circular_buffer*, circular_buffer*>;

        Iter() = default;
        Iter(Owner owner, size_type pos) : owner_(owner), pos_(pos) {}

        reference operator*() const { return owner_->at(pos_); }
        pointer operator->() const { return &owner_->at(pos_); }
        reference operator[](difference_type n) const { return owner_->at(static_cast<size_type>(pos_ + n)); }

        Iter& operator++() { ++pos_; return *this; }
        Iter operator++(int) { auto tmp = *this; ++pos_; return tmp; }
        Iter& operator--() { --pos_; return *this; }
        Iter operator--(int) { auto tmp = *this; --pos_; return tmp; }
        Iter& operator+=(difference_type n) { pos_ = static_cast<size_type>(static_cast<difference_type>(pos_) + n); return *this; }
        Iter& operator-=(difference_type n) { pos_ = static_cast<size_type>(static_cast<difference_type>(pos_) - n); return *this; }
        Iter operator+(difference_type n) const { auto tmp = *this; tmp += n; return tmp; }
        Iter operator-(difference_type n) const { auto tmp = *this; tmp -= n; return tmp; }
        difference_type operator-(const Iter& o) const {
            return static_cast<difference_type>(pos_) - static_cast<difference_type>(o.pos_);
        }
        bool operator==(const Iter& o) const { return owner_ == o.owner_ && pos_ == o.pos_; }
        bool operator!=(const Iter& o) const { return !(*this == o); }
        bool operator<(const Iter& o) const { return pos_ < o.pos_; }
        bool operator<=(const Iter& o) const { return pos_ <= o.pos_; }
        bool operator>(const Iter& o) const { return pos_ > o.pos_; }
        bool operator>=(const Iter& o) const { return pos_ >= o.pos_; }

      private:
        Owner owner_ = nullptr;
        size_type pos_ = 0;
    };

    using iterator = Iter<false>;
    using const_iterator = Iter<true>;

    circular_buffer() = default;
    explicit circular_buffer(size_type cap) : buf_(cap), cap_(cap) {}
    circular_buffer(size_type n, const T& val) : buf_(n, val), cap_(n), head_(0), count_(n) {}

    size_type capacity() const { return cap_; }
    size_type size() const { return count_; }
    bool empty() const { return count_ == 0; }
    bool full() const { return count_ == cap_; }
    size_type reserve() const { return cap_ - count_; }

    void set_capacity(size_type new_cap) {
        if (new_cap == cap_) return;
        Storage next(new_cap);
        const size_type keep = std::min(count_, new_cap);
        for (size_type i = 0; i < keep; ++i) {
            next[i] = std::move(buf_[(head_ + i) % cap_]);
        }
        buf_ = std::move(next);
        cap_ = new_cap;
        head_ = 0;
        count_ = keep;
    }

    void clear() {
        for (size_type i = 0; i < count_; ++i) {
            buf_[(head_ + i) % cap_] = T{};
        }
        head_ = 0;
        count_ = 0;
    }

    void resize(size_type new_size, const T& item = T()) {
        if (new_size > cap_) set_capacity(new_size);
        if (new_size > count_) {
            while (count_ < new_size) {
                buf_[(head_ + count_) % cap_] = item;
                ++count_;
            }
        } else if (new_size < count_) {
            while (count_ > new_size) {
                --count_;
                buf_[(head_ + count_) % cap_] = T{};
            }
        }
    }

    void push_back(const T& item) {
        if (cap_ == 0) return;
        if (count_ == cap_) {
            buf_[head_] = item;
            head_ = (head_ + 1) % cap_;
        } else {
            buf_[(head_ + count_) % cap_] = item;
            ++count_;
        }
    }

    void push_back(T&& item) {
        if (cap_ == 0) return;
        if (count_ == cap_) {
            buf_[head_] = std::move(item);
            head_ = (head_ + 1) % cap_;
        } else {
            buf_[(head_ + count_) % cap_] = std::move(item);
            ++count_;
        }
    }

    void pop_front() {
        assert(count_ > 0);
        buf_[head_] = T{};
        head_ = (head_ + 1) % cap_;
        --count_;
    }

    reference front() {
        assert(count_ > 0);
        return buf_[head_];
    }
    const_reference front() const {
        assert(count_ > 0);
        return buf_[head_];
    }
    reference back() {
        assert(count_ > 0);
        return buf_[(head_ + count_ - 1) % cap_];
    }
    const_reference back() const {
        assert(count_ > 0);
        return buf_[(head_ + count_ - 1) % cap_];
    }

    reference operator[](size_type idx) { return buf_[(head_ + idx) % cap_]; }
    const_reference operator[](size_type idx) const { return buf_[(head_ + idx) % cap_]; }

    reference at(size_type idx) {
        if (idx >= count_) throw std::out_of_range("circular_buffer::at");
        return buf_[(head_ + idx) % cap_];
    }
    const_reference at(size_type idx) const {
        if (idx >= count_) throw std::out_of_range("circular_buffer::at");
        return buf_[(head_ + idx) % cap_];
    }

    iterator begin() { return iterator(this, 0); }
    iterator end() { return iterator(this, count_); }
    const_iterator begin() const { return const_iterator(this, 0); }
    const_iterator end() const { return const_iterator(this, count_); }
    const_iterator cbegin() const { return const_iterator(this, 0); }
    const_iterator cend() const { return const_iterator(this, count_); }

  private:
    using Storage = std::conditional_t<std::is_same_v<T, bool>, std::deque<bool>, std::vector<T>>;
    Storage buf_;
    size_type cap_ = 0;
    size_type head_ = 0;
    size_type count_ = 0;
};

} // namespace boost
