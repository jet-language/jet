#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#error This witness client requires assertions
#endif

extern void jet_rt_host_arguments(int64_t, char **, char **);
extern int64_t jet_rt_main(void (*)(void));
extern void jet_rt_sentry_scope_enter(int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t);
extern void jet_rt_sentry_scope_leave(int64_t);
extern void jet_rt_leak_provenance_record(int64_t);
extern void jet_rt_leak_provenance_clear(int64_t);
extern int64_t jet_rt_leak_provenance_is_unsafe(int64_t);
extern int64_t jet_rt_leak_provenance_line(int64_t);

// Four million blocks, each at its own address, taken and freed in turn while
// one stays live. The witness only compares the addresses. When released
// entries stay in its table, every step walks all of it: over ten times the
// step's limit. The block that stays keeps its line, also where the released
// ones stood in its way.
static void churn(void) {
    int64_t save[7];
    jet_rt_sentry_scope_enter((intptr_t)save, 1, 1, 0, 0, 7, 0, 0);
    jet_rt_leak_provenance_record(16);
    for (int64_t id = 2; id <= 4000000; ++id) {
        jet_rt_leak_provenance_record(id * 16);
        jet_rt_leak_provenance_clear(id * 16);
        if (id % 65536 == 0) {
            assert(jet_rt_leak_provenance_is_unsafe(id * 16) == 0);
            assert(jet_rt_leak_provenance_line(16) == 7);
        }
    }
    // Blocks that share one place: released from the front, the ones behind
    // are still found.
    for (int64_t id = 1; id <= 40; ++id) jet_rt_leak_provenance_record((id << 16) + ((id ^ 5) << 4));
    for (int64_t id = 1; id <= 40; ++id) {
        for (int64_t rest = id; rest <= 40; ++rest) assert(jet_rt_leak_provenance_line((rest << 16) + ((rest ^ 5) << 4)) == 7);
        jet_rt_leak_provenance_clear((id << 16) + ((id ^ 5) << 4));
        assert(jet_rt_leak_provenance_is_unsafe((id << 16) + ((id ^ 5) << 4)) == 0);
    }
    jet_rt_sentry_scope_leave((intptr_t)save);
    assert(jet_rt_leak_provenance_line(16) == 7);
    jet_rt_leak_provenance_clear(16);
}

int main(int argc, char **argv) {
    char *env[] = {"JET_NATIVE_TEST_RECORDS_PATH=churn.alloc", NULL, NULL};
    jet_rt_host_arguments(argc, argv, env);
    return (int)jet_rt_main(churn);
}
