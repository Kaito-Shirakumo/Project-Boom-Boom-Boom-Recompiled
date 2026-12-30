#pragma once
// Address-ordered index of a heap's free blocks (a treap). Each node keeps the largest block below it, so
// a first-fit search skips whole runs of blocks that are too small instead of visiting every one of them.
// It finds the same block as a linear scan in address order.
#include <algorithm>
#include <cstdint>
#include <vector>

class FreeIndex {
    struct Node {
        uint32_t addr, size, prio;
        int32_t left, right;
        uint32_t max_size;  // largest size in this subtree
        uint32_t max_64;    // largest space from a 64-byte boundary in this subtree
    };
    std::vector<Node> n_;
    std::vector<int32_t> spare_;
    int32_t root_ = -1;
    uint32_t seed_ = 2463534242u;

    static uint32_t space_64(uint32_t addr, uint32_t size) {
        const uint32_t pad = (0u - addr) & 63u;
        return size > pad ? size - pad : 0;
    }
    void pull(int32_t t) {
        Node& x = n_[t];
        x.max_size = x.size;
        x.max_64 = space_64(x.addr, x.size);
        for (int32_t c : {x.left, x.right})
            if (c >= 0) {
                x.max_size = std::max(x.max_size, n_[c].max_size);
                x.max_64 = std::max(x.max_64, n_[c].max_64);
            }
    }
    void split(int32_t t, uint32_t addr, int32_t& l, int32_t& r) {  // l: < addr, r: >= addr
        if (t < 0) { l = r = -1; return; }
        int32_t a, b;
        if (n_[t].addr < addr) {
            split(n_[t].right, addr, a, b);
            n_[t].right = a; l = t; r = b;
        } else {
            split(n_[t].left, addr, a, b);
            n_[t].left = b; l = a; r = t;
        }
        pull(t);
    }
    int32_t merge(int32_t l, int32_t r) {
        if (l < 0) return r;
        if (r < 0) return l;
        if (n_[l].prio > n_[r].prio) {
            const int32_t m = merge(n_[l].right, r);
            n_[l].right = m; pull(l); return l;
        }
        const int32_t m = merge(l, n_[r].left);
        n_[r].left = m; pull(r); return r;
    }
    bool may_fit(int32_t t, uint32_t size, uint32_t align) const {
        return t >= 0 && (align >= 64 ? n_[t].max_64 : n_[t].max_size) >= size;
    }
    int32_t low(int32_t t, uint32_t size, uint32_t align) const {
        if (!may_fit(t, size, align)) return -1;
        const int32_t l = low(n_[t].left, size, align);
        if (l >= 0) return l;
        const uint32_t pad = (0u - n_[t].addr) & (align - 1);
        if (n_[t].size >= pad && n_[t].size - pad >= size) return t;
        return low(n_[t].right, size, align);
    }
    int32_t high(int32_t t, uint32_t size, uint32_t align) const {
        if (t < 0 || n_[t].max_size < size) return -1;
        const int32_t r = high(n_[t].right, size, align);
        if (r >= 0) return r;
        const Node& x = n_[t];
        if (x.size >= size && ((x.addr + x.size - size) & ~(align - 1)) >= x.addr) return t;
        return high(x.left, size, align);
    }

public:
    void clear() { n_.clear(); spare_.clear(); root_ = -1; }
    void erase(uint32_t addr) {
        int32_t l, m, r;
        split(root_, addr, l, r);
        split(r, addr + 1, m, r);
        if (m >= 0) spare_.push_back(m);
        root_ = merge(l, r);
    }
    void set(uint32_t addr, uint32_t size) {
        erase(addr);
        seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5;
        int32_t i;
        if (spare_.empty()) { i = (int32_t)n_.size(); n_.emplace_back(); }
        else { i = spare_.back(); spare_.pop_back(); }
        n_[i] = {addr, size, seed_, -1, -1, 0, 0};
        pull(i);
        int32_t l, r;
        split(root_, addr, l, r);
        root_ = merge(merge(l, i), r);
    }
    // the first block from the bottom (or from the top) with room for size at that alignment (a power of two)
    bool find(uint32_t size, uint32_t align, bool from_top, uint32_t& addr) const {
        const int32_t t = from_top ? high(root_, size, align) : low(root_, size, align);
        if (t >= 0) addr = n_[t].addr;
        return t >= 0;
    }
};
