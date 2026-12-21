// Raw producer ABI witnesses; source-policy behavior is tested by Core goldens.
// No foreign owner layout and no simulated stop: use the actual comptime rail.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef intptr_t Word;
typedef struct { Word stride, clone, drop, show, equal, compare, kind, child0, child1; } Meta;
typedef struct { Word payload, next, release, width; } Adapter;
typedef struct { int at, releases, clones, stop_at, moved_stop_at; } Source;
static int drops;
extern Word jet_rt_native_iter_iterator_source(Word, Word, Word);
extern Word jet_rt_native_iter_pull(Word, Word);
extern void jet_rt_native_iter_to_list(Word, Word);
extern Word jet_rt_native_iter_from_list(Word, Word, Word);
extern void jet_rt_native_iter_drop(Word);
extern Word jet_rt_string_from_static(Word, Word);
extern Word jet_rt_string_clone(Word);
extern Word jet_rt_string_byte_len(Word);
extern Word jet_rt_string_data(Word);
extern void jet_rt_string_drop(Word);
extern bool jet_rt_comptime_begin(uint64_t, uint64_t);
extern void jet_rt_comptime_work(uint64_t);
extern void jet_rt_comptime_end(void);
extern Word jet_rt_session_propagate(void);
static Word text_clone(Word from, Word to) {
    *(Word *)to = jet_rt_string_clone(*(Word *)from);
    return 0;
}
static Word text_drop(Word slot) {
    ++drops;
    jet_rt_string_drop(*(Word *)slot);
    return 0;
}
static Word next(Word raw, Word out) {
    Source *source = (Source *)raw;
    if (++source->at == source->stop_at) {
        jet_rt_comptime_work(UINT64_C(1000001));
        assert(jet_rt_session_propagate());
        return -1; // Deliberately do not initialize out.
    }
    // The source owns CRLF policy; preserve exactly its produced slot bytes.
    static const char *const lines[] = {"CRLF-stripped", "tail-without-newline"};
    if (source->at > 2) return 0;
    const char *line = lines[source->at - 1];
    *(Word *)out = jet_rt_string_from_static((Word)line, (Word)strlen(line));
    if (source->at == source->moved_stop_at) {
        jet_rt_comptime_work(UINT64_C(1000001));
        assert(jet_rt_session_propagate());
    }
    return 1;
}
static Word release(Word raw) { ++((Source *)raw)->releases; return 0; }
static Word clone(Word raw) { ++((Source *)raw)->clones; return raw; }
static void value(Word iter, const char *expected) {
    Word slot = 0;
    assert(jet_rt_native_iter_pull(iter, (Word)&slot) == 1);
    Word length = jet_rt_string_byte_len(slot);
    assert(length == (Word)strlen(expected));
    assert(memcmp((void *)jet_rt_string_data(slot), expected, (size_t)length) == 0);
    text_drop((Word)&slot);
}
// An inline cursor receives the final payload address on both calls.
static Word inline_next(Word payload, Word out) { return next(*(Word *)payload, out); }
static Word inline_release(Word payload) { return release(*(Word *)payload); }
static Word cursor(Source *source, Meta *meta, Word mode) {
    Word payload = (Word)source;
    Adapter adapter = {payload, (Word)next, (Word)release, 0};
    if (mode & 4) {
        adapter = (Adapter){(Word)&payload, (Word)inline_next, (Word)inline_release, sizeof payload};
    }
    return jet_rt_native_iter_iterator_source((Word)&adapter, mode, (Word)meta);
}

// File and stdin keep a lazy borrow. Materialize the snapshot explicitly
// via the consuming list boundary, so the stored rows outlive that borrow.
static Word snapshot(Source *source, Meta *meta, bool by_frame) {
    Word borrowed = cursor(source, meta, by_frame ? 4 : 0);
    assert(source->at == 0 && source->releases == 0);
    Word header[3] = {0};
    jet_rt_native_iter_to_list(borrowed, (Word)header);
    if (jet_rt_session_propagate()) {
        assert(!header[0] && !header[1] && !header[2]);
        return 0;
    }
    Word stored = jet_rt_native_iter_from_list((Word)header, (Word)meta, 1);
    assert(!header[0] && !header[1] && !header[2]);
    return stored;
}

int main(void) {
    Meta meta = {8, (Word)text_clone, (Word)text_drop, 0, 0, 0, 5, 0, 0};
    Word slot = 0;
    // File and process handles use a word. An aggregate input or user
    // cursor moves its payload inline. All four share the pull contract.
    for (size_t family = 0; family < 4; ++family) {
        bool by_frame = family == 1 || family == 3;
        Source source = {0};
        Word iter = cursor(&source, &meta, by_frame ? 5 : 1);
        assert(source.at == 0); // Owned construction is lazy.
        value(iter, "CRLF-stripped");
        value(iter, "tail-without-newline");
        assert(!jet_rt_native_iter_pull(iter, (Word)&slot));
        assert(!jet_rt_native_iter_pull(iter, (Word)&slot)); // Fused EOF: no callback again.
        assert(source.at == 3);
        jet_rt_native_iter_drop(iter);
        assert(source.releases == 1);
        source = (Source){0};
        iter = cursor(&source, &meta, by_frame ? 5 : 1);
        jet_rt_native_iter_drop(iter); // No pull, exactly one release.
        assert(source.at == 0 && source.releases == 1);
        source = (Source){.stop_at = 2};
        assert(jet_rt_comptime_begin(UINT64_C(1000000), UINT64_C(1000)));
        iter = cursor(&source, &meta, by_frame ? 5 : 1);
        value(iter, "CRLF-stripped");
        assert(!jet_rt_native_iter_pull(iter, (Word)&slot));
        assert(jet_rt_session_propagate());
        jet_rt_native_iter_drop(iter);
        assert(source.releases == 1);
        jet_rt_comptime_end();
        source = (Source){.moved_stop_at = 1};
        drops = 0;
        assert(jet_rt_comptime_begin(UINT64_C(1000000), UINT64_C(1000)));
        iter = cursor(&source, &meta, by_frame ? 5 : 1);
        assert(!jet_rt_native_iter_pull(iter, (Word)&slot)); // iter_pull drops moved output.
        assert(jet_rt_session_propagate() && drops == 1);
        jet_rt_native_iter_drop(iter);
        assert(source.releases == 1 && drops == 1);
        jet_rt_comptime_end();
    }
    for (size_t family = 0; family < 2; ++family) {
        Source source = {0};
        Word iter = snapshot(&source, &meta, family == 1);
        assert(source.at == 3 && source.releases == 0); // Borrowed eager snapshot.
        value(iter, "CRLF-stripped");
        jet_rt_native_iter_drop(iter);
        assert(source.releases == 0);
        source = (Source){.stop_at = 2};
        assert(jet_rt_comptime_begin(UINT64_C(1000000), UINT64_C(1000)));
        assert(!snapshot(&source, &meta, family == 1));
        assert(source.at == 2 && source.releases == 0);
        jet_rt_comptime_end();
    }
    Source source = {0};
    // Lowering clones a shared process stream before passing its owned word.
    Adapter adapter = {clone((Word)&source), (Word)next, (Word)release, 0};
    Word iter = jet_rt_native_iter_iterator_source((Word)&adapter, 1, (Word)&meta);
    assert(source.clones == 1 && source.at == 0);
    jet_rt_native_iter_drop(iter);
    assert(source.releases == 1);
    puts("iter sources: ownership, EOF, snapshot and real stop rail passed");
    return 0;
}
