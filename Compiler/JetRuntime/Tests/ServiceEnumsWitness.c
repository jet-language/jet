// Link actual native providers; no mocks.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
typedef struct { int64_t tag; } Enum;
typedef struct { const char *data; int64_t len, capacity; } Text;
_Static_assert(sizeof(Enum) == 8, "canonical native enum8");
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern void jet_rt_string_drop(Text *);
extern Enum *jet_rt_handle_clone_jet_service_restart(const Enum *);
extern void jet_rt_handle_drop_jet_service_restart(Enum *);
extern bool jet_rt_handle_eq_jet_service_restart(const Enum *, const Enum *);
JET_STRING_INTO(jet_rt_handle_show_jet_service_restart, const Enum *)
JET_STRING_INTO(jet_rt_handle_display_jet_service_restart, const Enum *)
extern Enum *jet_rt_handle_clone_jet_service_delivery(const Enum *);
extern void jet_rt_handle_drop_jet_service_delivery(Enum *);
extern bool jet_rt_handle_eq_jet_service_delivery(const Enum *, const Enum *);
JET_STRING_INTO(jet_rt_handle_show_jet_service_delivery, const Enum *)
JET_STRING_INTO(jet_rt_handle_display_jet_service_delivery, const Enum *)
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
static void text(JetString value, const char *expected) {
    assert(jet_string_len(&value) == (int64_t)strlen(expected));
    assert(memcmp(jet_string_data(&value), expected, strlen(expected)) == 0);
    assert(jet_string_owner(&value) == 0);
    jet_rt_string_drop((Text *)(void *)&value);
}
static void family(int64_t count, const char *const *labels,
                   Enum *(*clone)(const Enum *), void (*drop)(Enum *),
                   bool (*eq)(const Enum *, const Enum *),
                   JetString (*show)(const Enum *), JetString (*display)(const Enum *)) {
    for (int64_t tag = 0; tag < count; ++tag) {
        Enum value = {tag};
        Enum *owned = clone(&value);
        assert(owned != &value && owned->tag == tag && eq(&value, owned));
        for (int64_t other = 0; other < count; ++other) {
            Enum different = {other};
            assert(eq(&value, &different) == (tag == other));
        }
        value.tag = (tag + 1) % count;
        assert(owned->tag == tag && !eq(&value, owned));
        text(show(owned), labels[tag]); text(display(owned), labels[tag]);
        watched = owned; frees = 0;
        drop(owned);
        assert(frees == 1); watched = NULL;
    }
    drop(NULL);
}
int main(void) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    static const char *const restart[] = {"OneForOne", "OneForAll", "RestForOne"};
    static const char *const delivery[] = {"AtMostOnce", "DurableAtLeastOnce"};
    jet_rt_alloc_init();
    family(3, restart, jet_rt_handle_clone_jet_service_restart, jet_rt_handle_drop_jet_service_restart,
           jet_rt_handle_eq_jet_service_restart, jet_rt_handle_show_jet_service_restart, jet_rt_handle_display_jet_service_restart);
    family(2, delivery, jet_rt_handle_clone_jet_service_delivery, jet_rt_handle_drop_jet_service_delivery,
           jet_rt_handle_eq_jet_service_delivery, jet_rt_handle_show_jet_service_delivery, jet_rt_handle_display_jet_service_delivery);
    assert(intercepted > 0);
    puts("ServiceEnums ownership/equality/render OK");
}
