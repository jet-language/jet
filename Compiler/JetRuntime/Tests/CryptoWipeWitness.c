// Exercise the crypto.wipe kernel on real native [U8] headers [len, cap, data].
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
extern void *jet_rt_alloc(int64_t, int64_t);
extern void jet_rt_free(void *, int64_t, int64_t);
extern void jet_rt_crypto_wipe(int64_t *);
extern int64_t jet_rt_wipe_fixture_stride(void);
static void all(const unsigned char *bytes, size_t count, unsigned char value) {
    for (size_t i = 0; i < count; ++i) assert(bytes[i] == value);
}
int main(void) {
    const int64_t stride = jet_rt_wipe_fixture_stride();
    assert(stride == 1 || stride == 8);
    const int64_t bytes = 16 * stride;
    // An owned heap buffer (capacity != 0) is always uniquely owned: every
    // element and spare capacity are zeroed in place; the header is unchanged.
    unsigned char *data = jet_rt_alloc(bytes, 8);
    memset(data, 0xa5, (size_t)bytes);
    int64_t header[3] = {5, 16, (int64_t)(uintptr_t)data};
    jet_rt_crypto_wipe(header);
    assert(header[0] == 5 && header[1] == 16 && header[2] == (int64_t)(uintptr_t)data);
    all(data, (size_t)bytes, 0);
    jet_rt_free(data, bytes, 8);
    // Frozen bytes (capacity 0) cannot be written: the List takes fresh
    // zeroes of its length and the static bytes stay.
    static const unsigned char frozen[24] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24};
    int64_t still[3] = {3, 0, (int64_t)(uintptr_t)frozen};
    jet_rt_crypto_wipe(still);
    unsigned char *own = (unsigned char *)(uintptr_t)still[2];
    assert(still[0] == 3 && still[1] == 3 && own != frozen);
    all(own, (size_t)(3 * stride), 0);
    assert(frozen[0] == 1 && frozen[2] == 3);
    jet_rt_free(own, 3 * stride, 8);
    // An empty List has nothing to wipe.
    int64_t empty[3] = {0, 0, 0};
    jet_rt_crypto_wipe(empty);
    assert(empty[0] == 0 && empty[1] == 0 && empty[2] == 0);
    puts("wipe unique=zero_in_place frozen=fresh_zero empty=unchanged");
    return 0;
}
