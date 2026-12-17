#define _GNU_SOURCE
#define JET_LIBRARY_LOADER
#include "consumer.h"
#include "shapes.h"
#include <assert.h>
#include <errno.h>

/* Only the host archive is linked. The producer supplies every guest call,
   including the release of its returned bytes, through the pinned image. */
#define LOAD(name) __typeof__(&name) guest_##name = dlsym(lib.image, #name); assert(guest_##name)

static void show(const char *label, JetText text, void (*release)(JetText)) {
    assert(text.ptr);
    printf("%s: %.*s\n", label, (int)text.len, (const char *)text.ptr);
    release(text);
}

static void reject_tampered(shapes_library *lib, uint8_t *bytes, size_t n, uint8_t *field) {
    assert(field && field >= bytes && field < bytes + n);
    *field ^= 1;
    errno = 0;
    assert(!shapes_prepare(lib, bytes, n, NULL) && errno == EBADMSG);
    assert(lib->fd == -1 && !lib->image);
    *field ^= 1;
}

int main(int argc, char **argv) {
    assert(argc == 2);
    FILE *input = fopen(argv[1], "rb");
    assert(input && !fseek(input, 0, SEEK_END));
    long length = ftell(input);
    assert(length > 0);
    rewind(input);
    size_t n = (size_t)length;
    uint8_t *bytes = malloc(n);
    assert(bytes && fread(bytes, 1, n, input) == n);
    fclose(input);
    shapes_library lib = {-1, NULL};
    /* Compiler version follows the NUL-terminated magic and a u32 length. */
    uint8_t *end_magic = memchr(bytes, 0, n);
    assert(end_magic && bytes + n - end_magic > 5);
    reject_tampered(&lib, bytes, n, end_magic + 5);
    const char abi[] = "jet.library.abi.v";
    uint8_t *identity = memmem(bytes, n, abi, sizeof abi - 1);
    assert(identity);
    reject_tampered(&lib, bytes, n, identity + sizeof abi - 1);
    reject_tampered(&lib, bytes, n, bytes + n - 1);
    assert(shapes_prepare(&lib, bytes, n, NULL) && !lib.image);
    free(bytes);
    if (!shapes_open(&lib)) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    LOAD(make_circle);
    LOAD(make_outline);
    LOAD(make_hidden);
    LOAD(guest_circle);
    LOAD(guest_outline);
    LOAD(guest_hidden);
    LOAD(jet_text_free);
    JetValue circle = guest_make_circle(5);
    JetValue outline = guest_make_outline(3);
    assert(circle.type_id != outline.type_id);
    assert(jet_accepts_host_circle_0(circle) && !jet_accepts_host_local_0(circle));
    assert(jet_accepts_host_outline_0(outline));
    JetValue collision = outline;
    collision.type_id = circle.type_id;
    assert(!jet_accepts_host_circle_0(collision));
    show("lib_known", guest_guest_circle(circle), guest_jet_text_free);
    show("host_known", host_circle(circle), jet_text_free);
    show("lib_enum", guest_guest_outline(outline), guest_jet_text_free);
    show("host_enum", host_outline(outline), jet_text_free);
    JetValue bumped = host_bump(circle);
    assert(bumped.type_id == circle.type_id && jet_accepts_guest_circle_0(bumped));
    show("roundtrip", guest_guest_circle(bumped), guest_jet_text_free);
    JetValue hidden = guest_make_hidden(9);
    show("lib_hidden", guest_guest_hidden(hidden), guest_jet_text_free);
    if (jet_accepts_host_circle_0(hidden) || jet_accepts_host_outline_0(hidden) || jet_accepts_host_local_0(hidden)) return 2;
    else puts("host_hidden: else");
    errno = 0;
    assert(!host_circle(hidden).ptr && errno == EINVAL);
    jet_value_free(hidden);
    jet_value_free(bumped);
    jet_value_free(outline);
    jet_value_free(circle);
    shapes_close(&lib);
    assert(!shapes_open(&lib));
    return 0;
}
