// Link with the complete Jet runtime object and -pthread.
#include <assert.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include "JetStringValue.h"

typedef struct { unsigned char *ptr; int64_t len, cap; } Text;
extern void jet_rt_host_arguments(int64_t, char **, char **);
extern void jet_rt_logical_env_seed(void);
extern int64_t jet_rt_logical_env_get(Text *, JetString *);
extern int64_t jet_rt_logical_env_get_os(JetString *, unsigned char **, int64_t *);
extern int64_t jet_rt_logical_env_set(JetString *, JetString *);
extern int64_t jet_rt_logical_env_unset(JetString *);
extern void jet_rt_free(void *, int64_t, int64_t);
extern void jet_rt_string_drop(Text *);
extern void jet_rt_thread_attach(void);
extern void jet_rt_thread_detach(void);

static Text text(const char *s) { return (Text){(unsigned char *)s, (int64_t)strlen(s), 0}; }
static void drop_text(Text *t) { jet_rt_string_drop(t); }
static void strict(Text *key, const char *expected) {
    JetString actual;
    assert(jet_rt_logical_env_get(key, &actual) == 1);
    assert(jet_string_len(&actual) == (int64_t)strlen(expected));
    assert(memcmp(jet_string_data(&actual), expected, strlen(expected)) == 0);
    drop_text((Text *)(void *)&actual);
}
static int64_t absent_text(Text *key) {
    JetString untouched = {0, 0, 0};
    int64_t presence = jet_rt_logical_env_get(key, &untouched);
    assert(untouched.w0 == 0 && untouched.w1 == 0 && untouched.w2 == 0);
    return presence;
}
static void raw(Text *key, int64_t presence, const char *expected, int64_t length) {
    unsigned char *data = (unsigned char *)1;
    int64_t len = -1;
    assert(jet_rt_logical_env_get_os(JET_STRING_ARG(key), &data, &len) == presence);
    assert(len == length && (data == 0) == (length == 0));
    if (length) {
        assert(memcmp(data, expected, (size_t)length) == 0);
        jet_rt_free(data, length, 1);
    }
}
// A logical write belongs to the writing task's context, never the process
// default cell (#7016). Each host thread attaches (a raw pthread inherits its
// creator's thread block, so it would share main's context unsynchronized)
// and starts with an empty context: it reads the process default, its own
// writes, and never another thread's.
static Text concurrent_key = {(unsigned char *)"CONCURRENT", 10, 0};
static void *writer(void *unused) {
    (void)unused;
    jet_rt_thread_attach();
    Text alpha = text("alpha"), beta = text("beta");
    for (int i = 0; i < 500; ++i) {
        assert(jet_rt_logical_env_set(JET_STRING_ARG(&concurrent_key), JET_STRING_ARG(i & 1 ? &beta : &alpha)) == 0);
        strict(&concurrent_key, i & 1 ? "beta" : "alpha");
        raw(&concurrent_key, 1, i & 1 ? "beta" : "alpha", i & 1 ? 4 : 5);
    }
    jet_rt_thread_detach();
    return 0;
}
static void *reader(void *unused) {
    (void)unused;
    jet_rt_thread_attach();
    Text a = text("A");
    for (int i = 0; i < 500; ++i) {
        // Neither main's nor the writer's CONCURRENT, nor main's unset of A.
        assert(absent_text(&concurrent_key) == 0);
        raw(&concurrent_key, 0, "", 0);
        strict(&a, "last");
        raw(&a, 1, "last", 4);
    }
    jet_rt_thread_detach();
    return 0;
}
int main(void) {
    char mutable[] = "A=first";
    char *args[] = {"logical-env", 0};
    char *env[] = {mutable, "A=last", "NONUTF=val_\xfe", "EMPTY=", 0};
    jet_rt_host_arguments(1, args, env);
    memset(mutable, 'x', sizeof(mutable) - 1);
    jet_rt_logical_env_seed();
    jet_rt_logical_env_seed();
    Text a = text("A"), absent = text("ABSENT"), invalid_utf8 = text("NONUTF"), empty = text("EMPTY");
    strict(&a, "last");
    raw(&a, 1, "last", 4);
    assert(absent_text(&absent) == 0);
    raw(&absent, 0, "", 0);
    assert(absent_text(&invalid_utf8) == 0);
    raw(&invalid_utf8, 1, "val_\xfe", 5);
    strict(&empty, "");
    raw(&empty, 1, "", 0);

    Text value = text("changed"), invalid_empty = text(""), invalid_equals = text("A=B");
    Text invalid_nul_name = {(unsigned char *)"A\0B", 3, 0};
    Text invalid_nul_value = {(unsigned char *)"v\0x", 3, 0};
    // One explicit witness for each approved status, plus all name constraints.
    assert(jet_rt_logical_env_set(JET_STRING_ARG(&invalid_empty), JET_STRING_ARG(&value)) == -1);
    assert(jet_rt_logical_env_set(JET_STRING_ARG(&invalid_equals), JET_STRING_ARG(&value)) == -1);
    assert(jet_rt_logical_env_set(JET_STRING_ARG(&invalid_nul_name), JET_STRING_ARG(&value)) == -1);
    assert(jet_rt_logical_env_set(JET_STRING_ARG(&a), JET_STRING_ARG(&invalid_nul_value)) == -2);
    strict(&a, "last");
    assert(jet_rt_logical_env_set(JET_STRING_ARG(&a), JET_STRING_ARG(&value)) == 0);
    strict(&a, "changed");
    raw(&a, 1, "changed", 7);
    assert(jet_rt_logical_env_unset(JET_STRING_ARG(&invalid_empty)) == -1);
    assert(jet_rt_logical_env_unset(JET_STRING_ARG(&invalid_equals)) == -1);
    assert(jet_rt_logical_env_unset(JET_STRING_ARG(&invalid_nul_name)) == -1);
    assert(jet_rt_logical_env_unset(JET_STRING_ARG(&a)) == 1);
    assert(absent_text(&a) == 0);
    raw(&a, 0, "", 0);
    assert(jet_rt_logical_env_unset(JET_STRING_ARG(&a)) == 0);

    Text alpha = text("alpha");
    assert(jet_rt_logical_env_set(JET_STRING_ARG(&concurrent_key), JET_STRING_ARG(&alpha)) == 0);
    pthread_t reads[2], writes;
    assert(pthread_create(&reads[0], 0, reader, 0) == 0);
    assert(pthread_create(&reads[1], 0, reader, 0) == 0);
    assert(pthread_create(&writes, 0, writer, 0) == 0);
    assert(pthread_join(reads[0], 0) == 0);
    assert(pthread_join(reads[1], 0) == 0);
    assert(pthread_join(writes, 0) == 0);
    // The writer's last write (beta) stayed in its own context.
    strict(&concurrent_key, "alpha");
    return 0;
}
