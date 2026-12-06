/* A String value as a C witness hands one to a runtime route: the 24-byte
 * element a List of Strings holds and the cell an `_into` export writes
 * (JetRuntime Text.jet, "Layout A"). w2's top byte tells the forms apart:
 * 0xC0|len (len <= 23) inline, the bytes the value's own bytes 0..len;
 * 0x80 owned and 0x90 a view, w0/w1 the data and length and the low 48 bits
 * of w2 the owner (bit 48: a compact owner, named by its payload). An owned
 * value is its owner's one holder; a view borrows it. A view of owner 0 is a
 * static value: its bytes are immortal. */
#ifndef JET_STRING_VALUE_H
#define JET_STRING_VALUE_H

#include <stdint.h>
#include <string.h>

typedef struct { uint64_t w0, w1, w2; } JetString;
_Static_assert(sizeof(JetString) == 24, "a String value is 24 bytes");

#define JET_STRING_INLINE_MAX 23
#define JET_STRING_OWNED UINT64_C(0x8000000000000000)
#define JET_STRING_VIEW UINT64_C(0x9000000000000000)
#define JET_STRING_INLINE UINT64_C(0xC000000000000000)
#define JET_STRING_OWNER_BITS UINT64_C(0x0000FFFFFFFFFFFF)
#define JET_STRING_COMPACT UINT64_C(0x0001000000000000)

/* A heap text's header block (Text.jet RT_TEXT_BLOCK) is [data, len,
 * cap][cache][hi][lo][buffer], with one owner: a text that fits the inline
 * buffer has data = handle + JET_TEXT_INLINE_AT; a longer one owns a separate
 * buffer whose first byte (base) that word holds, cap + (data - base) bytes
 * in all. */
#define JET_TEXT_BLOCK 96
#define JET_TEXT_INLINE_AT 48

static inline int jet_string_is_inline(const JetString *value) {
    uint64_t top = value->w2 >> 56;
    return top >= 0xC0 && top <= 0xD7;
}

static inline int64_t jet_string_len(const JetString *value) {
    return jet_string_is_inline(value) ? (int64_t)((value->w2 >> 56) & 31) : (int64_t)value->w1;
}

static inline const unsigned char *jet_string_data(const JetString *value) {
    return jet_string_is_inline(value) ? (const unsigned char *)value : (const unsigned char *)(uintptr_t)value->w0;
}

/* The owner the value names (0: inline bytes or a static value). */
static inline uint64_t jet_string_owner(const JetString *value) {
    return jet_string_is_inline(value) ? 0 : (value->w2 & JET_STRING_OWNER_BITS);
}

static inline int jet_string_is_owned(const JetString *value) {
    return (value->w2 >> 56) == 0x80;
}

/* The `len` bytes at `data` as a borrowed value: inline when they fit, else
 * a view of `owner` (a handle the caller keeps alive, or 0 for bytes that
 * outlive every use of the value). */
static inline JetString jet_string_borrow(const void *data, int64_t len, const void *owner) {
    JetString value = {0, 0, 0};
    if (len <= JET_STRING_INLINE_MAX) {
        if (len > 0) memcpy(&value, data, (size_t)len);
        value.w2 |= JET_STRING_INLINE | ((uint64_t)len << 56);
        return value;
    }
    value.w0 = (uint64_t)(uintptr_t)data;
    value.w1 = (uint64_t)len;
    value.w2 = JET_STRING_VIEW | ((uint64_t)(uintptr_t)owner & JET_STRING_OWNER_BITS);
    return value;
}

/* A static value of a C string literal. */
static inline JetString jet_string_static(const char *text) {
    return jet_string_borrow(text, (int64_t)strlen(text), 0);
}

/* A borrowed value of the whole text of handle `handle` ([data, len, cap]),
 * which the caller keeps alive while the value is read. */
static inline JetString jet_string_of_handle(const void *handle) {
    const uint64_t *words = (const uint64_t *)handle;
    return jet_string_borrow((const void *)(uintptr_t)words[0], (int64_t)words[1], handle);
}

/* The value that carries text handle `handle`'s ownership ([data, len,
 * cap]): an owned value naming the handle, or the static value of a static
 * text (a C static handle's cap 0, or a runtime literal's, which is that
 * static value itself). Handing it to an export moves or lends exactly what
 * handing the handle did: an export that consumes the value drops the
 * handle, and one that borrows it leaves the handle the caller's to drop. */
static inline JetString jet_string_of_owner(const void *handle) {
    const uint64_t *words = (const uint64_t *)handle;
    if (words[2] == 0 || words[2] == JET_STRING_VIEW) return jet_string_borrow((const void *)(uintptr_t)words[0], (int64_t)words[1], 0);
    JetString value = {words[0], words[1], JET_STRING_OWNED | ((uint64_t)(uintptr_t)handle & JET_STRING_OWNER_BITS)};
    return value;
}

/* The address of a String value argument made from text handle `handle`
 * (jet_string_of_owner), which lives until the end of the enclosing block. A
 * JetString pointer is already a value and is refused at compile time. */
#define JET_STRING_ARG(handle) _Generic((handle), \
    JetString *: (struct jet_string_arg_takes_a_handle *)0, \
    const JetString *: (struct jet_string_arg_takes_a_handle *)0, \
    default: (JetString *)(JetString[]){jet_string_of_owner((const void *)(uintptr_t)(handle))})

/* Passes each heap block text handle `handle` owns to `watch(pointer, size,
 * align)`, as the checked heap reports the free of it: its header block, and
 * its separate buffer when it has one. */
static inline void jet_text_watch_blocks(const void *handle, void (*watch)(void *, int64_t, int64_t)) {
    const uint64_t *words = (const uint64_t *)handle;
    uint64_t at = (uint64_t)(uintptr_t)handle;
    watch((void *)(uintptr_t)at, JET_TEXT_BLOCK, 8);
    if (words[0] != at + JET_TEXT_INLINE_AT) watch((void *)(uintptr_t)words[6], (int64_t)(words[2] + (words[0] - words[6])), 1);
}

/* Passes each heap block owned value `value` holds to `watch(pointer, size,
 * align)`, as the checked heap reports the free of it: a compact owner's
 * 40-byte payload, or a heap text's blocks (jet_text_watch_blocks).
 * An inline, static or view value holds none. */
static inline void jet_string_watch_blocks(const JetString *value, void (*watch)(void *, int64_t, int64_t)) {
    if (!jet_string_is_owned(value)) return;
    uint64_t owner = value->w2 & JET_STRING_OWNER_BITS;
    if (value->w2 & JET_STRING_COMPACT) {
        watch((void *)(uintptr_t)owner, 40, 8);
        return;
    }
    jet_text_watch_blocks((const void *)(uintptr_t)owner, watch);
}

/* Declares the runtime export `name##_into(JetString *, param)`, which writes
 * a String value into its first argument, and a static `name(param)` that
 * returns the value it writes. The caller owns that value and drops it with
 * jet_rt_string_drop on the cell. */
#define JET_STRING_INTO(name, param) \
    extern void name##_into(JetString *, param); \
    static inline JetString name(param argument) { JetString out; name##_into(&out, argument); return out; }

/* A record field the layout gives a 24-byte String slot while the runtime
 * still stores a text handle in it: the handle is the slot's first word. */
#define JET_TEXT_SLOT(Handle, name) Handle *name; uint64_t name##_slot_rest[2]

#endif
