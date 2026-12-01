// Real native providers only.
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
typedef struct { const char *data; int64_t len, capacity, cache; } Text;
typedef struct { int64_t tag; JetString payload; } Error;
_Static_assert(sizeof(Error) == 32 && offsetof(Error, payload) == 8, "CoreEnumABI SERVICE_ERROR");
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Error *jet_rt_handle_clone_jet_service_error(const Error *);
extern void jet_rt_handle_drop_jet_service_error(Error *);
extern bool jet_rt_handle_eq_jet_service_error(const Error *, const Error *);
JET_STRING_INTO(jet_rt_handle_show_jet_service_error, const Error *)
extern Text *jet_rt_string_from_static(const void *, int64_t);
extern int64_t jet_rt_record_tag_jet_service_error(const Error *);
extern void jet_rt_string_drop(Text *);
#define DECLARE(name) \
    extern Error *jet_rt_record_new_jet_service_error_##name(const Text *); \
    JET_STRING_INTO(jet_rt_record_get_jet_service_error_##name, const Error *)
DECLARE(full)
DECLARE(ambiguous)
DECLARE(unknown)
DECLARE(not_started)
DECLARE(policy)
DECLARE(unavailable)
DECLARE(partitioned)
DECLARE(revoked)
DECLARE(stale)
DECLARE(expired)
#undef DECLARE
static Error *(*const ctors[])(const Text *) = {
    jet_rt_record_new_jet_service_error_full, jet_rt_record_new_jet_service_error_ambiguous,
    jet_rt_record_new_jet_service_error_unknown, jet_rt_record_new_jet_service_error_not_started,
    jet_rt_record_new_jet_service_error_policy, jet_rt_record_new_jet_service_error_unavailable,
    jet_rt_record_new_jet_service_error_partitioned, jet_rt_record_new_jet_service_error_revoked,
    jet_rt_record_new_jet_service_error_stale, jet_rt_record_new_jet_service_error_expired
};
static JetString (*const getters[])(const Error *) = {
    jet_rt_record_get_jet_service_error_full, jet_rt_record_get_jet_service_error_ambiguous,
    jet_rt_record_get_jet_service_error_unknown, jet_rt_record_get_jet_service_error_not_started,
    jet_rt_record_get_jet_service_error_policy, jet_rt_record_get_jet_service_error_unavailable,
    jet_rt_record_get_jet_service_error_partitioned, jet_rt_record_get_jet_service_error_revoked,
    jet_rt_record_get_jet_service_error_stale, jet_rt_record_get_jet_service_error_expired
};
static void *watched[3];
static int64_t sizes[3];
static unsigned frees[3], slots;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *pointer, int64_t bytes, int64_t align) {
    for (unsigned i = 0; i < 3; ++i) {
        if (watched[i] && pointer == watched[i]) {
            assert(bytes == sizes[i] && align == (i == 2 ? 1 : 8));
            assert(++frees[i] == 1);
        }
    }
}
static int64_t owners(const void *t) { return *(const int64_t *)((const char *)t - 8) & 0x3fffffffffffffff; }
static void watch(void *pointer, int64_t bytes, int64_t align) {
    assert(slots < 3 && align == (slots == 2 ? 1 : 8));
    watched[slots] = pointer; sizes[slots++] = bytes;
}
// A long payload text is shared by refcount: only the last owner frees its
// blocks. A short one is inline in the carrier and frees nothing.
static void drop(Error *value, bool last) {
    slots = 0; watch(value, 32, 8); jet_string_watch_blocks(&value->payload, watch);
    memset(frees, 0, sizeof(frees));
    jet_rt_handle_drop_jet_service_error(value);
    assert(frees[0] == 1);
    if (slots >= 2) assert(frees[1] == (unsigned)last);
    if (slots == 3) assert(frees[2] == (unsigned)last);
    memset(watched, 0, sizeof(watched));
}
static void shown_is(const JetString *v, const char *bytes, size_t length) {
    assert(jet_string_len(v) == (int64_t)length);
    if (length) assert(memcmp(jet_string_data(v), bytes, length) == 0);
}
// The payload slot holds `bytes`: inline when short, else sharing `owner`.
static void held(const JetString *v, const char *bytes, size_t length, const Text *owner) {
    shown_is(v, bytes, length);
    if (length > JET_STRING_INLINE_MAX) assert(jet_string_owner(v) == (uint64_t)(uintptr_t)owner);
    else assert(jet_string_is_inline(v));
}
int main(int argc, char **argv) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    if (argc == 2) {
        for (unsigned i = 0; i < 10; ++i) {
            char mode[16];
            (void)snprintf(mode, sizeof(mode), "wrong-%u", i);
            if (strcmp(argv[1], mode) == 0) {
                Text *input = jet_rt_string_from_static("wrong", 5);
                Error *value = ctors[(i + 1) % 10](input);
                jet_rt_string_drop(input);
                JetString unexpected = getters[i](value);
                jet_rt_string_drop((Text *)(void *)&unexpected); drop(value, true);
                return 99; // A valid run must stop before this, not fake a fatal result.
            }
        }
        return 64;
    }
    assert(argc == 1);
    static const char raw[] = "raw\0\"\\\n\xe9\x9b\xaa", wide[] = "raw\0\"\\\n\xe9\x9b\xaa, a payload past the inline bytes";
    for (unsigned variant = 0; variant < 10; ++variant) {
        for (unsigned shape = 0; shape < 3; ++shape) {
            const char *bytes = shape == 2 ? wide : raw;
            size_t length = shape == 1 ? 0 : shape == 2 ? sizeof(wide) - 1 : sizeof(raw) - 1;
            bool shared = length > JET_STRING_INLINE_MAX;
            Text *input = jet_rt_string_from_static(bytes, (int64_t)length);
            assert(owners(input) == 1);
            Error *value = ctors[variant](input);
            assert(value->tag == (int64_t)variant && jet_rt_record_tag_jet_service_error(value) == (int64_t)variant);
            held(&value->payload, bytes, length, input);
            assert(owners(input) == (shared ? 2 : 1));
            // A long payload keeps the input's text alive after the caller drops it.
            if (shared) { jet_rt_string_drop(input); assert(owners(input) == 1); }
            Error *clone = jet_rt_handle_clone_jet_service_error(value);
            assert(clone != value && jet_rt_handle_eq_jet_service_error(value, clone));
            held(&clone->payload, bytes, length, input);
            if (shared) assert(owners(input) == 2);
            // The getter and show clone the payload: inline when short, else one more owner.
            JetString getter = getters[variant](value), show = jet_rt_handle_show_jet_service_error(value);
            held(&getter, bytes, length, input); held(&show, bytes, length, input);
            if (shared) assert(owners(input) == 4);
            for (unsigned other = 0; other < 10; ++other) {
                Error fixture = {(int64_t)other, clone->payload};
                assert(jet_rt_handle_eq_jet_service_error(value, &fixture) == (variant == other));
            }
            Text *different = jet_rt_string_from_static("different", 9);
            Error fixture = {(int64_t)variant, jet_string_of_handle(different)};
            assert(!jet_rt_handle_eq_jet_service_error(value, &fixture));
            jet_rt_string_drop(different);
            drop(value, false);
            if (shared) assert(owners(input) == 3);
            shown_is(&getter, bytes, length); shown_is(&show, bytes, length); shown_is(&clone->payload, bytes, length);
            jet_rt_string_drop((Text *)(void *)&getter); jet_rt_string_drop((Text *)(void *)&show);
            if (shared) assert(owners(input) == 1);
            else jet_rt_string_drop(input);
            drop(clone, true);
        }
    }
    jet_rt_handle_drop_jet_service_error(NULL);
    puts("ServiceError ownership/equality/raw-show OK");
}
