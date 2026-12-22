# PipeSort

PipeSort sorts wide unsigned integers in ascending order. Copy
[`pipesort.h`](include/pipesort/pipesort.h) into a C11 or C++11 project.
There is no separate library to build or link.

## Where PipeSort shines

PipeSort can return early on sorted 128-bit keys. For 256-bit and 512-bit
keys it skips shared bytes and moves only the indices. In the test below,
sorting 512-bit keys with a 448-bit shared prefix took **3.34 ms** with
PipeSort and **20.82 ms** with `std::sort`.

| Input (200,000 keys) | PipeSort | `std::sort` | `qsort` |
| --- | ---: | ---: | ---: |
| 128-bit, random | 4.099 ms | 7.996 ms | 16.607 ms |
| 128-bit, already sorted | 0.064 ms | 1.117 ms | 4.230 ms |
| 128-bit, 16 distinct values | 0.804 ms | 3.083 ms | 4.239 ms |
| 256-bit, random | 2.058 ms | 10.390 ms | 18.703 ms |
| 256-bit, 192 shared bits | 2.330 ms | 12.956 ms | 19.780 ms |
| 512-bit, random | 2.369 ms | 13.187 ms | 20.130 ms |
| 512-bit, 448 shared bits | 3.344 ms | 20.815 ms | 25.365 ms |

These are medians of seven runs on Windows with an AMD Ryzen 7 9700X
and GCC 16.2 (`-O3 -DNDEBUG`). All three algorithms sorted values for
128-bit keys and indices for wider keys. The benchmark used the same
inputs for each algorithm (`std::mt19937_64`, seed 123), rotated the run
order and checked each output against `std::sort`. Timings exclude setup
and verification. Results depend on the hardware, compiler and data.

## Try it

Save either example beside `pipesort.h` as `example.c` and compile with
`cc -std=c11 -O3 example.c -o example`.

### Sort 128-bit values across a word boundary

The most significant word comes first. The pair `{1, 0}` represents
2⁶⁴, so it must follow `{0, UINT64_MAX}`.

```c
#include "pipesort.h"
#include <assert.h>

int main(void) {
    psort_u128_t keys[] = {{1, 0}, {0, UINT64_MAX}, {0, 7}};
    psort_u128(keys, 3);
    assert(keys[0].hi == 0 && keys[0].lo == 7);
    assert(keys[1].hi == 0 && keys[1].lo == UINT64_MAX);
    assert(keys[2].hi == 1 && keys[2].lo == 0);
    return 0;
}
```

For other widths, `psort_u(keys, n, limbs)` sorts a flat array of `n` keys
in place. Each key occupies `limbs` consecutive `uint64_t` words.

### Sort 512-bit indices with a 448-bit shared prefix

Only the last word varies. Each value appears twice, and the indices
start in reverse order. Equal keys keep their input order, so index 32
comes before index 0 even though both keys end in zero.

```c
#include "pipesort.h"
#include <assert.h>

int main(void) {
    enum { n = 64 };
    psort_u512_t keys[n];
    uint32_t idx[n], tmp[n];

    for (uint32_t i = 0; i < n; ++i) {
        psort_u512_t key = {1, 2, 3, 4, 5, 6, 7, i % 32};
        keys[i] = key;
        idx[i] = n - 1 - i;
    }

    psort_u512_index(idx, tmp, keys, n);
    for (uint32_t i = 0; i < 32; ++i) {
        assert(idx[2 * i] == i + 32);
        assert(idx[2 * i + 1] == i);
    }
    return 0;
}
```

Both `psort_u256_index` and `psort_u512_index` leave the keys in place.
Supply valid indices and a separate scratch buffer of `n` elements of
type `uint32_t`. You can reuse that buffer across calls.

## License

[MIT](LICENSE) © 2026 Matija Perovic. The full license is also in
[`pipesort.h`](include/pipesort/pipesort.h).

Report security issues privately through GitHub Security Advisories.
