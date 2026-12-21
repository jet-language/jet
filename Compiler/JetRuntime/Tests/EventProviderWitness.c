// The runtime owns the async queue, dispatch frames and reports. Listener
// selection, once handling and subscription lifetimes belong to Core.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"

#define WORD(p) ((int64_t)(uintptr_t)(p))
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern void jet_rt_string_drop(int64_t);
extern int64_t jet_int_owned_from_i64(int64_t);
extern int64_t jet_int_owned_to_i64(int64_t);
extern void jet_rt_int_drop(int64_t);
extern void jet_rt_host_arguments(int64_t, int64_t, int64_t);
extern int64_t jet_rt_control_new(void);
extern void jet_rt_control_enter(int64_t, int64_t);
extern void jet_rt_control_leave(int64_t);
extern void jet_rt_scheduler_control_drop(int64_t);
extern int64_t jet_rt_native_task_join(int64_t, int64_t, int64_t);
extern int64_t jet_async_event_new_raw(int64_t, int64_t, int64_t, int64_t);
extern int64_t jet_rt_handle_clone_jet_async_event(int64_t);
extern void jet_rt_handle_drop_jet_async_event(int64_t);
extern void jet_async_event_retain_raw(int64_t);
extern void jet_async_event_release_raw(int64_t);
extern void jet_async_event_cancel_raw(int64_t);
extern int64_t jet_async_event_queued_count_raw(int64_t);
extern int64_t jet_async_event_running_count_raw(int64_t);
extern int64_t jet_async_event_blocked_count_raw(int64_t);
extern int64_t jet_async_event_emit_raw(int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t);
extern int64_t jet_async_frame_payload(int64_t);
extern void jet_async_frame_begin(int64_t, int64_t, int64_t, int64_t, int64_t);
extern void jet_async_frame_delivered(int64_t);
extern void jet_async_frame_failed(int64_t, int64_t, int64_t, bool);
extern bool jet_dispatch_report_accepted_raw(int64_t);
extern int64_t jet_dispatch_report_state_raw(int64_t);
extern int64_t jet_dispatch_report_queued_raw(int64_t);
extern int64_t jet_dispatch_report_delivered_handlers_raw(int64_t);
extern int64_t jet_dispatch_report_failure_count_raw(int64_t);
extern void jet_dispatch_report_failure_handler_into_raw(int64_t, int64_t, int64_t, int64_t);
extern void jet_dispatch_report_failure_panic_message_raw_into(int64_t, int64_t, int64_t);
extern void jet_dispatch_report_summary_raw_into(int64_t, int64_t);
extern void jet_rt_handle_drop_jet_dispatch_report(int64_t);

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

static int64_t take_int(int64_t owned) {
    int64_t v = jet_int_owned_to_i64(owned);
    jet_rt_int_drop(owned);
    return v;
}

// Single-word payload, error and transferred report handle. No clone/drop glue.
static const int64_t meta[9] = {8, 0, 0, 0, 0, 0, INT64_C(274877906946), 0, 0};
static int64_t new_event(void) {
    int64_t descriptor = jet_int_owned_from_i64(WORD(meta));
    int64_t event = jet_async_event_new_raw(1, 0, 17, descriptor);
    jet_rt_int_drop(descriptor);
    return event;
}

static void empty_queue(int64_t event) {
    assert(take_int(jet_async_event_queued_count_raw(event)) == 0);
    assert(take_int(jet_async_event_running_count_raw(event)) == 0);
    assert(take_int(jet_async_event_blocked_count_raw(event)) == 0);
}

static void ownership(void) {
    int64_t event = new_event(), owner = jet_int_owned_to_i64(event);
    int64_t alias = jet_rt_handle_clone_jet_async_event(owner);
    jet_async_event_retain_raw(event);
    jet_rt_handle_drop_jet_async_event(owner);
    empty_queue(event);
    jet_rt_handle_drop_jet_async_event(alias);
    // The cancellation reference outlives the last owner, not the reverse.
    jet_async_event_cancel_raw(event);
    jet_async_event_cancel_raw(event);
    empty_queue(event);
    jet_async_event_release_raw(event);
    jet_rt_int_drop(event);
}

enum State { DELIVERED = 0, HANDLER_FAILED = 1, CANCELED = 5 };
typedef struct { enum State state; int calls, releases; } Env;

static int64_t dispatch(int64_t env, int64_t arg, int64_t out) {
    (void)out;
    Env *context = (Env *)(uintptr_t)env;
    assert(context->calls++ == 0 && context->releases == 0);
    int64_t frame = *(int64_t *)(uintptr_t)arg;
    int64_t payload = take_int(jet_async_frame_payload(frame));
    assert(*(int64_t *)(uintptr_t)payload == 42);
    jet_async_frame_begin(frame, 0, 1, 2, 0);
    if (context->state == HANDLER_FAILED) {
        int64_t error = 73, filled = 1;
        int64_t slot = jet_int_owned_from_i64(WORD(&error)), fill = jet_int_owned_from_i64(WORD(&filled));
        jet_async_frame_failed(frame, slot, fill, false);
        assert(filled == 0);
        jet_rt_int_drop(slot);
        jet_rt_int_drop(fill);
    } else {
        jet_async_frame_delivered(frame);
    }
    return 0;
}

static void release(int64_t env) {
    Env *context = (Env *)(uintptr_t)env;
    assert(context->releases++ == 0);
}

static void emit(int64_t event, enum State state, const char *expected) {
    Env context = {state, 0, 0};
    int64_t payload = 42, filled = 1, report = 0;
    int64_t slot = jet_int_owned_from_i64(WORD(&payload)), fill = jet_int_owned_from_i64(WORD(&filled));
    int64_t descriptor = jet_int_owned_from_i64(WORD(meta));
    int64_t task = take_int(jet_async_event_emit_raw(event, slot, fill, descriptor, descriptor,
                                                    WORD(&context), WORD(dispatch), WORD(release)));
    jet_rt_int_drop(descriptor);
    assert(filled == 0);
    assert(jet_rt_native_task_join(task, 0, WORD(&report)) == 1 && report != 0);
    bool accepted = state != CANCELED;
    assert(context.calls == accepted && context.releases == 1);
    empty_queue(event);
    int64_t handle = jet_int_owned_from_i64(report);
    assert(jet_dispatch_report_accepted_raw(handle) == accepted);
    assert(take_int(jet_dispatch_report_state_raw(handle)) == state);
    assert(take_int(jet_dispatch_report_queued_raw(handle)) == accepted);
    assert(take_int(jet_dispatch_report_delivered_handlers_raw(handle)) == accepted);
    assert(take_int(jet_dispatch_report_failure_count_raw(handle)) == (state == HANDLER_FAILED));
    if (state == HANDLER_FAILED) {
        jet_dispatch_report_failure_handler_into_raw(handle, 0, slot, fill);
        assert(filled == 1 && payload == 73);
    }
    jet_rt_int_drop(slot);
    jet_rt_int_drop(fill);
    JetString summary;
    jet_dispatch_report_summary_raw_into(WORD(&summary), handle);
    jet_rt_int_drop(handle);
    jet_rt_handle_drop_jet_dispatch_report(report);
    assert(jet_string_len(&summary) == (int64_t)strlen(expected));
    assert(memcmp(jet_string_data(&summary), expected, strlen(expected)) == 0);
    jet_rt_string_drop(WORD(&summary));
}

int main(int argc, char **argv, char **envp) {
    // Run the scheduler separately from the single-threaded allocation observer.
    if (argc == 2 && strcmp(argv[1], "dispatch") == 0) {
        jet_rt_host_arguments(argc, WORD(argv), WORD(envp));
        int64_t control = jet_rt_control_new(), save[4] = {0};
        jet_rt_control_enter(control, WORD(save));
        int64_t event = new_event();
        emit(event, DELIVERED, "queued -> running -> handler:0:delivered -> terminal:Delivered");
        emit(event, HANDLER_FAILED, "queued -> running -> handler:0:failed -> terminal:HandlerFailed");
        jet_async_event_cancel_raw(event);
        emit(event, CANCELED, "terminal:Canceled");
        jet_rt_handle_drop_jet_async_event(take_int(event));
        jet_rt_control_leave(WORD(save));
        jet_rt_scheduler_control_drop(control);
    } else {
        assert(argc == 1);
        assert(jet_rt_alloc_check_observe(WORD(observe_alloc), WORD(observe_free)) == 1);
        jet_rt_alloc_init();
        ownership();
        size_t before = live_count, start = allocated;
        ownership();
        assert(live_count == before && allocated > start);
    }
    puts("Event provider: async queue ownership and cancellation OK");
    return 0;
}
