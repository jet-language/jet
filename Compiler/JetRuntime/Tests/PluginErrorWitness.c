// Link real Jet runtime only.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "PluginErrorGoldens.h"
#include "JetStringValue.h"
#include "JetCoreLayout.h"
typedef struct { unsigned char *data; int64_t length,capacity; } Text;
typedef struct { JetString function; JetString component; int64_t offset; } Frame;
typedef struct { int64_t length,capacity; Frame *data; } Frames;
typedef struct { JetString export_name; JetString message; Frames *frames; } Fault;
_Static_assert(sizeof(Frame)==JET_LAYOUT_PLUGIN_FRAME_BYTES && sizeof(Fault)==JET_LAYOUT_PLUGIN_FAULT_BYTES && offsetof(Fault,frames)==JET_LAYOUT_PLUGIN_FAULT_FRAMES,"CoreLayoutABI PluginFrame/PluginFault");
typedef struct { int64_t tag; Fault *fault; int64_t limit; } Error;
_Static_assert(sizeof(Error)==24 && offsetof(Error,fault)==8 && offsetof(Error,limit)==16,"PluginABI Error");
extern void jet_rt_alloc_init(void);
extern void *jet_rt_alloc(int64_t,int64_t);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern void jet_rt_string_from_static_into(JetString *,const void *,int64_t);
extern void jet_rt_string_drop(Text *);
extern int64_t jet_int_owned_from_i64(int64_t);
extern void jet_rt_int_drop(int64_t);
extern Frame *jet_rt_record_new_plugin_frame(const JetString *,const JetString *,int64_t);
extern Fault *jet_rt_record_new_plugin_fault(const JetString *,const JetString *,Frames *);
extern Frames *jet_rt_record_seq_list_rec_plugin_frame_new(int64_t);
extern void jet_rt_record_seq_list_rec_plugin_frame_push(Frames *,Frame *);
extern Error *jet_rt_handle_clone_plugin_error(Error *);
extern void jet_rt_handle_drop_plugin_error(Error *);
extern bool jet_rt_handle_eq_plugin_error(Error *,Error *);
JET_STRING_INTO(jet_rt_handle_show_plugin_error,Error *)
JET_STRING_INTO(jet_rt_handle_display_plugin_error,Error *)
JET_STRING_INTO(jet_rt_handle_debug_plugin_error,Error *)
static struct { void *pointer; int64_t size,align; unsigned frees; } watched[64];
static size_t count;
static unsigned intercepted;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *p,int64_t size,int64_t align) {
    ++intercepted;
    for(size_t i=0;i<count;++i) if(watched[i].pointer==p) { assert(size==watched[i].size && align==watched[i].align);assert(++watched[i].frees==1); }
}
// A block watched again before it is freed is another owner of the same
// refcounted text: it stays one entry that must be freed exactly once.
static void watch(void *p,int64_t size,int64_t align) {
    assert(count<64);
    for(size_t i=0;i<count;++i) if(watched[i].pointer==p) { assert(!watched[i].frees && size==watched[i].size && align==watched[i].align); return; }
    watched[count].pointer=p;watched[count].size=size;watched[count].align=align;watched[count++].frees=0;
}
// Every text here is short, so each field is an inline value: clones copy its
// words and no field owns a heap block.
static bool same(const JetString *a,const JetString *b) { return jet_string_is_inline(a) && !memcmp(a,b,sizeof(JetString)); }
// Flips the first byte of an inline field in place: a differing field.
static void flip(JetString *v) { assert(jet_string_is_inline(v) && jet_string_len(v)>0); ((unsigned char *)(uintptr_t)jet_string_data(v))[0]^=1; }
static void watch_error(Error *e) {
    watch(e,24,8);Fault *f=e->fault;watch(f,sizeof(Fault),8);jet_string_watch_blocks(&f->export_name,watch);jet_string_watch_blocks(&f->message,watch);
    Frames *s=f->frames;watch(s,24,8);if(s->capacity) watch(s->data,s->capacity*(int64_t)sizeof(Frame),8);
    for(int64_t i=0;i<s->length;++i) { jet_string_watch_blocks(&s->data[i].function,watch);jet_string_watch_blocks(&s->data[i].component,watch); }
}
static JetString text(const char *s,int64_t length) { JetString v;jet_rt_string_from_static_into(&v,s,length);return v; }
static Error *error(int64_t tag,int64_t limit,int64_t frames) {
    Frames *s=jet_rt_record_seq_list_rec_plugin_frame_new(frames);
    for(int64_t i=0;i<frames;++i) {
        const char *fs=i==0?"func\\name":"\xf0\x9f\x98\x80",*cs=i==0?"com\xc2\xad""ponent":"\xef\xbb\xbf";
        JetString f=text(fs,(int64_t)strlen(fs)),c=text(cs,(int64_t)strlen(cs));
        int64_t n=jet_int_owned_from_i64(i==0?INT64_MIN:INT64_MAX);
        Frame *frame=jet_rt_record_new_plugin_frame(&f,&c,n);jet_rt_int_drop(n);jet_rt_string_drop((Text *)(void *)&f);jet_rt_string_drop((Text *)(void *)&c);
        jet_rt_record_seq_list_rec_plugin_frame_push(s,frame);
    }
    JetString export_name=text("\xcc\x81""export",8);const char message[]="guest \"error\"\n\0";
    JetString m=text(message,(int64_t)sizeof(message)-1);
    Fault *fault=jet_rt_record_new_plugin_fault(&export_name,&m,s);jet_rt_string_drop((Text *)(void *)&export_name);jet_rt_string_drop((Text *)(void *)&m);
    // Valid native carrier construction; never reinterpret or mock a box.
    Error *e=jet_rt_alloc(24,8);e->tag=tag;e->fault=fault;e->limit=limit;return e;
}
// A rendering is a String value the caller owns.
static void expect(JetString v,const char *bytes,int64_t length) { assert(jet_string_len(&v)==length);assert(memcmp(jet_string_data(&v),bytes,(size_t)length)==0);jet_rt_string_drop((Text *)(void *)&v); }
int main(void) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    for(size_t i=0;i<sizeof(plugin_goldens)/sizeof(plugin_goldens[0]);++i) {
        Error *a=error(plugin_goldens[i].tag,plugin_goldens[i].limit,plugin_goldens[i].frames);
        if(a->tag!=2) a->limit=99; // Inactive word must never affect equality/debug.
        Error *b=jet_rt_handle_clone_plugin_error(a);
        // Records and frame lists are reallocated; every short text is an inline copy.
        assert(a!=b && a->fault!=b->fault && same(&a->fault->export_name,&b->fault->export_name) && same(&a->fault->message,&b->fault->message));
        assert(a->fault->frames!=b->fault->frames);
        assert(b->limit==(a->tag==2?a->limit:0));
        if(a->fault->frames->length) {
            assert(a->fault->frames->data!=b->fault->frames->data);
            for(int64_t j=0;j<a->fault->frames->length;++j) {
                assert(same(&a->fault->frames->data[j].function,&b->fault->frames->data[j].function) && same(&a->fault->frames->data[j].component,&b->fault->frames->data[j].component));
            }
        }
        // All 4 variants, all 5 budget limits, empty/two-frame vectors: actual
        // pinned rustc derives and Display(:65-68).
        expect(jet_rt_handle_debug_plugin_error(a),plugin_goldens[i].debug,plugin_goldens[i].debug_length);
        JetString show=jet_rt_handle_show_plugin_error(a),display=jet_rt_handle_display_plugin_error(a);
        // The short stored message renders inline.
        assert(jet_string_is_inline(&show) && jet_string_is_inline(&display));
        expect(show,plugin_goldens[i].display,plugin_goldens[i].display_length);expect(display,plugin_goldens[i].display,plugin_goldens[i].display_length);
        assert(jet_string_is_inline(&a->fault->message));
        assert(jet_rt_handle_eq_plugin_error(a,a) && jet_rt_handle_eq_plugin_error(a,b));
        b->tag=(a->tag+1)%4;assert(!jet_rt_handle_eq_plugin_error(a,b));b->tag=a->tag;
        b->limit=(a->limit+1)%5;assert(jet_rt_handle_eq_plugin_error(a,b)==(a->tag!=2));b->limit=a->tag==2?a->limit:0;
        flip(&b->fault->message);assert(!jet_rt_handle_eq_plugin_error(a,b));flip(&b->fault->message);
        flip(&b->fault->export_name);assert(!jet_rt_handle_eq_plugin_error(a,b));flip(&b->fault->export_name);
        assert(jet_rt_handle_eq_plugin_error(a,b));
        if(b->fault->frames->length) { b->fault->frames->data[0].offset=0;assert(!jet_rt_handle_eq_plugin_error(a,b));b->fault->frames->data[0].offset=INT64_MIN; }
        JetString survivor=jet_rt_handle_display_plugin_error(a);
        assert(jet_string_is_inline(&survivor));
        watch_error(a);watch_error(b);unsigned before=intercepted;jet_rt_handle_drop_plugin_error(a);jet_rt_handle_drop_plugin_error(b);
        // Every block is freed once; the inline survivor keeps its own bytes.
        assert(intercepted>before);
        for(size_t j=0;j<count;++j) assert(watched[j].frees==1);
        count=0;
        expect(survivor,plugin_goldens[i].display,plugin_goldens[i].display_length);
    }
    jet_rt_handle_drop_plugin_error(NULL);puts("plugin-error witness OK (16 pinned Rust vectors)");return 0;
}
