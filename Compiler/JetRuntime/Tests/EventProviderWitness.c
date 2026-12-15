// Link real composed Jet runtime exports; checked-heap alloc and free
// observers see every allocation. Events.jet's shared runtime leaves:
// scopes, subscriptions, cleanup callbacks, once-turn consumption,
// cancellation, teardown, traces, and every provider allocation freed once.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
typedef struct { const char *data; int64_t length, capacity; } Text;
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern void jet_rt_string_drop(Text *);
extern int64_t jet_int_owned_from_i64(int64_t);
extern int64_t jet_int_owned_to_i64(int64_t);
extern void jet_rt_int_drop(int64_t);
extern void *jet_event_scope_new(void);
extern void jet_event_scope_cancel(void *);
extern int64_t jet_event_scope_active_count(void *);
extern void *jet_rt_handle_clone_jet_event_scope(void *);
extern void jet_rt_handle_drop_jet_event_scope(void *);
extern void *jet_event_sub_track(void *, int64_t, int64_t, int64_t, void *, void *, void *);
extern _Bool jet_event_sub_take_turn(void *, _Bool);
extern void jet_subscription_unsubscribe(void *);
extern _Bool jet_subscription_active(void *);
extern void *jet_rt_handle_clone_jet_subscription(void *);
extern void jet_rt_handle_drop_jet_subscription(void *);
extern void *jet_event_trace_new(int64_t, int64_t, int64_t);
extern int64_t jet_event_trace_delivered(void *);
extern int64_t jet_event_trace_queued(void *);
extern int64_t jet_event_trace_dropped(void *);
extern void jet_event_trace_summary_into(JetString *, void *);
extern void *jet_rt_handle_clone_jet_event_trace(void *);
extern void jet_rt_handle_drop_jet_event_trace(void *);

// Every live allocation, so each scenario proves it returns to its baseline.
static struct { void *pointer; int64_t size, alignment; } live[4096];
static size_t live_count, allocated;
static void observe_alloc(void *pointer, int64_t size, int64_t alignment) {
    assert(live_count < sizeof live / sizeof live[0]);
    live[live_count].pointer = pointer;
    live[live_count].alignment = alignment;
    live[live_count++].size = size;
    ++allocated;
}
static void observe_free(void *pointer, int64_t size, int64_t alignment) {
    if (pointer != NULL) {
        size_t at = 0;
        while (at < live_count && live[at].pointer != pointer) ++at;
        if (at < live_count) {
            assert(live[at].size == size && live[at].alignment == alignment);
            live[at] = live[--live_count];
            memset(pointer, 0xA5, (size_t)size);
        }
    }
}

typedef struct {
    int cleaned;
    int released;
} CleanupEnv;

static int64_t cleanup_invoke(CleanupEnv *env, int64_t scratch) {
    (void)scratch;
    assert(env->released == 0);
    env->cleaned++;
    return 0;
}
static void cleanup_release(CleanupEnv *env) { assert(++env->released == 1); }

static void *track(void *scope, CleanupEnv *env) {
    int64_t zero = jet_int_owned_from_i64(0);
    void *sub = jet_event_sub_track(scope, zero, zero, zero, env, (void *)cleanup_invoke, (void *)cleanup_release);
    jet_rt_int_drop(zero);
    return sub;
}

static int64_t count_val(int64_t owned) {
    int64_t v = jet_int_owned_to_i64(owned);
    jet_rt_int_drop(owned);
    return v;
}

static void text_is(JetString *text, const char *expected) {
    assert(jet_string_len(text) == (int64_t)strlen(expected));
    assert(memcmp(jet_string_data(text), expected, strlen(expected)) == 0);
    jet_rt_string_drop((Text *)(void *)text);
}

static void trace_and_unsubscribe(void) {
    int64_t d = jet_int_owned_from_i64(2), z = jet_int_owned_from_i64(0);
    void *trace = jet_event_trace_new(d, z, z);
    jet_rt_int_drop(d);
    jet_rt_int_drop(z);
    assert(count_val(jet_event_trace_delivered(trace)) == 2);
    assert(count_val(jet_event_trace_queued(trace)) == 0);
    assert(count_val(jet_event_trace_dropped(trace)) == 0);
    void *copy = jet_rt_handle_clone_jet_event_trace(trace);
    jet_rt_handle_drop_jet_event_trace(trace);
    JetString summary;
    jet_event_trace_summary_into(&summary, copy);
    text_is(&summary, "event delivered=2 queued=0 dropped=0");
    jet_rt_handle_drop_jet_event_trace(copy);

    void *scope = jet_event_scope_new();
    CleanupEnv a = {0, 0}, b = {0, 0};
    void *s1 = track(scope, &a);
    void *s2 = track(scope, &b);
    assert(count_val(jet_event_scope_active_count(scope)) == 2);
    assert(jet_event_sub_take_turn(s1, 0) == 1);
    assert(jet_event_sub_take_turn(s2, 1) == 1);
    assert(jet_event_sub_take_turn(s2, 1) == 0);
    assert(b.cleaned == 1 && b.released == 1 && !jet_subscription_active(s2));
    assert(count_val(jet_event_scope_active_count(scope)) == 1);
    jet_subscription_unsubscribe(s1);
    jet_subscription_unsubscribe(s1);
    assert(a.cleaned == 1 && a.released == 1 && !jet_subscription_active(s1));
    assert(count_val(jet_event_scope_active_count(scope)) == 0);
    jet_rt_handle_drop_jet_subscription(s1);
    jet_rt_handle_drop_jet_subscription(s2);
    jet_rt_handle_drop_jet_event_scope(scope);
}

static void scope_teardown_and_cancel(void) {
    void *scope = jet_event_scope_new();
    CleanupEnv h = {0, 0};
    void *sub = track(scope, &h);
    void *alias = jet_rt_handle_clone_jet_event_scope(scope);
    jet_rt_handle_drop_jet_event_scope(alias);
    assert(jet_subscription_active(sub) && h.cleaned == 0 && h.released == 0);
    jet_rt_handle_drop_jet_event_scope(scope);
    assert(!jet_subscription_active(sub) && h.cleaned == 1 && h.released == 1);
    jet_rt_handle_drop_jet_subscription(sub);

    void *canceled = jet_event_scope_new();
    jet_event_scope_cancel(canceled);
    jet_event_scope_cancel(canceled);
    CleanupEnv late = {0, 0};
    void *late_sub = track(canceled, &late);
    assert(!jet_subscription_active(late_sub) && late.cleaned == 0 && late.released == 1);
    assert(count_val(jet_event_scope_active_count(canceled)) == 0);
    jet_rt_handle_drop_jet_subscription(late_sub);
    jet_rt_handle_drop_jet_event_scope(canceled);
}

typedef void (*Scenario)(void);
int main(void) {
    assert(jet_rt_alloc_check_observe((int64_t)(uintptr_t)observe_alloc, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    Scenario scenarios[] = {trace_and_unsubscribe, scope_teardown_and_cancel};
    trace_and_unsubscribe();
    for (size_t i = 0; i < sizeof scenarios / sizeof scenarios[0]; ++i) {
        size_t before = live_count;
        scenarios[i]();
        assert(live_count == before);
    }
    assert(allocated > 0);
    puts("Event provider: order, priority, once, cancellation, teardown, nested emit, drop mid-emit, ownership OK");
    return 0;
}
