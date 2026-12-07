// Real Jet-object client. Private native ABI only.
// Goldens: StructuralDebug91-120/310-319, CommonTypes6822-6828, Reflect56-69.
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
#include "JetCoreLayout.h"
typedef struct { int64_t start,end,exclusive; } Range;
typedef struct { int64_t seed,checked,failures; } Solver;
typedef struct Field Field;
typedef struct { int64_t length,capacity; Field **data; } List;
typedef struct { JetString name,path; List *fields; } Case;
// The scalar slot holds a word, or a String value when kind is 5.
typedef struct { JetString type_name,path,display; List *fields; int64_t kind; union { int64_t word; JetString text; } scalar; Case *held; } Value;
struct Field { JetString name; Value *value; };
_Static_assert(sizeof(Range)==24 && sizeof(Solver)==JET_LAYOUT_SCALAR_SOLVER_BYTES && offsetof(Solver,failures)==JET_LAYOUT_SCALAR_SOLVER_FAILURES,"scalar ABI");
_Static_assert(sizeof(Value)==120 && offsetof(Value,path)==24 && offsetof(Value,display)==48 && offsetof(Value,fields)==72 && offsetof(Value,kind)==80 && offsetof(Value,scalar)==88 && offsetof(Value,held)==112,"reflection Value ABI");
_Static_assert(sizeof(Field)==32 && offsetof(Field,value)==24 && sizeof(List)==24 && sizeof(Case)==56 && offsetof(Case,fields)==48,"reflection Field/Case ABI");
extern void jet_rt_alloc_init(void);
extern void jet_rt_host_init(void);
extern void *jet_std_io_stdout(void);
extern int64_t jet_std_io_stdout_write(void *,const JetString *,void **);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern void jet_rt_string_from_static_into(JetString *,const void *,int64_t);
extern void jet_rt_string_drop(JetString *);
extern int64_t jet_int_owned_from_i64(int64_t);
extern int64_t jet_int_owned_to_i64(int64_t);
extern int64_t jet_int_add(int64_t,int64_t);
extern void jet_rt_int_drop(int64_t);
extern Range *jet_rt_record_new_jet_range(int64_t,int64_t,uint8_t);
extern Range *jet_rt_handle_clone_jet_range(Range *);
extern void jet_rt_handle_drop_jet_range(Range *);
extern bool jet_rt_handle_eq_jet_range(Range *,Range *);
extern int64_t jet_rt_record_get_jet_range_start(Range *);
extern int64_t jet_rt_record_get_jet_range_end(Range *);
extern bool jet_rt_record_get_jet_range_exclusive(Range *);
JET_STRING_INTO(jet_rt_handle_show_jet_range,Range *)
JET_STRING_INTO(jet_rt_handle_display_jet_range,Range *)
JET_STRING_INTO(jet_rt_handle_debug_jet_range,Range *)
extern Solver *jet_rt_record_new_solver(int64_t,int64_t,int64_t);
extern Solver *jet_rt_handle_clone_solver(Solver *);
extern void jet_rt_handle_drop_solver(Solver *);
extern bool jet_rt_handle_eq_solver(Solver *,Solver *);
extern int64_t jet_rt_record_get_solver_seed(Solver *);
extern int64_t jet_rt_record_get_solver_checked(Solver *);
extern int64_t jet_rt_record_get_solver_failures(Solver *);
JET_STRING_INTO(jet_rt_handle_show_solver,Solver *)
extern List *jet_rt_record_seq_list_rec_jet_reflect_field_new(int64_t);
extern int64_t jet_rt_record_seq_list_rec_jet_reflect_field_len(List *);
extern Field *jet_rt_record_seq_list_rec_jet_reflect_field_get(List *,int64_t);
extern void jet_rt_record_seq_list_rec_jet_reflect_field_push(List *,Field *);
extern Value *jet_rt_record_new_jet_reflect_value(const JetString *,const JetString *,const JetString *,List *);
extern Value *jet_rt_handle_clone_jet_reflect_value(Value *);
extern void jet_rt_handle_drop_jet_reflect_value(Value *);
JET_STRING_INTO(jet_rt_record_get_jet_reflect_value_type_name,Value *)
JET_STRING_INTO(jet_rt_record_get_jet_reflect_value_path,Value *)
JET_STRING_INTO(jet_rt_record_get_jet_reflect_value_display,Value *)
extern List *jet_rt_record_get_jet_reflect_value_fields(Value *);
JET_STRING_INTO(jet_rt_handle_show_jet_reflect_value,Value *)
JET_STRING_INTO(jet_rt_handle_display_jet_reflect_value,Value *)
extern Field *jet_rt_record_new_jet_reflect_field(const JetString *,Value *);
extern Field *jet_rt_handle_clone_jet_reflect_field(Field *);
extern void jet_rt_handle_drop_jet_reflect_field(Field *);
JET_STRING_INTO(jet_rt_record_get_jet_reflect_field_name,Field *)
extern Value *jet_rt_record_get_jet_reflect_field_value(Field *);
JET_STRING_INTO(jet_rt_handle_show_jet_reflect_field,Field *)
extern void jet_rt_reflect_value_hold_int(Value *,int64_t);
extern void jet_rt_reflect_value_hold_float(Value *,double);
extern void jet_rt_reflect_value_hold_bool(Value *,bool);
extern void jet_rt_reflect_value_hold_char(Value *,int64_t);
extern void jet_rt_reflect_value_hold_string(Value *,const JetString *);
extern int64_t jet_rt_reflect_value_int(Value *,int64_t *);
extern int64_t jet_rt_reflect_value_float(Value *,int64_t *);
extern int64_t jet_rt_reflect_value_bool(Value *,int64_t *);
extern int64_t jet_rt_reflect_value_char(Value *,int64_t *);
extern int64_t jet_rt_reflect_value_string(Value *,JetString *);
extern Case *jet_rt_record_new_jet_reflect_case(const JetString *,const JetString *,List *);
extern Case *jet_rt_handle_clone_jet_reflect_case(Case *);
extern void jet_rt_handle_drop_jet_reflect_case(Case *);
JET_STRING_INTO(jet_rt_record_get_jet_reflect_case_name,Case *)
JET_STRING_INTO(jet_rt_record_get_jet_reflect_case_path,Case *)
extern List *jet_rt_record_get_jet_reflect_case_fields(Case *);
JET_STRING_INTO(jet_rt_handle_show_jet_reflect_case,Case *)
extern void jet_rt_reflect_value_set_case(Value *,Case *);
extern int64_t jet_rt_reflect_value_case(Value *,int64_t *);
static struct { void *pointer; int64_t bytes,align; unsigned frees; } watched[256];
static size_t count;
static unsigned intercepted;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *p,int64_t bytes,int64_t align) {
    ++intercepted;
    for(size_t i=0;i<count;++i) if(watched[i].pointer==p) {
        assert(bytes==watched[i].bytes && align==watched[i].align); assert(++watched[i].frees==1);
    }
}
// Every value owns its own text, so no block is watched twice.
static void watch(void *p,int64_t bytes,int64_t align) {
    assert(p && count<256);
    for(size_t i=0;i<count;++i) assert(watched[i].pointer!=p);
    watched[count].pointer=p; watched[count].bytes=bytes; watched[count].align=align; watched[count++].frees=0;
}
static void watch_text(const JetString *t) { jet_string_watch_blocks(t,watch); }
static void done(void) { assert(intercepted>0); for(size_t i=0;i<count;++i) assert(watched[i].frees==1); count=0; }
static JetString text(const char *s) { JetString v; jet_rt_string_from_static_into(&v,s,(int64_t)strlen(s)); return v; }
static void value_is(const JetString *v,const char *s) { assert(jet_string_len(v)==(int64_t)strlen(s)); assert(memcmp(jet_string_data(v),s,strlen(s))==0); }
// A record's text slot holds a copy of `source`'s text: a long one in an
// owner of its own, a short one inline.
static void holds(const JetString *slot,const JetString *source) {
    assert(jet_string_len(slot)==jet_string_len(source) && memcmp(jet_string_data(slot),jet_string_data(source),(size_t)jet_string_len(source))==0);
    if(jet_string_is_owned(source)) assert(jet_string_is_owned(slot) && jet_string_owner(slot)!=jet_string_owner(source));
    else assert(jet_string_is_inline(slot));
}
// A rendering is a String value the caller owns: its drop frees each block it holds once.
static void owned_text_is(JetString v,const char *s) { value_is(&v,s); watch_text(&v); jet_rt_string_drop(&v); done(); }
static void owned_int_is(int64_t t,int64_t raw) { assert(jet_int_owned_to_i64(t)==raw); jet_rt_int_drop(t); }
static void ranges(void) {
    int64_t hi=jet_int_owned_from_i64(INT64_MAX),lo=jet_int_owned_from_i64(INT64_MIN);
    Range *a=jet_rt_record_new_jet_range(lo,hi,255), *b=jet_rt_handle_clone_jet_range(a);
    int64_t first=jet_rt_record_get_jet_range_start(a),second=jet_rt_record_get_jet_range_start(a);
    assert(first!=lo && second!=lo && first!=second); jet_rt_int_drop(lo); jet_rt_int_drop(hi);
    owned_int_is(first,INT64_MIN); owned_int_is(second,INT64_MIN);
    owned_int_is(jet_rt_record_get_jet_range_end(a),INT64_MAX);
    assert(a!=b && a->exclusive==1 && jet_rt_record_get_jet_range_exclusive(a) && jet_rt_handle_eq_jet_range(a,b));
    int64_t *slots[]={&b->start,&b->end,&b->exclusive};
    for(size_t i=0;i<3;++i) { *slots[i]^=1; assert(!jet_rt_handle_eq_jet_range(a,b)); *slots[i]^=1; }
    b->exclusive^=256; assert(jet_rt_handle_eq_jet_range(a,b));
    const char *golden="Range { start: -9223372036854775808, end: 9223372036854775807, exclusive: true }";
    owned_text_is(jet_rt_handle_show_jet_range(a),golden); owned_text_is(jet_rt_handle_display_jet_range(a),golden); owned_text_is(jet_rt_handle_debug_jet_range(a),golden);
    watch(a,24,8); watch(b,24,8); jet_rt_handle_drop_jet_range(a); jet_rt_handle_drop_jet_range(b); done();
    a=jet_rt_record_new_jet_range(9,-4,0); owned_text_is(jet_rt_handle_show_jet_range(a),"Range { start: 9, end: -4, exclusive: false }");
    watch(a,24,8); jet_rt_handle_drop_jet_range(a); done(); jet_rt_handle_drop_jet_range(NULL);
}
static void solvers(void) {
    int64_t hi=jet_int_owned_from_i64(INT64_MAX),lo=jet_int_owned_from_i64(INT64_MIN);
    Solver *a=jet_rt_record_new_solver(lo,hi,lo), *b=jet_rt_handle_clone_solver(a);
    int64_t first=jet_rt_record_get_solver_seed(a),second=jet_rt_record_get_solver_seed(a);
    assert(first!=lo && second!=lo && first!=second); jet_rt_int_drop(hi); jet_rt_int_drop(lo);
    owned_int_is(first,INT64_MIN); owned_int_is(second,INT64_MIN);
    owned_int_is(jet_rt_record_get_solver_checked(a),INT64_MAX); owned_int_is(jet_rt_record_get_solver_failures(a),INT64_MIN);
    assert(a!=b && jet_rt_handle_eq_solver(a,b)); int64_t *slots[]={&b->seed,&b->checked,&b->failures};
    for(size_t i=0;i<3;++i) { *slots[i]^=1; assert(!jet_rt_handle_eq_solver(a,b)); *slots[i]^=1; }
    owned_text_is(jet_rt_handle_show_solver(a),"Solver { seed: -9223372036854775808, checked: 9223372036854775807, failures: -9223372036854775808 }");
    watch(a,24,8); watch(b,24,8); jet_rt_handle_drop_solver(a); jet_rt_handle_drop_solver(b); done(); jet_rt_handle_drop_solver(NULL);
}
// A new Value holds copies of its texts: the lent values stay the caller's,
// and the Value's copies outlive their drop.
static Value *value(const char *type,const char *path,const char *display,List *list) {
    JetString t=text(type), p=text(path), d=text(display);
    Value *v=jet_rt_record_new_jet_reflect_value(&t,&p,&d,list);
    holds(&v->type_name,&t); holds(&v->path,&p); holds(&v->display,&d); assert(v->fields==list && v->kind==0 && v->held==NULL);
    jet_rt_string_drop(&t); jet_rt_string_drop(&p); jet_rt_string_drop(&d);
    value_is(&v->type_name,type); value_is(&v->path,path); value_is(&v->display,display);
    return v;
}
static Field *field(const char *name,Value *v) {
    JetString n=text(name); Field *f=jet_rt_record_new_jet_reflect_field(&n,v);
    holds(&f->name,&n); assert(f->value==v); jet_rt_string_drop(&n); value_is(&f->name,name); return f;
}
static void watch_value(Value *v);
static void watch_field(Field *f) { watch(f,32,8); watch_text(&f->name); watch_value(f->value); }
static void watch_list(List *l) {
    watch(l,24,8); if(l->capacity) watch(l->data,l->capacity*8,8);
    for(int64_t i=0;i<l->length;++i) watch_field(l->data[i]);
}
static void watch_case(Case *c) { watch(c,56,8); watch_text(&c->name); watch_text(&c->path); watch_list(c->fields); }
static void watch_value(Value *v) {
    watch(v,120,8); watch_text(&v->type_name); watch_text(&v->path); watch_text(&v->display);
    if(v->kind==5) watch_text(&v->scalar.text);
    watch_list(v->fields);
    if(v->held) watch_case(v->held);
}
static const char *const RECORD_TYPE="reflect.Record, a type name past the compact sizes";
static const char *const RECORD_DISPLAY="{x: 42, other: 7} as a display past the compact sizes";
static void reflections(void) {
    List *empty=jet_rt_record_seq_list_rec_jet_reflect_field_new(0);
    Value *leaf=value("Int","root.x","42",empty); Field *f=field("x",leaf);
    assert(jet_string_is_inline(&leaf->type_name) && jet_string_is_inline(&leaf->path) && jet_string_is_inline(&leaf->display) && jet_string_is_inline(&f->name));
    List *rows=jet_rt_record_seq_list_rec_jet_reflect_field_new(1);
    jet_rt_record_seq_list_rec_jet_reflect_field_push(rows,f);
    assert(jet_rt_record_seq_list_rec_jet_reflect_field_len(rows)==1 && jet_rt_record_seq_list_rec_jet_reflect_field_get(rows,0)==f);
    Field **old=rows->data; int64_t capacity=rows->capacity;
    Field *extra=field("other",value("Int","root.other","7",jet_rt_record_seq_list_rec_jet_reflect_field_new(0)));
    watch(old,capacity*8,8); jet_rt_record_seq_list_rec_jet_reflect_field_push(rows,extra); done(); // reserve frees old buffer exactly once
    Value *root=value(RECORD_TYPE,"root",RECORD_DISPLAY,rows), *clone=jet_rt_handle_clone_jet_reflect_value(root);
    // A clone is a new record and field list with copies of its own of the long texts.
    assert(root!=clone && root->fields!=clone->fields && root->fields->data!=clone->fields->data);
    holds(&clone->type_name,&root->type_name); holds(&clone->path,&root->path); holds(&clone->display,&root->display);
    Field *copied=jet_rt_record_seq_list_rec_jet_reflect_field_get(clone->fields,0);
    assert(copied!=f && copied->value!=leaf && copied->value->fields!=empty);
    holds(&copied->name,&f->name); holds(&copied->value->display,&leaf->display);
    assert(jet_rt_record_get_jet_reflect_value_fields(root)==rows);
    JetString tn=jet_rt_record_get_jet_reflect_value_type_name(root), p=jet_rt_record_get_jet_reflect_value_path(root), d=jet_rt_record_get_jet_reflect_value_display(root), name=jet_rt_record_get_jet_reflect_field_name(f);
    // Long reads are copies of their own; short ones are inline.
    holds(&tn,&root->type_name); holds(&p,&root->path); holds(&d,&root->display); holds(&name,&f->name);
    Value *got=jet_rt_record_get_jet_reflect_field_value(f); Field *fc=jet_rt_handle_clone_jet_reflect_field(f);
    assert(got!=leaf && fc!=f && fc->value!=leaf); holds(&got->display,&leaf->display); holds(&fc->name,&f->name);
    char shown_type[128]; snprintf(shown_type,sizeof shown_type,"Value(%s)",RECORD_TYPE);
    owned_text_is(jet_rt_handle_show_jet_reflect_value(root),shown_type);
    JetString shown=jet_rt_handle_display_jet_reflect_value(root); // the display is a copy of the record's text
    holds(&shown,&root->display); holds(&shown,&d); jet_rt_string_drop(&shown);
    owned_text_is(jet_rt_handle_show_jet_reflect_field(f),"Field(x: 42)");
    watch_value(root); watch_value(clone); watch_value(got); watch_field(fc);
    jet_rt_handle_drop_jet_reflect_value(root); jet_rt_handle_drop_jet_reflect_value(clone); jet_rt_handle_drop_jet_reflect_value(got); jet_rt_handle_drop_jet_reflect_field(fc);
    // The long reads outlive every record: each is a text of its own.
    value_is(&tn,RECORD_TYPE); value_is(&p,"root"); value_is(&d,RECORD_DISPLAY); value_is(&name,"x");
    watch_text(&tn); watch_text(&p); watch_text(&d); watch_text(&name);
    jet_rt_string_drop(&tn); jet_rt_string_drop(&p); jet_rt_string_drop(&d); jet_rt_string_drop(&name);
    done();
    jet_rt_handle_drop_jet_reflect_value(NULL); jet_rt_handle_drop_jet_reflect_field(NULL);
}
// A Value owns the Case it was given: a read hands out a copy, a clone copies
// it, and a Value with none reads absent.
static const char *const CASE_PATH="shapes.Shape.Circle, a case path past the compact sizes";
static void cases(void) {
    int64_t out=0;
    Value *plain=value("Int","Int","1",jet_rt_record_seq_list_rec_jet_reflect_field_new(0));
    assert(plain->held==NULL && !jet_rt_reflect_value_case(plain,&out));
    List *payload=jet_rt_record_seq_list_rec_jet_reflect_field_new(1);
    jet_rt_record_seq_list_rec_jet_reflect_field_push(payload,field("radius",value("Int","Int","2",jet_rt_record_seq_list_rec_jet_reflect_field_new(0))));
    JetString n=text("Circle"), p=text(CASE_PATH);
    Case *c=jet_rt_record_new_jet_reflect_case(&n,&p,payload);
    holds(&c->name,&n); holds(&c->path,&p); assert(c->fields==payload && jet_string_is_inline(&c->name));
    jet_rt_string_drop(&n); jet_rt_string_drop(&p); value_is(&c->path,CASE_PATH);
    Value *shape=value("Shape","shapes.Shape","Circle(radius: 2)",jet_rt_record_seq_list_rec_jet_reflect_field_new(0));
    jet_rt_reflect_value_set_case(shape,c); assert(shape->held==c);
    Value *twin=jet_rt_handle_clone_jet_reflect_value(shape);
    assert(twin->held!=c && twin->held->fields!=payload); holds(&twin->held->name,&c->name); holds(&twin->held->path,&c->path);
    assert(jet_rt_reflect_value_case(shape,&out)==1);
    Case *read=(Case *)out; assert(read!=c); holds(&read->path,&c->path); holds(&read->path,&twin->held->path);
    assert(jet_rt_record_get_jet_reflect_case_fields(read)==read->fields && read->fields->length==1);
    JetString name=jet_rt_record_get_jet_reflect_case_name(read), path=jet_rt_record_get_jet_reflect_case_path(read);
    value_is(&name,"Circle"); holds(&path,&c->path); holds(&path,&read->path);
    jet_rt_string_drop(&name); jet_rt_string_drop(&path);
    owned_text_is(jet_rt_handle_show_jet_reflect_case(read),"Case(Circle)");
    Case *copy=jet_rt_handle_clone_jet_reflect_case(read);
    watch_case(read); watch_case(copy); watch_value(plain); watch_value(shape); watch_value(twin);
    jet_rt_handle_drop_jet_reflect_case(read); jet_rt_handle_drop_jet_reflect_case(copy);
    jet_rt_handle_drop_jet_reflect_value(plain); jet_rt_handle_drop_jet_reflect_value(shape); jet_rt_handle_drop_jet_reflect_value(twin);
    done();
    jet_rt_handle_drop_jet_reflect_case(NULL);
}
// A held scalar is the Value's own text: a String read writes a copy of it,
// a clone copies it, and a read of another kind (or of a Value with none) is
// absent.
static void scalars(void) {
    int64_t out=0; double real=0; JetString said={0,0,0};
    Value *none=value("Unit","Unit","()",jet_rt_record_seq_list_rec_jet_reflect_field_new(0));
    assert(none->kind==0 && !jet_rt_reflect_value_int(none,&out) && !jet_rt_reflect_value_float(none,&out) && !jet_rt_reflect_value_bool(none,&out) && !jet_rt_reflect_value_char(none,&out) && !jet_rt_reflect_value_string(none,&said));
    int64_t lo=jet_int_owned_from_i64(INT64_MIN);
    Value *whole=value("Int","Int","-9223372036854775808",jet_rt_record_seq_list_rec_jet_reflect_field_new(0));
    jet_rt_reflect_value_hold_int(whole,lo); jet_rt_int_drop(lo);
    assert(whole->kind==1 && !jet_rt_reflect_value_string(whole,&said) && said.w2==0 && jet_rt_reflect_value_int(whole,&out)==1); owned_int_is(out,INT64_MIN);
    Value *twin=jet_rt_handle_clone_jet_reflect_value(whole);
    assert(twin->kind==1 && jet_rt_reflect_value_int(twin,&out)==1); owned_int_is(out,INT64_MIN);
    Value *fraction=value("Float","Float","2.5",jet_rt_record_seq_list_rec_jet_reflect_field_new(0));
    jet_rt_reflect_value_hold_float(fraction,2.5);
    assert(fraction->kind==2 && !jet_rt_reflect_value_int(fraction,&out) && jet_rt_reflect_value_float(fraction,&out)==1); memcpy(&real,&out,8); assert(real==2.5);
    Value *flag=value("Bool","Bool","true",jet_rt_record_seq_list_rec_jet_reflect_field_new(0));
    jet_rt_reflect_value_hold_bool(flag,true);
    assert(flag->kind==3 && jet_rt_reflect_value_bool(flag,&out)==1 && out==1);
    Value *letter=value("Char","Char","z",jet_rt_record_seq_list_rec_jet_reflect_field_new(0));
    jet_rt_reflect_value_hold_char(letter,'z');
    assert(letter->kind==4 && jet_rt_reflect_value_char(letter,&out)==1 && out=='z');
    // Past the compact sizes, so the held text, each read and each clone are
    // heap texts of their own.
    const char *long_text="a String scalar past the inline bytes and the compact sizes";
    JetString s=text(long_text); Value *words=value("String","String",long_text,jet_rt_record_seq_list_rec_jet_reflect_field_new(0));
    jet_rt_reflect_value_hold_string(words,&s); assert(words->kind==5); holds(&words->scalar.text,&s);
    jet_rt_string_drop(&s); value_is(&words->scalar.text,long_text);
    assert(jet_rt_reflect_value_string(words,&said)==1); holds(&said,&words->scalar.text); value_is(&said,long_text);
    jet_rt_string_drop(&said); value_is(&words->scalar.text,long_text);
    Value *echo=jet_rt_handle_clone_jet_reflect_value(words);
    assert(echo->kind==5); holds(&echo->scalar.text,&words->scalar.text);
    JetString short_text=text("short"); Value *brief=value("String","String","short",jet_rt_record_seq_list_rec_jet_reflect_field_new(0));
    jet_rt_reflect_value_hold_string(brief,&short_text); jet_rt_string_drop(&short_text);
    assert(brief->kind==5 && jet_string_is_inline(&brief->scalar.text) && jet_rt_reflect_value_string(brief,&said)==1 && jet_string_is_inline(&said)); value_is(&said,"short"); jet_rt_string_drop(&said);
    Value *all[]={none,whole,twin,fraction,flag,letter,words,echo,brief};
    for(size_t i=0;i<9;++i) watch_value(all[i]);
    for(size_t i=0;i<9;++i) jet_rt_handle_drop_jet_reflect_value(all[i]);
    done();
}
int main(int argc,char **argv) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    if(argc>1) {
        if(strcmp(argv[1],"bounds-equal")==0 || strcmp(argv[1],"bounds-negative")==0) {
            List *list=jet_rt_record_seq_list_rec_jet_reflect_field_new(0);
            jet_rt_host_init();
            JetString pending=text("flushed"); void *error=NULL;
            assert(jet_std_io_stdout_write(jet_std_io_stdout(),&pending,&error)==1);
            jet_rt_string_drop(&pending); // no explicit flush; bounds stop must flush
            (void)jet_rt_record_seq_list_rec_jet_reflect_field_get(list,strcmp(argv[1],"bounds-negative")==0?-1:0);
        } else {
            int64_t hi=jet_int_owned_from_i64(INT64_MAX),over=jet_int_add(hi,1);
            if(strcmp(argv[1],"range-overflow")==0) (void)jet_rt_record_new_jet_range(0,over,0);
            else if(strcmp(argv[1],"solver-overflow")==0) (void)jet_rt_record_new_solver(0,0,over);
            else return 2;
        }
        assert(!"stop mode returned"); return 1;
    }
    ranges(); solvers(); reflections(); cases(); scalars(); puts("ScalarReflect ownership/equality/render OK"); return 0;
}
