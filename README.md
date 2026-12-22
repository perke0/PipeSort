# PipeSort

PipeSort sorts wide unsigned integers in ascending order. Copy
[`pipesort.h`](include/pipesort/pipesort.h) into a C11 or C++11 project.
No build step or separate library is required.

```c
#include "pipesort.h"

int main(void) {
    psort_u128_t keys[] = {{1, 0}, {0, 9}, {0, 2}};
    psort_u128(keys, 3);
    /* Result is {0, 2}, {0, 9}, {1, 0}. */
    return !psort_u128_is_sorted(keys, 3);
}
```

Store the most significant 64-bit word first.

- `psort_u(keys, n, limbs)` sorts a flat array of `n` keys in place, each containing `limbs` words.
- `psort_u128(keys, n)` sorts `psort_u128_t` pairs in place.
- `psort_u256_index(idx, tmp, keys, n)` and `psort_u512_index(idx, tmp, keys, n)`
  sort indices and preserve the keys. Initialize `idx` with valid indices
  and supply a separate `uint32_t tmp[n]` buffer. Equal keys retain their input order.

Report security issues privately through GitHub Security Advisories.

Licensed under the Apache License 2.0.
