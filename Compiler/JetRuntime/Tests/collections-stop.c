// Test-only C callbacks: real budget stops before and after writing an item.
// The linked Jet fixture counts its own bounded, single-thread slab payloads.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

extern char **environ;
extern void jet_rt_host_arguments(int64_t argc, char **argv, char **envp);
extern bool jet_rt_comptime_begin(uint64_t fuel, uint64_t depth);
extern void jet_rt_comptime_work(uint64_t units);
extern void jet_rt_comptime_end(void);
extern uint64_t jet_rt_session_propagate(void);
extern void jet_rt_string_from_static_into(int64_t out, int64_t data, int64_t length);
extern void jet_rt_free(int64_t address, int64_t size, int64_t alignment);
extern void collections_stop_test(int64_t family, int64_t unary, int64_t binary,
                                  int64_t show, int64_t release, int64_t list_drop,
                                  int64_t clone);
extern void collections_stop_restored(void);
extern void collections_stop_warm(void);
static int calls, stop_at, releases, lists_dropped;
// The stopped request's records stay with the request root until the next
// begin, so the live totals are checked inside a fresh, unstopped session.
static void check_restored(void) {
    assert(jet_rt_comptime_begin(UINT64_C(1000000), UINT64_C(1000)));
    collections_stop_restored();
    jet_rt_comptime_end();
}
static bool stopped(void) {
    ++calls;
    if (calls == stop_at) jet_rt_comptime_work(UINT64_C(1000001));
    return jet_rt_session_propagate() != 0;
}
static int64_t unary(int64_t env, int64_t input, int64_t output) {
    (void)env;
    if (!stopped()) *(int64_t *)(intptr_t)output = *(int64_t *)(intptr_t)input;
    return 0;
}
static int64_t binary(int64_t env, int64_t a, int64_t b, int64_t output) {
    (void)env; (void)a; (void)b;
    if (!stopped()) *(unsigned char *)(intptr_t)output = 0;
    return 0;
}
static int64_t show(int64_t input, int64_t out) {
    (void)input;
    // Poison must never be read or dropped by join on the stopped edge.
    int64_t *words = (int64_t *)(intptr_t)out;
    if (stopped()) { words[0] = words[1] = words[2] = 1; return 0; }
    static const char text[] = "x";
    jet_rt_string_from_static_into(out, (int64_t)(intptr_t)text, 1);
    return 0;
}
static void release(int64_t env) {
    (void)env;
    ++releases;
}
// Compiled descriptors carry clone glue; the inert word payload copies.
static void word_clone(int64_t input, int64_t output) {
    *(int64_t *)(intptr_t)output = *(int64_t *)(intptr_t)input;
}
static void list_drop(int64_t slot) {
    int64_t *header = (int64_t *)(intptr_t)slot;
    if (header[1]) jet_rt_free(header[2], header[1] * 8, 8);
    header[0] = header[1] = header[2] = 0;
    ++lists_dropped;
}
extern int64_t jet_rt_alloc(int64_t size, int64_t alignment);
extern void jet_rt_progress_state_advance(int64_t state);
extern void collections_review_test(int64_t family, int64_t unary, int64_t clone,
                                    int64_t drop, int64_t box_drop, int64_t equal, int64_t predicate);
static int review_family, clones, drops, hooks, advances;
static bool stop_after_write;
static int64_t armed;
void coll_stop_arm(int64_t address) { assert(!armed); armed = address; }
void coll_stop_after_free(int64_t address) {
    if (armed && address == armed) {
        armed = 0;
        ++hooks;
        jet_rt_comptime_work(UINT64_C(1000001));
    }
}
void coll_stop_progress_advance(int64_t state) {
    jet_rt_progress_state_advance(state);
    ++advances;
    jet_rt_comptime_work(UINT64_C(1000001));
}
static void owned_clone(int64_t input, int64_t output) {
    int64_t payload = jet_rt_alloc(8, 8);
    *(int64_t *)(intptr_t)payload = **(int64_t **)(intptr_t)input;
    *(int64_t *)(intptr_t)output = payload;
    ++clones;
}
static int64_t owned_equal(int64_t a, int64_t b) {
    return **(int64_t **)(intptr_t)a == **(int64_t **)(intptr_t)b;
}
static void owned_drop(int64_t slot) {
    int64_t *word = (int64_t *)(intptr_t)slot;
    assert(*word);
    jet_rt_free(*word, 8, 8);
    *word = 0;
    ++drops;
}
static void boxed_drop(int64_t slot) {
    int64_t box = *(int64_t *)(intptr_t)slot;
    assert(*(int64_t *)(intptr_t)box == 0);
    owned_drop(box + 8);
    jet_rt_free(box, 16, 8);
}
static int64_t owned_unary(int64_t env, int64_t input, int64_t output) {
    (void)env;
    if (review_family == 7 || review_family == 8) {
        int64_t box = jet_rt_alloc(16, 8);
        *(int64_t *)(intptr_t)box = 0;
        *(int64_t *)(intptr_t)(box + 8) = jet_rt_alloc(8, 8);
        *(int64_t *)(intptr_t)output = box;
        coll_stop_arm(box);
    } else if (stop_after_write) {
        ++calls;
        owned_clone(input, output);
    } else if (!stopped()) {
        owned_clone(input, output);
    }
    return 0;
}
int main(int argc, char **argv) {
    jet_rt_host_arguments(argc, argv, environ);
    collections_stop_warm();
    for (int family = 0; family != 13; ++family) {
        calls = releases = lists_dropped = 0;
        stop_at = family == 0 || family == 9 ? 1 : 2;
        assert(jet_rt_comptime_begin(UINT64_C(1000000), UINT64_C(1000)));
        collections_stop_test(family, (int64_t)(intptr_t)unary,
                              (int64_t)(intptr_t)binary, (int64_t)(intptr_t)show,
                              (int64_t)(intptr_t)release, (int64_t)(intptr_t)list_drop,
                              (int64_t)(intptr_t)word_clone);
        assert(calls == stop_at);
        assert(releases == (family == 8 ? 0 : family >= 11 ? 2 : 1));
        if (family == 7) assert(lists_dropped == 1);
        jet_rt_comptime_end();
        assert(jet_rt_session_propagate() == 0);
        check_restored();
        printf("family %d: live payloads restored\n", family);
    }
    for (review_family = 0; review_family != 11; ++review_family) {
        calls = clones = drops = hooks = advances = 0;
        armed = 0;
        stop_after_write = review_family == 4 || review_family == 5;
        stop_at = review_family == 0 ? 3 :
                  review_family == 1 || review_family == 3 ||
                  review_family == 5 || review_family == 6 ? 2 : 1;
        // Each pull charges the list, then the map. Leave the last list
        // charge intact so the map exhausts fuel with a live output.
        uint64_t fuel = stop_after_write ? (uint64_t)(2 * stop_at - 1) : UINT64_C(1000000);
        assert(jet_rt_comptime_begin(fuel, UINT64_C(1000)));
        collections_review_test(review_family, (int64_t)(intptr_t)owned_unary,
                                (int64_t)(intptr_t)owned_clone,
                                (int64_t)(intptr_t)owned_drop,
                                (int64_t)(intptr_t)boxed_drop,
                                (int64_t)(intptr_t)owned_equal, (int64_t)(intptr_t)binary);
        assert(jet_rt_session_propagate() != 0);
        assert(!armed);
        if (review_family <= 6) assert(calls == stop_at);
        if (review_family >= 2 && review_family <= 5) {
            assert(clones == stop_at - (stop_after_write ? 0 : 1));
            assert(drops == 3 + clones); // All inputs, including unread ones, and every output.
        }
        if (review_family >= 7 && review_family <= 9) assert(hooks == 1 && drops == (review_family == 9 ? 1 : 2));
        if (review_family == 10) assert(advances == 1 && drops == 1);
        jet_rt_comptime_end();
        assert(jet_rt_session_propagate() == 0);
        check_restored();
        printf("review %d: live payloads restored\n", review_family);
    }
    return 0;
}
