#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>

#ifdef NDEBUG
#error This witness client requires assertions
#endif

extern void jet_rt_host_arguments(int64_t, char **, char **);
extern int64_t jet_rt_main(void (*)(void));
extern void jet_rt_leak_handle_register(int64_t, int64_t, int64_t);
extern int64_t jet_rt_leak_handle_release(int64_t, int64_t);
extern int64_t jet_rt_leak_handle_live_count(void);
extern int64_t jet_rt_leak_handle_unsafe_count(void);
extern void jet_rt_sentry_scope_enter(int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t);
extern void jet_rt_sentry_scope_leave(int64_t);
extern void jet_rt_leak_provenance_record(int64_t);
extern void jet_rt_leak_provenance_clear(int64_t);
extern int64_t jet_rt_leak_provenance_is_unsafe(int64_t);
extern int64_t jet_rt_leak_provenance_line(int64_t);
extern void jet_rt_leak_witness_summary_counts(int64_t, int64_t, int64_t);
extern void jet_rt_leak_witness_full_report(int64_t, int64_t, int64_t, int64_t);
extern int64_t jet_rt_string_from_static(const void *, int64_t);
extern int64_t witness_work(void);

// Poison every output: an unwritten word must not look like a zero count.
static void summary(int64_t *index, int blocks, int handles, int cycles) {
    int64_t counts[4] = {-2, -2, -2, -2};
    jet_rt_leak_witness_summary_counts((intptr_t)index, blocks, (intptr_t)counts);
    assert(counts[0] == blocks && counts[1] == 0);
    assert(counts[2] == handles && counts[3] == cycles);
}

// Deny fresh mappings only in this child, after startup and table setup.
// Restore the soft limit before cleanup and the real checked exit sweep.
static struct rlimit refuse_maps(void) {
    struct rlimit saved;
    assert(getrlimit(RLIMIT_AS, &saved) == 0);
    struct rlimit limit = saved;
    limit.rlim_cur = 0;
    assert(setrlimit(RLIMIT_AS, &limit) == 0);
    return saved;
}

static void incomplete(void) {
    assert(jet_rt_leak_handle_live_count() == -1);
    assert(jet_rt_leak_handle_unsafe_count() == -1);
    summary(NULL, 0, -1, -1);
}

static void fill_handles(void) {
    for (int id = 1; id <= 2048; ++id) jet_rt_leak_handle_register(id, 4, 0);
    summary(NULL, 0, 2048, 0);
}

static void release_handles(int last) {
    for (int id = 1; id <= last; ++id) assert(jet_rt_leak_handle_release(id, 4) == 1);
    assert(jet_rt_leak_handle_release(last, 4) == -1);
}

static void handles(void) {
    fill_handles();
    jet_rt_leak_handle_register(2049, 4, 0);
    summary(NULL, 0, 2049, 0);
    assert(jet_rt_leak_handle_unsafe_count() == 0);
    release_handles(2049);
    summary(NULL, 0, 0, 0);
}

static void refused_growth(void) {
    fill_handles();
    struct rlimit saved = refuse_maps();
    jet_rt_leak_handle_register(2049, 4, 0);
    assert(setrlimit(RLIMIT_AS, &saved) == 0);
    assert(jet_rt_leak_handle_release(2049, 4) == 0);
    release_handles(2048);
    incomplete(); // Releasing every recorded handle cannot repair a missing entry.
}

// The witness only compares these block addresses and never reads through
// them. Each block's gate line is its number, so growth must keep every entry.
static void raw_blocks(void) {
    int64_t save[7];
    for (int id = 1; id <= 10000; ++id) {
        jet_rt_sentry_scope_enter((intptr_t)save, 1, 1, 0, 0, id, 0, 0);
        jet_rt_leak_provenance_record(id * 16);
        jet_rt_sentry_scope_leave((intptr_t)save);
    }
    for (int id = 1; id <= 10000; ++id) assert(jet_rt_leak_provenance_line(id * 16) == id);
    for (int id = 1; id <= 10000; ++id) {
        jet_rt_leak_provenance_clear(id * 16);
        assert(jet_rt_leak_provenance_is_unsafe(id * 16) == 0);
    }
    summary(NULL, 0, 0, 0);
}

// One object keeps the addresses sorted. Each Cell104 has strong and weak
// owners and live metadata and payload blocks. The index holds address/size
// pairs, then zero marks (all unreached), then the walk stack.
static struct {
    int64_t cells[1025][13];
    int64_t edges[17];
    int64_t empty;
} graph;
static int64_t index_words[4 * (1025 + 2)];

static int prepare(int n) {
    memset(index_words, 0, sizeof index_words);
    for (int i = 0; i < n; ++i) {
        int64_t *cell = graph.cells[i];
        cell[0] = cell[11] = 1;
        cell[7] = cell[8] = (intptr_t)&graph.empty;
        index_words[2*i] = (intptr_t)cell;
        index_words[2*i+1] = sizeof graph.cells[i];
    }
    graph.cells[0][8] = (intptr_t)graph.edges;
    index_words[2*n] = (intptr_t)graph.edges;
    index_words[2*n+1] = sizeof graph.edges;
    index_words[2*n+2] = (intptr_t)&graph.empty;
    index_words[2*n+3] = sizeof graph.empty;
    return n + 2;
}

static void reject_graph(int blocks) {
    summary(index_words, blocks, 0, -1);
    jet_rt_leak_witness_full_report(0, 0, (intptr_t)index_words, blocks);
    incomplete();
}

static void cells(void) {
    summary(index_words, prepare(1024), 0, 0);
    reject_graph(prepare(1025));
}

static void edges(void) {
    int blocks = prepare(18);
    for (int i = 0; i < 16; ++i) graph.edges[i] = (intptr_t)graph.cells[i+1];
    graph.edges[16] = graph.edges[0]; // Duplicate does not consume a slot.
    summary(index_words, blocks, 0, 0);
    graph.edges[16] = (intptr_t)graph.cells[17];
    reject_graph(blocks);
}

static void refused_workspace(void) {
    int blocks = prepare(1);
    graph.edges[0] = (intptr_t)graph.cells[0]; // A real self-cycle, not an empty scan.
    summary(index_words, blocks, 0, 1);
    struct rlimit saved = refuse_maps();
    summary(index_words, blocks, 0, -1);
    jet_rt_leak_witness_full_report(0, 0, (intptr_t)index_words, blocks);
    assert(setrlimit(RLIMIT_AS, &saved) == 0);
    incomplete();
}

static void work(void) { assert(witness_work() == 1); }

// The negative control: one text past inline storage that nothing drops.
static void leak(void) {
    static const char text[] = "witness-planted-leak-long-enough-for-heap-storage";
    work();
    (void)jet_rt_string_from_static(text, sizeof text - 1);
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    void (*entry)(void);
    if (!strcmp(argv[1], "handles.alloc")) entry = handles;
    else if (!strcmp(argv[1], "raw.alloc")) entry = raw_blocks;
    else if (!strcmp(argv[1], "cells.alloc")) entry = cells;
    else if (!strcmp(argv[1], "edges.alloc")) entry = edges;
    else if (!strcmp(argv[1], "growth.alloc")) entry = refused_growth;
    else if (!strcmp(argv[1], "workspace.alloc")) entry = refused_workspace;
    else if (!strcmp(argv[1], "work.alloc")) entry = work;
    else if (!strcmp(argv[1], "leak.alloc")) entry = leak;
    else return 2;
    // Explicit hosts lend an environment only during registration. There
    // is no startup auxiliary vector after its terminating null pointer.
    char record[128];
    int bytes = snprintf(record, sizeof record, "JET_NATIVE_TEST_RECORDS_PATH=%s", argv[1]);
    assert(bytes > 0 && (size_t)bytes < sizeof record);
    char *env[] = {record, NULL, NULL};
    jet_rt_host_arguments(argc, argv, env);
    env[0] = NULL;
    record[0] = '\0';
    return (int)jet_rt_main(entry);
}
