// Real native runtime only.
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
#include "JetCoreLayout.h"
typedef struct { JetString path; } Store;
typedef struct { JetString store; int64_t retention; } Runtime;
_Static_assert(sizeof(Store) == JET_LAYOUT_SERVICE_STORE_BYTES && sizeof(Runtime) == JET_LAYOUT_SERVICE_RUNTIME_BYTES && offsetof(Runtime, retention) == JET_LAYOUT_SERVICE_RUNTIME_RETENTION_MS, "private service values");
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern int64_t jet_int_owned_from_i64(int64_t);
extern int64_t jet_int_owned_to_i64(int64_t);
extern int64_t jet_int_add(int64_t, int64_t);
extern int64_t jet_int_sub(int64_t, int64_t);
extern void jet_rt_int_drop(int64_t);
extern void jet_rt_string_drop(JetString *);
extern void jet_rt_string_from_static_into(JetString *, const void *, int64_t);
extern Store *jet_rt_record_new_jet_service_state_store(const JetString *);
extern Store *jet_rt_handle_clone_jet_service_state_store(const Store *);
extern void jet_rt_handle_drop_jet_service_state_store(Store *);
extern bool jet_rt_handle_eq_jet_service_state_store(const Store *, const Store *);
JET_STRING_INTO(jet_rt_record_get_jet_service_state_store_path, const Store *)
JET_STRING_INTO(jet_rt_handle_show_jet_service_state_store, const Store *)
JET_STRING_INTO(jet_rt_handle_display_jet_service_state_store, const Store *)
extern Runtime *jet_rt_record_new_jet_service_runtime(const JetString *, int64_t);
extern Runtime *jet_rt_handle_clone_jet_service_runtime(const Runtime *);
extern void jet_rt_handle_drop_jet_service_runtime(Runtime *);
JET_STRING_INTO(jet_rt_record_get_jet_service_runtime_store, const Runtime *)
extern int64_t jet_rt_record_get_jet_service_runtime_retention_ms(const Runtime *);
JET_STRING_INTO(jet_rt_handle_show_jet_service_runtime, const Runtime *)
JET_STRING_INTO(jet_rt_handle_display_jet_service_runtime, const Runtime *)
static struct { void *pointer; int64_t bytes, align; unsigned frees; } watched[3];
static unsigned watched_count;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *pointer, int64_t bytes, int64_t align) {
    for (unsigned i = 0; i < watched_count; ++i) if (pointer == watched[i].pointer) {
        assert(bytes == watched[i].bytes && align == watched[i].align);
        assert(++watched[i].frees == 1);
    }
}
static void watch_block(void *pointer, int64_t bytes, int64_t align) {
    assert(pointer && watched_count < 3);
    watched[watched_count].pointer = pointer; watched[watched_count].bytes = bytes;
    watched[watched_count].align = align; watched[watched_count++].frees = 0;
}
// Watches a record shell and the blocks its text value owns (none when inline).
static void watch(void *shell, int64_t bytes, const JetString *text) {
    watched_count = 0;
    watch_block(shell, bytes, 8);
    jet_string_watch_blocks(text, watch_block);
}
// The record shell is freed once while another owner keeps its text alive.
static void shell_only(void) {
    assert(watched[0].frees == 1);
    for (unsigned i = 1; i < watched_count; ++i) assert(watched[i].frees == 0);
}
static void done(void) {
    for (unsigned i = 0; i < watched_count; ++i) assert(watched[i].frees == 1);
    memset(watched, 0, sizeof(watched)); watched_count = 0;
}
// An owned heap text is [count][data,len,cap,cache]; the owner count is the
// word before. The non-empty text here is past the compact sizes.
static int64_t owners(const JetString *t) {
    assert(jet_string_is_owned(t) && !(t->w2 & JET_STRING_COMPACT));
    return *(const int64_t *)(uintptr_t)(jet_string_owner(t) - 8) & INT64_C(0x3fffffffffffffff);
}
static void text(const JetString *value, const char *expected, size_t length) {
    assert(jet_string_len(value) == (int64_t)length);
    if (length) assert(memcmp(jet_string_data(value), expected, length) == 0);
}
// A field or read of `source`'s text: the empty text is inline, a long one
// shares its owner.
static void shares(const JetString *field, const JetString *source) {
    if (jet_string_is_owned(source)) assert(jet_string_owner(field) == jet_string_owner(source));
    else assert(jet_string_is_inline(field) && jet_string_len(field) == 0);
}
// Two renders of one record are apart from each other and from its text `held`:
// neither holds the other's block nor the record's.
static void apart(const JetString *show, const JetString *display, const JetString *held) {
    if (jet_string_is_owned(held)) assert(jet_string_owner(show) != jet_string_owner(held) && jet_string_owner(display) != jet_string_owner(held));
    assert(!jet_string_is_owned(show) || jet_string_owner(show) != jet_string_owner(display));
}
// A rendering is a String value the caller owns.
static void render(JetString value, const char *prefix, const char *raw, size_t length, const char *suffix) {
    size_t pre = strlen(prefix), post = strlen(suffix);
    const unsigned char *data = jet_string_data(&value);
    assert(jet_string_len(&value) == (int64_t)(pre + length + post));
    assert(memcmp(data, prefix, pre) == 0);
    if (length) assert(memcmp(data + pre, raw, length) == 0);
    assert(memcmp(data + pre + length, suffix, post) == 0);
    jet_rt_string_drop(&value);
}
int main(int argc, char **argv) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    if (argc == 2) {
        bool high = strcmp(argv[1], "range-high") == 0;
        if (!high && strcmp(argv[1], "range-low") != 0) return 64;
        int64_t bound = jet_int_owned_from_i64(high ? INT64_MAX : INT64_MIN);
        int64_t outside = high ? jet_int_add(bound, 1) : jet_int_sub(bound, 1);
        JetString store = jet_string_static("store");
        Runtime *unexpected = jet_rt_record_new_jet_service_runtime(&store, outside);
        jet_rt_handle_drop_jet_service_runtime(unexpected);
        jet_rt_int_drop(outside); jet_rt_int_drop(bound);
        return 99; // Canonical narrowing stop must occur in the real constructor.
    }
    assert(argc == 1);
    // Past the compact sizes, so the records share it by owner count.
    static const char raw[] = "path\0\xe9\x9b\xaa of a service store past the compact sizes";
    static const int64_t values[] = {INT64_MIN, -1, 0, INT64_MAX};
    static const char *const decimals[] = {"-9223372036854775808)", "-1)", "0)", "9223372036854775807)"};
    for (unsigned empty = 0; empty < 2; ++empty) {
        size_t length = empty ? 0 : sizeof(raw) - 1;
        JetString input;
        jet_rt_string_from_static_into(&input, raw, (int64_t)length);
        Store *a = jet_rt_record_new_jet_service_state_store(&input);
        Store *b = jet_rt_handle_clone_jet_service_state_store(a);
        // Records are reallocated; constructor and clone share the long text
        // by owner count, and the empty one is inline.
        assert(a != b); shares(&a->path, &input); shares(&b->path, &input);
        if (!empty) assert(owners(&input) == 3);
        jet_rt_string_drop(&input);
        assert(jet_rt_handle_eq_jet_service_state_store(a, b));
        Store fixture = {.path = jet_string_static("other")};
        assert(!jet_rt_handle_eq_jet_service_state_store(a, &fixture));
        // A read of the long path is one more owner of the records' text.
        JetString getter = jet_rt_record_get_jet_service_state_store_path(a);
        shares(&getter, &a->path);
        if (!empty) assert(owners(&a->path) == 3);
        text(&a->path, raw, length); text(&b->path, raw, length);
        JetString show = jet_rt_handle_show_jet_service_state_store(a), display = jet_rt_handle_display_jet_service_state_store(a);
        apart(&show, &display, &a->path);
        render(show, "ServiceStateStore(", raw, length, ")");
        render(display, "ServiceStateStore(", raw, length, ")");
        watch(a, sizeof(Store), &a->path); jet_rt_handle_drop_jet_service_state_store(a); shell_only();
        render(getter, "", raw, length, ""); shell_only();
        watch(b, sizeof(Store), &b->path); jet_rt_handle_drop_jet_service_state_store(b); done();
        for (unsigned i = 0; i < 4; ++i) {
            JetString source;
            jet_rt_string_from_static_into(&source, raw, (int64_t)length);
            int64_t argument = jet_int_owned_from_i64(values[i]);
            Runtime *r = jet_rt_record_new_jet_service_runtime(&source, argument);
            assert(jet_int_owned_to_i64(argument) == values[i]);
            jet_rt_int_drop(argument);
            Runtime *clone = jet_rt_handle_clone_jet_service_runtime(r);
            assert(clone != r); shares(&clone->store, &source); shares(&r->store, &source);
            if (!empty) assert(owners(&source) == 3);
            jet_rt_string_drop(&source);
            assert(r->retention == values[i] && clone->retention == values[i]);
            int64_t first = jet_rt_record_get_jet_service_runtime_retention_ms(r);
            int64_t second = jet_rt_record_get_jet_service_runtime_retention_ms(r);
            assert(jet_int_owned_to_i64(first) == values[i] && jet_int_owned_to_i64(second) == values[i]);
            if (values[i] == INT64_MIN || values[i] == INT64_MAX) assert(first != second);
            jet_rt_int_drop(first); jet_rt_int_drop(second);
            JetString fresh = jet_rt_record_get_jet_service_runtime_store(r);
            shares(&fresh, &r->store);
            if (!empty) assert(owners(&r->store) == 3);
            text(&r->store, raw, length); text(&clone->store, raw, length);
            JetString rs = jet_rt_handle_show_jet_service_runtime(r), rd = jet_rt_handle_display_jet_service_runtime(r);
            apart(&rs, &rd, &r->store);
            char suffix[80]; (void)snprintf(suffix, sizeof(suffix), ", retention_ms=%s", decimals[i]);
            render(rs, "ServiceRuntime(store=", raw, length, suffix);
            render(rd, "ServiceRuntime(store=", raw, length, suffix);
            watch(r, sizeof(Runtime), &r->store); jet_rt_handle_drop_jet_service_runtime(r); shell_only();
            render(fresh, "", raw, length, ""); shell_only(); text(&clone->store, raw, length);
            watch(clone, sizeof(Runtime), &clone->store); jet_rt_handle_drop_jet_service_runtime(clone); done();
        }
    }
    jet_rt_handle_drop_jet_service_state_store(NULL); jet_rt_handle_drop_jet_service_runtime(NULL);
    puts("ServiceValues ownership/getters/render OK");
}
