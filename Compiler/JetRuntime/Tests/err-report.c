// Link only against the native Jet runtime + canonical ProgramAllocator facts.
// No boxes, synthetic allocator or three-field IR Err substitute.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
typedef intptr_t W;
typedef struct { char *data; W length, capacity, cache; } Text;
typedef struct { W length, capacity; void *data; } List;
// Every Err text is a String value in place; a `String?` is a presence word
// before its value.
typedef struct { JetString text, file; W line; } Context;
typedef struct { JetString source, target; } Conversion;
typedef struct { JetString name, value; } Field;
typedef struct { JetString variant; List fields; W has_span, start, end; } Details;
typedef struct Err { JetString message; W has_code; JetString code; struct Err *cause; W has_identity; JetString identity; List context, conversions; Details *details; W transient; W *payload; } Err;
_Static_assert(sizeof(Text)==32 && sizeof(Err)==168 && sizeof(Details)==72 && sizeof(Context)==56 && sizeof(Conversion)==48 && sizeof(Field)==48,"canonical native error ABI");
// A hop's four texts are String values in place, then its words.
typedef struct { JetString function, file, note, source; W line, column, count; } Hop;
typedef struct { Hop *origin; List hops; } Journey;
_Static_assert(sizeof(Hop)==120 && sizeof(Journey)==32,"canonical native Journey ABI");
extern Text *jet_journey_render_styled(Journey *,bool,W);
extern Journey *jet_rt_native_journey_new(void);
extern Journey *jet_rt_native_journey_clone(Journey *);
extern void jet_rt_native_journey_drop(Journey *);
extern void jet_rt_native_journey_reset(Journey *);
extern void jet_rt_native_journey_origin(Journey *,JetString *,W,W,JetString *,JetString *);
extern void jet_rt_native_journey_frame(Journey *,JetString *,W,W,JetString *,JetString *,JetString *);
extern Journey *jet_rt_native_journey_take(Journey **);
extern void jet_rt_native_journey_adopt(Journey *,Journey *);
extern W jet_rt_journey_destructor(W,Journey *);
extern Err *jet_rt_native_err_context_frame(Err *,Journey *,JetString *,W,W,JetString *,JetString *,JetString *);
extern void *jet_rt_alloc(W,W);
extern void jet_rt_free(void *,W,W);
extern Text *jet_rt_string_from_static(const char *,W);
extern void jet_rt_string_drop(Text *);
extern void jet_rt_string_from_static_into(JetString *,const void *,int64_t);
extern Err *jet_rt_record_new_jet_err(JetString *,JetString **,Err *);
extern Err *jet_err_from_message(JetString *);
extern Err *jet_rt_handle_clone_jet_err(Err *);
extern void jet_rt_handle_drop_jet_err(Err *);
extern bool jet_rt_handle_eq_jet_err(Err *,Err *);
JET_STRING_INTO(jet_rt_record_get_jet_err_message,Err *)
extern W jet_rt_record_get_jet_err_code_into(JetString *,Err *);
extern W jet_rt_record_get_jet_err_cause(Err *,Err **);
JET_STRING_INTO(jet_rt_handle_display_jet_err,Err *)
JET_STRING_INTO(jet_rt_handle_show_jet_err,Err *)
JET_STRING_INTO(jet_rt_handle_debug_jet_err,Err *)
extern Err *jet_err_apply_conversion(Err *,JetString *,JetString *,W *,W);
extern bool jet_err_is_transient(Err *);
extern Err *jet_err_mark_transient(Err *);
extern Text *jet_render_err(Err *);
extern Text *jet_error_report_json(Err *,void *);
extern void jet_rt_program_allocator_configure(W,W);
extern void jet_rt_program_allocator_restore(W,W);
extern W jet_rt_program_allocator_fact(W);
static Text *text(const char *s) { return jet_rt_string_from_static(s,(W)strlen(s)); }
static void equal(Text *value,const char *expected) {
    assert(value->length==(W)strlen(expected));
    assert(!memcmp(value->data,expected,(size_t)value->length));
    jet_rt_string_drop(value);
}
// A rendering is a String value the caller owns.
static void equal_value(JetString value,const char *expected) {
    assert(jet_string_len(&value)==(int64_t)strlen(expected));
    assert(!memcmp(jet_string_data(&value),expected,strlen(expected)));
    jet_rt_string_drop((Text *)(void *)&value);
}
static void same(const JetString *value,const char *expected) {
    assert(jet_string_len(value)==(int64_t)strlen(expected));
    assert(!memcmp(jet_string_data(value),expected,strlen(expected)));
}
static void journey_goldens(void) {
    // Literal bytes; no regenerated approximation.
    JetString file=jet_string_static("Examples/ErrorsAndEffects/Errors/ErrorContext.jet");
    JetString empty=jet_string_static(""), a=jet_string_static("read_raw"), b=jet_string_static("parse_config"), c=jet_string_static("load_config"), d=jet_string_static("run");
    JetString n1=jet_string_static("reading raw config"), n2=jet_string_static("loading config app.toml");
    Hop origin={a,file,empty,empty,4,1,1}, first={b,file,n1,empty,7,1,1}, second={c,file,n2,empty,12,1,1}, third={d,file,empty,empty,16,1,1};
    Hop *hops[]={&first,&second,&third}; Journey journey={&origin,{3,3,hops}};
    const char *plain=
        "  failed here: read_raw (Examples/ErrorsAndEffects/Errors/ErrorContext.jet:4)\n"
        " Trail (3 calls passed it up, origin first):\n"
        "  1. parse_config (Examples/ErrorsAndEffects/Errors/ErrorContext.jet:7) — reading raw config\n"
        "  2. load_config (Examples/ErrorsAndEffects/Errors/ErrorContext.jet:12) — loading config app.toml\n"
        "  3. run (Examples/ErrorsAndEffects/Errors/ErrorContext.jet:16)\n";
    equal(jet_journey_render_styled(&journey,false,0),plain);
    equal(jet_journey_render_styled(&journey,false,80),
        "  failed here: read_raw (…/errors/error_context.jet:4)\n"
        " Trail (3 calls passed it up, origin first):\n"
        "  1. parse_config (…/errors/error_context.jet:7) — reading raw config\n"
        "  2. load_config (…/errors/error_context.jet:12) — loading config app.toml\n"
        "  3. run (…/errors/error_context.jet:16)\n");
    equal(jet_journey_render_styled(&journey,true,80),
        "\033[2;37m  failed here: read_raw (…/errors/error_context.jet:4)\033[0m\n"
        "\033[2;37m Trail (3 calls passed it up, origin first):\033[0m\n"
        "\033[2;37m  1. parse_config (…/errors/error_context.jet:7) — reading raw config\033[0m\n"
        "\033[2;37m  2. load_config (…/errors/error_context.jet:12) — loading config app.toml\033[0m\n"
        "\033[2;37m  3. run (…/errors/error_context.jet:16)\033[0m\n");
    equal(jet_journey_render_styled(&journey,false,40),
        "  failed here: read_raw (error_context.jet:4)\n"
        " Trail (3 calls):\n"
        "  1. parse_config (error_context.jet:7)\n"
        "  2. load_config (error_context.jet:12)\n"
        "  3. run (error_context.jet:16)\n");
    // FORCE_COLOR pipe: ANSI changes no path budgets when width is absent.
    Text *colored=jet_journey_render_styled(&journey,true,0);
    char expected[2048]; size_t used=0; const char *start=plain;
    while (*start) {
        const char *end=strchr(start,'\n'); assert(end);
        int count=snprintf(expected+used,sizeof expected-used,"\033[2;37m%.*s\033[0m\n",(int)(end-start),start);
        assert(count>0 && (size_t)count<sizeof expected-used); used+=(size_t)count; start=end+1;
    }
    equal(colored,expected);
    file=jet_string_static("a.jet"); a=jet_string_static("g"); b=jet_string_static("f"); n1=jet_string_static("a very long note");
    origin=(Hop){a,file,empty,empty,1,1,1}; first=(Hop){b,file,n1,empty,2,1,1}; journey.hops.length=1;
    equal(jet_journey_render_styled(&journey,false,30),
        "  failed here: g (a.jet:1)\n Trail (1 call):\n  1. f (a.jet:2) — a very lon…\n");
    first.count=4; first.note=empty;
    equal(jet_journey_render_styled(&journey,false,0),
        "  failed here: g (a.jet:1)\n Trail (4 calls passed it up, origin first):\n  1. f (a.jet:2) ×4\n");
    // #6014: each hop's trimmed source line under its header, cut to width.
    origin.source=jet_string_static("return Err(\"empty\")"); first.source=jet_string_static("n :: g()"); first.count=1;
    equal(jet_journey_render_styled(&journey,false,0),
        "  failed here: g (a.jet:1)\n      return Err(\"empty\")\n Trail (1 call passed it up, origin first):\n  1. f (a.jet:2)\n      n :: g()\n");
    equal(jet_journey_render_styled(&journey,false,20),
        "  failed here: g (a.jet:1)\n      return Err(\"e…\n Trail (1 call):\n  1. f (a.jet:2)\n      n :: g()\n");
    equal(jet_journey_render_styled(NULL,false,80),"");
}
static void journey_ownership(void) {
    Journey *value=jet_rt_native_journey_new();
    Text *file=text("a.jet"), *function=text("g"), *next=text("f"), *note=text("first"), *ignored=text("ignored"), *source=text("n :: g()");
    // A first call failure becomes origin; an explicit new origin resets it.
    jet_rt_native_journey_frame(value,JET_STRING_ARG(file),1,7,JET_STRING_ARG(function),JET_STRING_ARG(source),JET_STRING_ARG(note));
    assert(value->origin && value->origin->column==7 && !value->hops.length);
    jet_rt_native_journey_origin(value,JET_STRING_ARG(file),1,8,JET_STRING_ARG(function),JET_STRING_ARG(source));
    assert(!jet_string_len(&value->origin->note) && value->origin->column==8);
    jet_rt_native_journey_frame(value,JET_STRING_ARG(file),2,9,JET_STRING_ARG(next),JET_STRING_ARG(source),JET_STRING_ARG(note));
    jet_rt_native_journey_frame(value,JET_STRING_ARG(file),2,99,JET_STRING_ARG(next),JET_STRING_ARG(source),JET_STRING_ARG(ignored));
    assert(value->hops.length==1);
    Hop *held=((Hop **)value->hops.data)[0];
    assert(jet_string_len(&held->source)==8 && !memcmp(jet_string_data(&held->source),"n :: g()",8));
    assert(held->count==2 && held->column==9 && jet_string_len(&held->note)==5 && !memcmp(jet_string_data(&held->note),"first",5));
    Journey *clone=jet_rt_native_journey_clone(value);
    assert(clone!=value && clone->origin!=value->origin && clone->hops.data!=value->hops.data);
    assert(((Hop **)clone->hops.data)[0]!=held && ((Hop **)clone->hops.data)[0]->count==2 && jet_string_len(&((Hop **)clone->hops.data)[0]->source)==8);
    jet_rt_native_journey_drop(value);
    equal(jet_journey_render_styled(clone,false,0),
        "  failed here: g (a.jet:1)\n      n :: g()\n Trail (2 calls passed it up, origin first):\n  1. f (a.jet:2) ×2 — first\n      n :: g()\n");
    Journey *carried=jet_rt_native_journey_new();
    // A carried origin replaces an old handled failure; all source children
    // move, not clone. The native caller drops neither carried nor its hops.
    jet_rt_native_journey_origin(carried,JET_STRING_ARG(file),10,1,JET_STRING_ARG(function),JET_STRING_ARG(source));
    jet_rt_native_journey_frame(carried,JET_STRING_ARG(file),11,1,JET_STRING_ARG(next),JET_STRING_ARG(source),JET_STRING_ARG(note));
    Hop *moved_origin=carried->origin;
    jet_rt_native_journey_adopt(clone,carried);
    assert(clone->origin==moved_origin && clone->hops.length==1);
    carried=jet_rt_native_journey_new(); // No origin: incoming same-site collapse
    // Owned texts the adopt drops with the collapsed hop.
    Hop *transferred=jet_rt_alloc(sizeof(*transferred),8);
    jet_rt_string_from_static_into(&transferred->function,"f",1);
    jet_rt_string_from_static_into(&transferred->file,"a.jet",5);
    jet_rt_string_from_static_into(&transferred->note,"discarded by the collapse",25);
    jet_rt_string_from_static_into(&transferred->source,"",0);
    transferred->line=11; transferred->column=99; transferred->count=3;
    Hop **column=jet_rt_alloc(sizeof(*column),8); *column=transferred;
    carried->hops=(List){1,1,column};
    jet_rt_native_journey_adopt(clone,carried);
    assert(((Hop **)clone->hops.data)[0]->count==4);
    equal(jet_journey_render_styled(clone,false,0),
        "  failed here: g (a.jet:10)\n      n :: g()\n Trail (4 calls passed it up, origin first):\n  1. f (a.jet:11) ×4 — first\n      n :: g()\n");
    Text *message=text("error"); Err *error=jet_err_from_message(JET_STRING_ARG(message)); jet_rt_string_drop(message);
    Err *context=jet_rt_native_err_context_frame(error,clone,JET_STRING_ARG(file),12,3,JET_STRING_ARG(next),JET_STRING_ARG(source),JET_STRING_ARG(note));
    assert(!error->context.length && context->context.length==1);
    jet_rt_handle_drop_jet_err(error);
    jet_rt_native_journey_reset(clone);
    equal(jet_journey_render_styled(clone,false,0),"");
    Journey *slot=clone; assert(jet_rt_native_journey_take(&slot)==clone && !slot && !jet_rt_native_journey_take(&slot));
    assert(!jet_rt_journey_destructor(0,clone));
    equal(jet_render_err(context),"Error: error\n  context (a.jet:12): first");
    jet_rt_handle_drop_jet_err(context);
    jet_rt_string_drop(file); jet_rt_string_drop(function); jet_rt_string_drop(next);
    jet_rt_string_drop(note); jet_rt_string_drop(ignored); jet_rt_string_drop(source);
    assert(jet_rt_program_allocator_fact(2)==0);
}
// A payload node is counted like a function value's box (owners at 0, its
// release helper at 16): clones share it, a later conversion's node is
// released at once, and the last owner runs the helper.
static W payload_releases;
static void payload_release(W *node) { payload_releases++; jet_rt_free(node,40,8); }
static W *payload_node(W value) {
    W *node=jet_rt_alloc(40,8);
    node[0]=1; node[1]=0; node[2]=(W)payload_release; node[3]=7; node[4]=value;
    return node;
}
static void payload_sharing(void) {
    Text *message=text("typed"), *source=text("Source"), *target=text("Err");
    Err *error=jet_err_from_message(JET_STRING_ARG(message));
    W *node=payload_node(42);
    Err *typed=jet_err_apply_conversion(error,JET_STRING_ARG(source),JET_STRING_ARG(target),node,0);
    assert(!error->payload && typed->payload==node && node[0]==1);
    jet_rt_handle_drop_jet_err(error);
    Err *shared=jet_rt_handle_clone_jet_err(typed);
    assert(shared->payload==node && node[0]==2);
    Err *again=jet_err_apply_conversion(typed,JET_STRING_ARG(source),JET_STRING_ARG(target),payload_node(9),0);
    assert(again->payload==node && node[0]==3 && payload_releases==1);
    jet_rt_handle_drop_jet_err(typed);
    jet_rt_handle_drop_jet_err(shared);
    assert(node[0]==1 && node[4]==42 && payload_releases==1);
    jet_rt_handle_drop_jet_err(again);
    assert(payload_releases==2);
    jet_rt_string_drop(message); jet_rt_string_drop(source); jet_rt_string_drop(target);
    assert(jet_rt_program_allocator_fact(2)==0);
}
static void transient_metadata(void) {
    Text *message=text("busy"), *source=text("IOError"), *target=text("Err");
    Text *file=text("retry.jet"), *fn=text("run"), *src=text("io()!(\"note\")"), *note=text("note");
    Err *plain=jet_err_from_message(JET_STRING_ARG(message));
    assert(!plain->transient && !jet_err_is_transient(plain));
    Err *lifted=jet_err_apply_conversion(plain,JET_STRING_ARG(source),JET_STRING_ARG(target),NULL,1);
    assert(!jet_err_is_transient(plain) && lifted->transient==1 && jet_err_is_transient(lifted));
    assert(!jet_rt_handle_eq_jet_err(plain,lifted));
    Err *cloned=jet_rt_handle_clone_jet_err(lifted);
    assert(cloned->transient==1 && jet_err_is_transient(cloned) && jet_rt_handle_eq_jet_err(lifted,cloned));
    Journey *journey=jet_rt_native_journey_new();
    Err *framed=jet_rt_native_err_context_frame(lifted,journey,JET_STRING_ARG(file),9,1,JET_STRING_ARG(fn),JET_STRING_ARG(src),JET_STRING_ARG(note));
    assert(framed->transient==1 && jet_err_is_transient(framed) && framed->context.length==1);
    Err *marked=jet_err_mark_transient(plain);
    assert(marked==plain && jet_err_is_transient(marked));
    Err *outer=jet_rt_record_new_jet_err(JET_STRING_ARG(message),NULL,marked);
    assert(!jet_err_is_transient(outer) && outer->cause==marked && jet_err_is_transient(outer->cause));
    jet_rt_handle_drop_jet_err(outer);
    jet_rt_handle_drop_jet_err(framed);
    jet_rt_handle_drop_jet_err(cloned);
    jet_rt_handle_drop_jet_err(lifted);
    jet_rt_native_journey_drop(journey);
    jet_rt_string_drop(message); jet_rt_string_drop(source); jet_rt_string_drop(target);
    jet_rt_string_drop(file); jet_rt_string_drop(fn); jet_rt_string_drop(src); jet_rt_string_drop(note);
    assert(jet_rt_program_allocator_fact(2)==0);
}
int main(void) {
    // Pack constructors initialize allocator/thread roots before measuring.
    W cap=jet_rt_program_allocator_fact(4), mode=jet_rt_program_allocator_fact(5);
    jet_rt_program_allocator_configure(1,0);
    journey_goldens();
    journey_ownership();
    payload_sharing();
    transient_metadata();
    Text *message=text("outer"), *code=text("E42"), *cause_message=text("inner");
    Err *cause=jet_err_from_message(JET_STRING_ARG(cause_message));
    jet_rt_string_drop(cause_message);
    // cause TAKEN; message and code are borrowed and copied into the record's
    // own String values: short texts copy inline. The code's option box holds
    // the address of a borrowed String value.
    JetString code_value=jet_string_of_handle(code), *code_box=&code_value;
    Err *value=jet_rt_record_new_jet_err(JET_STRING_ARG(message),&code_box,cause);
    assert(value->cause==cause && value->has_code==1 && jet_string_is_inline(&value->message) && jet_string_is_inline(&value->code));
    same(&value->message,"outer"); same(&value->code,"E42");
    jet_rt_string_drop(message); jet_rt_string_drop(code);
    Text *source=text("Source"), *target=text("Target");
    Err *converted=jet_err_apply_conversion(value,JET_STRING_ARG(source),JET_STRING_ARG(target),NULL,0);
    jet_rt_string_drop(source); jet_rt_string_drop(target); jet_rt_handle_drop_jet_err(value);
    Context *context=jet_rt_alloc(sizeof(*context),8);
    *context=(Context){jet_string_static("note\n\t\"\\\177\302\200"),jet_string_static("main.jet"),7};
    converted->context=(List){1,1,context};
    Details *details=jet_rt_alloc(sizeof(*details),8);
    Field *field=jet_rt_alloc(sizeof(*field),8);
    *field=(Field){jet_string_static("n"),jet_string_static("[1,{\"x\":true}]")};
    *details=(Details){jet_string_static("Variant"),{1,1,field},1,10,20};
    converted->details=details;
    // A clone is a fresh record over fresh rows holding its own String values.
    Err *clone=jet_rt_handle_clone_jet_err(converted);
    assert(clone!=converted && clone->cause!=converted->cause && clone->has_identity==1 && !memcmp(&clone->identity,&converted->identity,sizeof(JetString)));
    same(&clone->identity,"Source");
    assert(clone->context.data!=converted->context.data && clone->conversions.data!=converted->conversions.data);
    assert(clone->details!=details && clone->details->fields.data!=details->fields.data);
    assert(jet_rt_handle_eq_jet_err(converted,clone));
    jet_rt_handle_drop_jet_err(converted);
    equal_value(jet_rt_record_get_jet_err_message(clone),"outer");
    JetString projection; assert(jet_rt_record_get_jet_err_code_into(&projection,clone)==1); equal_value(projection,"E42");
    Err *projected_cause=NULL; assert(jet_rt_record_get_jet_err_cause(clone,&projected_cause)==1);
    assert(projected_cause!=clone->cause); equal_value(jet_rt_record_get_jet_err_message(projected_cause),"inner");
    jet_rt_handle_drop_jet_err(projected_cause);
    equal_value(jet_rt_handle_display_jet_err(clone),"outer");
    equal_value(jet_rt_handle_show_jet_err(clone),"outer");
    equal_value(jet_rt_handle_debug_jet_err(clone),"outer");
    equal(jet_render_err(clone),"Error: E42: outer (type: Source)\n  cause: inner\n  context (main.jet:7): note\n\t\"\\\177\302\200\n  conversion: Source -> Target");
    equal(jet_error_report_json(clone,NULL),"{\"schema\":\"jet.err/v1\",\"message\":\"outer\",\"code\":\"E42\",\"cause\":{\"schema\":\"jet.err/v1\",\"message\":\"inner\",\"code\":null,\"cause\":null},\"typed_identity\":\"Source\",\"context_frames\":[{\"text\":\"note\\n\\t\\\"\\\\\\u007f\\u0080\",\"file\":\"main.jet\",\"line\":7}],\"conversion_history\":[{\"source\":\"Source\",\"target\":\"Target\"}],\"details\":{\"variant\":\"Variant\",\"fields\":{\"n\":[1,{\"x\":true}]},\"source_span\":{\"start\":10,\"end\":20}}}");
    W getter_live=jet_rt_program_allocator_fact(2);
    for (unsigned i=0;i<1000;i++) {
        JetString m=jet_rt_record_get_jet_err_message(clone), c;
        Err *cause_copy=NULL;
        assert(jet_rt_record_get_jet_err_code_into(&c,clone)==1);
        assert(jet_rt_record_get_jet_err_cause(clone,&cause_copy)==1);
        jet_rt_string_drop((Text *)(void *)&m); jet_rt_string_drop((Text *)(void *)&c);
        jet_rt_handle_drop_jet_err(cause_copy);
        assert(jet_rt_program_allocator_fact(2)==getter_live);
    }
    jet_rt_handle_drop_jet_err(clone);
    // Empty code differs from None in projections; a report heading names no
    // empty code, so it renders as None does. Absent projections never initialize slots.
    message=text(""); code=text(""); code_value=jet_string_of_handle(code); value=jet_rt_record_new_jet_err(JET_STRING_ARG(message),&code_box,NULL);
    jet_rt_string_drop(message); jet_rt_string_drop(code);
    equal(jet_render_err(value),"Error: ");
    projected_cause=NULL; assert(!jet_rt_record_get_jet_err_cause(value,&projected_cause) && !projected_cause);
    jet_rt_handle_drop_jet_err(value);
    assert(jet_rt_program_allocator_fact(2)==0); // LIVE BYTES, not allocation history
    jet_rt_program_allocator_restore(mode,cap);
    puts("Err: taken cause, deep clone/projection/metadata, shared payload node, root+wire bytes, ledger zero");
    return 0;
}
