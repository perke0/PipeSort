/*
 * SPDX-License-Identifier: MIT
 *
 * MIT License
 *
 * Copyright (c) 2026 Matija Perovic
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef PIPESORT_PIPESORT_H
#define PIPESORT_PIPESORT_H

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Unsigned keys, most significant 64-bit word first. */
typedef struct { uint64_t hi, lo; } psort_u128_t;
typedef struct { uint64_t w3, w2, w1, w0; } psort_u256_t;
typedef struct { uint64_t w7, w6, w5, w4, w3, w2, w1, w0; } psort_u512_t;

/* Isolate the highest set bit of a nonzero difference. */
static inline uint64_t psort_detail_mask(uint64_t diff) {
#if (defined(__GNUC__) || defined(__clang__)) && ULLONG_MAX == UINT64_MAX
    return (uint64_t)((1ULL << 63) >> __builtin_clzll(diff));
#else
    diff |= diff >> 1;
    diff |= diff >> 2;
    diff |= diff >> 4;
    diff |= diff >> 8;
    diff |= diff >> 16;
    diff |= diff >> 32;
    return diff ^ (diff >> 1);
#endif
}

static inline int psort_detail_less(const uint64_t *a, const uint64_t *b, size_t words) {
    for (size_t i = 0; i < words; ++i) {
        if (a[i] != b[i]) return a[i] < b[i];
    }
    return 0;
}

static inline void psort_detail_swap(uint64_t *a, uint64_t *b, size_t words) {
    for (size_t i = 0; i < words; ++i) {
        uint64_t t = a[i];
        a[i] = b[i];
        b[i] = t;
    }
}

static inline void psort_detail_rows(uint64_t *keys, size_t n, size_t words, size_t first) {
    while (n > 16) {
        /* Earlier words are already identical throughout this range. */
        uint64_t diff = 0;
        for (; first < words; ++first) {
            uint64_t base = keys[first];
            for (size_t i = 1; i < n; ++i)
                diff |= keys[i * words + first] ^ base;
            if (diff) break;
        }
        if (!diff) return;

        uint64_t mask = psort_detail_mask(diff);
        size_t left = 0, right = n;
        while (left < right) {
            while (left < right && !(keys[left * words + first] & mask)) ++left;
            while (left < right && (keys[(right - 1) * words + first] & mask)) --right;
            if (left < right) {
                --right;
                psort_detail_swap(keys + left * words + first,
                                  keys + right * words + first, words - first);
                ++left;
            }
        }

        /* Only the smaller partition consumes a stack frame. */
        if (left < n - left) {
            psort_detail_rows(keys, left, words, first);
            keys += left * words;
            n -= left;
        } else {
            psort_detail_rows(keys + left * words, n - left, words, first);
            n = left;
        }
    }

    /* Adjacent swaps avoid needing a temporary key of arbitrary size. */
    for (size_t i = 1; i < n; ++i) {
        uint64_t *row = keys + i * words + first;
        for (size_t j = i; j && psort_detail_less(row, row - words, words - first); --j) {
            psort_detail_swap(row, row - words, words - first);
            row -= words;
        }
    }
}

/* Sort n consecutive keys of 'limbs' uint64_t words each, in place. */
static inline void psort_u(uint64_t *keys, size_t n, size_t limbs) {
    if (!keys || n < 2 || !limbs || limbs > SIZE_MAX / sizeof(*keys) / n) return;
    psort_detail_rows(keys, n, limbs, 0);
}

static inline int psort_detail_less128(psort_u128_t a, psort_u128_t b) {
    return a.hi != b.hi ? a.hi < b.hi : a.lo < b.lo;
}

static inline int psort_u128_is_sorted(const psort_u128_t *keys, int n) {
    if (!keys && n > 0) return 0;
    for (int i = 1; i < n; ++i) {
        if (psort_detail_less128(keys[i], keys[i - 1])) return 0;
    }
    return 1;
}

/* Sort 128-bit keys in place. */
static inline void psort_u128(psort_u128_t *keys, int n) {
    if (!keys || n < 2) return;
    while (n > 48) {
        if (psort_u128_is_sorted(keys, n)) return;
        uint64_t hi = 0, lo = 0;
        for (int i = 1; i < n; ++i) {
            hi |= keys[i].hi ^ keys[0].hi;
            lo |= keys[i].lo ^ keys[0].lo;
        }
        /* An unsorted range has at least one differing bit. */
        uint64_t mask = psort_detail_mask(hi ? hi : lo);

        /* [0, left) holds zeros and [left, i) holds ones. Exchanging
         * with the first one avoids a data-dependent branch per key. */
        int left = 0;
        for (int i = 0; i < n; ++i) {
            psort_u128_t key = keys[i];
            keys[i] = keys[left];
            keys[left] = key;
            left += ((hi ? key.hi : key.lo) & mask) == 0;
        }
        if (left < n - left) {
            psort_u128(keys, left);
            keys += left;
            n -= left;
        } else {
            psort_u128(keys + left, n - left);
            n = left;
        }
    }

    for (int i = 1; i < n; ++i) {
        psort_u128_t key = keys[i];
        int j = i;
        while (j && psort_detail_less128(key, keys[j - 1])) {
            keys[j] = keys[j - 1];
            --j;
        }
        keys[j] = key;
    }
}

/* Access actual struct members, even on implementations that insert padding. */
static inline uint64_t psort_detail_word(const void *keys, uint32_t id,
                                         unsigned words, unsigned word) {
    if (words == 4) {
        const psort_u256_t *k = (const psort_u256_t *)keys + id;
        switch (word) {
            case 0: return k->w3;
            case 1: return k->w2;
            case 2: return k->w1;
            default: return k->w0;
        }
    }
    const psort_u512_t *k = (const psort_u512_t *)keys + id;
    switch (word) {
        case 0: return k->w7;
        case 1: return k->w6;
        case 2: return k->w5;
        case 3: return k->w4;
        case 4: return k->w3;
        case 5: return k->w2;
        case 6: return k->w1;
        default: return k->w0;
    }
}

static inline int psort_detail_before(const void *keys, uint32_t a, uint32_t b,
                                      unsigned words, unsigned first) {
    for (unsigned w = first; w < words; ++w) {
        uint64_t x = psort_detail_word(keys, a, words, w);
        uint64_t y = psort_detail_word(keys, b, words, w);
        if (x != y) return x < y;
    }
    return 0;
}

/* Stable most-significant-digit radix sort. Each digit lies within one word. */
static inline void psort_detail_indices(uint32_t *idx, uint32_t *tmp, const void *keys,
                                        int n, unsigned words, unsigned digit) {
    while (n > 48) {
        if (digit == words * 8) return;
        unsigned word = digit / 8;
        unsigned shift = 56 - 8 * (digit % 8);
        int pos[256] = {0};
        uint64_t base = psort_detail_word(keys, idx[0], words, word);
        uint64_t diff = 0;
        for (int i = 0; i < n; ++i) {
            uint64_t value = psort_detail_word(keys, idx[i], words, word);
            diff |= value ^ base;
            ++pos[(value >> shift) & 255];
        }

        /* The count pass also tells us which lower bytes are identical. */
        if (pos[(base >> shift) & 255] == n) {
            do {
                ++digit;
            } while (digit % 8 && !((diff >> (56 - 8 * (digit % 8))) & 255));
            continue;
        }

        int sum = 0;
        for (int b = 0; b < 256; ++b) {
            int count = pos[b];
            pos[b] = sum;
            sum += count;
        }
        for (int i = 0; i < n; ++i) {
            uint64_t value = psort_detail_word(keys, idx[i], words, word);
            tmp[pos[(value >> shift) & 255]++] = idx[i];
        }
        memcpy(idx, tmp, (size_t)n * sizeof(*idx));

        /* After the stable scatter each position is the end of its bucket. */
        if (digit + 1 == words * 8) return;
        int start = 0;
        for (int b = 0; b < 256; ++b) {
            int size = pos[b] - start;
            if (size > 1)
                psort_detail_indices(idx + start, tmp + start, keys, size, words, digit + 1);
            start = pos[b];
        }
        return;
    }

    for (int i = 1; i < n; ++i) {
        uint32_t id = idx[i];
        int j = i;
        while (j && psort_detail_before(keys, id, idx[j - 1], words, digit / 8)) {
            idx[j] = idx[j - 1];
            --j;
        }
        idx[j] = id;
    }
}

/* Sort n valid indices by key. Equal keys keep their input order.
 * tmp must be a separate writable array of at least n uint32_t elements. */
static inline void psort_u256_index(uint32_t *idx, uint32_t *tmp,
                                    const psort_u256_t *keys, int n) {
    if (n > 1 && idx && tmp && keys && idx != tmp)
        psort_detail_indices(idx, tmp, keys, n, 4, 0);
}

static inline void psort_u512_index(uint32_t *idx, uint32_t *tmp,
                                    const psort_u512_t *keys, int n) {
    if (n > 1 && idx && tmp && keys && idx != tmp)
        psort_detail_indices(idx, tmp, keys, n, 8, 0);
}

#endif
