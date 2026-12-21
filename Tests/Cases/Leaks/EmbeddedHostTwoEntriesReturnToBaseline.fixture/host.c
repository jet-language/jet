#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#error This embedded host witness requires assertions
#endif

extern void jet_rt_host_arguments(int64_t, char **, char **);
extern int64_t jet_rt_main(void (*)(void));
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern int64_t jet_rt_string_from_static(const void *, int64_t);
extern void jet_rt_string_drop(int64_t);
extern void jet_rt_process_entry_return(void);
extern int64_t entry_work(void);

static struct { int64_t address, bytes, align; bool live; } ledger[4096];
static size_t ledger_len;
static size_t live_blocks;
static size_t entry_allocs;
static bool tracking;

static void observe_alloc(int64_t address, int64_t bytes, int64_t align) {
    if (!tracking) return;
    assert(address != 0 && bytes > 0 && ledger_len < 4096);
    ledger[ledger_len].address = address;
    ledger[ledger_len].bytes = bytes;
    ledger[ledger_len].align = align;
    ledger[ledger_len].live = true;
    ledger_len++;
    live_blocks++;
    entry_allocs++;
}

static void observe_free(int64_t address, int64_t bytes, int64_t align) {
    if (!tracking) return;
    for (size_t i = ledger_len; i > 0; --i) {
        if (ledger[i - 1].address == address && ledger[i - 1].live) {
            assert(ledger[i - 1].bytes == bytes && ledger[i - 1].align == align);
            ledger[i - 1].live = false;
            live_blocks--;
            return;
        }
    }
    assert(!"untracked or double free");
}

static void run_entry(void) {
    assert(entry_work() == 1);
    int64_t text = jet_rt_string_from_static(
        "embedded-host-entry-payload-past-inline-storage-threshold", 57);
    // An embedded host registered arguments without own-main ownership, so
    // jet_rt_process_entry_return must not disable subsequent frees.
    jet_rt_process_entry_return();
    jet_rt_string_drop(text);
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    char record[128];
    int bytes = snprintf(record, sizeof record, "JET_NATIVE_TEST_RECORDS_PATH=%s", argv[1]);
    assert(bytes > 0 && (size_t)bytes < sizeof record);
    char *env[] = {record, NULL, NULL};
    jet_rt_host_arguments(argc, argv, env);
    env[0] = NULL;
    record[0] = '\0';

    assert(jet_rt_alloc_check_observe(
        (int64_t)(uintptr_t)observe_alloc,
        (int64_t)(uintptr_t)observe_free) == 1);

    tracking = true;
    size_t baseline = live_blocks;
    assert(baseline == 0);

    entry_allocs = 0;
    assert(jet_rt_main(run_entry) == 0);
    assert(entry_allocs > 0);
    size_t after_first = live_blocks;
    assert(after_first == baseline);

    ledger_len = 0;
    entry_allocs = 0;
    assert(jet_rt_main(run_entry) == 0);
    assert(entry_allocs > 0);
    size_t after_second = live_blocks;
    assert(after_second == baseline);

    tracking = false;
    printf("embedded two entries: baseline=%zu after_first=%zu after_second=%zu\n",
           baseline, after_first, after_second);
    return 0;
}
