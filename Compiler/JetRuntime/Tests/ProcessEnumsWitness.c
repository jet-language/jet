// Link real Jet runtime object. No provider mocks.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
typedef struct { int64_t tag; } Enum;
typedef struct { const char *data; int64_t len, capacity; } Text;
_Static_assert(sizeof(Enum) == 8, "shared native enum shell");
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Enum *jet_rt_handle_clone_process_resource_limit(const Enum *);
extern void jet_rt_handle_drop_process_resource_limit(Enum *);
extern bool jet_rt_handle_eq_process_resource_limit(const Enum *, const Enum *);
JET_STRING_INTO(jet_rt_handle_show_process_resource_limit, const Enum *)
JET_STRING_INTO(jet_rt_handle_display_process_resource_limit, const Enum *)
JET_STRING_INTO(jet_rt_handle_debug_process_resource_limit, const Enum *)
extern Enum *jet_rt_record_new_process_resource_limit_wall_time(void);
extern Enum *jet_rt_record_new_process_resource_limit_cpu_time(void);
extern Enum *jet_rt_record_new_process_resource_limit_memory(void);
extern Enum *jet_rt_record_new_process_resource_limit_open_files(void);
extern Enum *jet_rt_record_new_process_resource_limit_output(void);
extern Enum *jet_rt_handle_clone_process_stream_mode(const Enum *);
extern void jet_rt_handle_drop_process_stream_mode(Enum *);
extern bool jet_rt_handle_eq_process_stream_mode(const Enum *, const Enum *);
extern void jet_rt_string_drop(Text *);
static void *watched;
static unsigned frees, intercepted;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *pointer, int64_t bytes, int64_t align) {
    ++intercepted;
    if (pointer == watched) { assert(bytes == 8 && align == 8); assert(++frees == 1); }
}
// A rendering is a String value the caller owns; a variant's fixed name holds
// no heap block (inline or static).
static void text(JetString owned, const char *expected) {
    assert(jet_string_len(&owned) == (int64_t)strlen(expected));
    assert(memcmp(jet_string_data(&owned), expected, strlen(expected)) == 0);
    assert(jet_string_owner(&owned) == 0);
    jet_rt_string_drop((Text *)(void *)&owned);
}
int main(void) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    static const char *human[] = {"wall time", "CPU time", "memory", "open file handles", "output"};
    static const char *debug[] = {"WallTime", "CPUTime", "Memory", "OpenFiles", "Output"};
    static Enum *(*const made[])(void) = {
        jet_rt_record_new_process_resource_limit_wall_time,
        jet_rt_record_new_process_resource_limit_cpu_time,
        jet_rt_record_new_process_resource_limit_memory,
        jet_rt_record_new_process_resource_limit_open_files,
        jet_rt_record_new_process_resource_limit_output,
    };
    jet_rt_alloc_init();
    // Each variant's constructor builds a fresh limit holding its position.
    for (int64_t tag = 0; tag < 5; ++tag) {
        Enum *built = made[tag]();
        assert(built->tag == tag);
        text(jet_rt_handle_debug_process_resource_limit(built), debug[tag]);
        watched = built; frees = 0;
        jet_rt_handle_drop_process_resource_limit(built);
        assert(frees == 1); watched = NULL;
    }
    // Borrow native value fixtures for clone, equality and render.
    for (int64_t tag = 0; tag < 5; ++tag) {
        Enum value = {tag};
        Enum *clone = jet_rt_handle_clone_process_resource_limit(&value);
        assert(clone != &value && clone->tag == tag);
        assert(jet_rt_handle_eq_process_resource_limit(&value, clone));
        for (int64_t other = 0; other < 5; ++other) {
            Enum different = {other};
            assert(jet_rt_handle_eq_process_resource_limit(&value, &different) == (tag == other));
        }
        value.tag = (tag + 1) % 5;
        assert(clone->tag == tag && !jet_rt_handle_eq_process_resource_limit(&value, clone));
        text(jet_rt_handle_show_process_resource_limit(clone), human[tag]);
        text(jet_rt_handle_display_process_resource_limit(clone), human[tag]);
        text(jet_rt_handle_debug_process_resource_limit(clone), debug[tag]);
        watched = clone; frees = 0;
        jet_rt_handle_drop_process_resource_limit(clone);
        assert(frees == 1); watched = NULL;
    }
    for (int64_t tag = 0; tag < 3; ++tag) {
        Enum value = {tag};
        Enum *clone = jet_rt_handle_clone_process_stream_mode(&value);
        assert(clone != &value && clone->tag == tag && jet_rt_handle_eq_process_stream_mode(&value, clone));
        for (int64_t other = 0; other < 3; ++other) {
            Enum different = {other};
            assert(jet_rt_handle_eq_process_stream_mode(&value, &different) == (tag == other));
        }
        value.tag = (tag + 1) % 3;
        assert(clone->tag == tag && !jet_rt_handle_eq_process_stream_mode(&value, clone));
        watched = clone; frees = 0;
        jet_rt_handle_drop_process_stream_mode(clone);
        assert(frees == 1); watched = NULL;
    }
    jet_rt_handle_drop_process_resource_limit(NULL);
    jet_rt_handle_drop_process_stream_mode(NULL);
    assert(intercepted > 0);
    puts("ProcessEnums ownership/equality/render OK");
}
