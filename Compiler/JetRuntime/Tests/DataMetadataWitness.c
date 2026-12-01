// Real native providers only.
// Private carriers are fixed by DataABI.jet, not checked-IR layouts.
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "DataPublicGoldens.h"
#include "JetStringValue.h"
// A text list's elements are still text handles ([data,len,cap,cache]).
typedef struct { unsigned char *data; int64_t len, cap, cache; } Text;
typedef struct { int64_t len, cap; Text **data; } TextList;
typedef struct { JetString scope, revision; } Authority;
typedef struct { int64_t kind; JetString locator, member; TextList *parameters; } Source;
typedef struct { Source *source; int64_t format; Authority *authority; } Provenance;
typedef struct { JetString id, source, content, schema; int64_t format; } Snapshot;
// The read-only view a lent field export writes.
typedef struct { const unsigned char *data; int64_t len, cap; } View;
_Static_assert(sizeof(Authority)==48 && sizeof(Source)==64 && sizeof(Provenance)==24 && sizeof(Snapshot)==104 && sizeof(TextList)==24,"DataABI private carriers");
_Static_assert(offsetof(Authority,revision)==24 && offsetof(Source,locator)==8 && offsetof(Source,member)==32 && offsetof(Source,parameters)==56 && offsetof(Snapshot,source)==24 && offsetof(Snapshot,content)==48 && offsetof(Snapshot,schema)==72 && offsetof(Snapshot,format)==96,"DataABI String slots");
extern void jet_rt_alloc_init(void);
extern void *jet_rt_alloc(int64_t,int64_t);
extern void jet_rt_free(void *,int64_t,int64_t);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_from_static_into(JetString *,const void *,int64_t);
// Each takes a String value's address, or a text handle.
extern void jet_rt_string_drop(void *);
extern bool jet_rt_string_eq(const void *,const void *);
#define FAMILY(T,name) extern T *jet_rt_handle_clone_##name(T *); extern void jet_rt_handle_drop_##name(T *); extern bool jet_rt_handle_eq_##name(T *,T *)
typedef int64_t DataFormat;
typedef int64_t DataLoaderKind;
typedef Authority DataAuthority;
typedef Source DataSourceIdentity;
typedef Provenance DataProvenance;
typedef Snapshot DataSnapshotIdentity;
FAMILY(DataFormat,data_format); FAMILY(DataLoaderKind,data_loader_kind); FAMILY(DataAuthority,data_authority); FAMILY(DataSourceIdentity,data_source_identity); FAMILY(DataProvenance,data_provenance); FAMILY(DataSnapshotIdentity,data_snapshot_identity);
JET_STRING_INTO(jet_rt_handle_show_data_format,DataFormat *)
JET_STRING_INTO(jet_rt_handle_show_data_loader_kind,DataLoaderKind *)
JET_STRING_INTO(jet_rt_handle_show_data_authority,Authority *)
JET_STRING_INTO(jet_rt_handle_show_data_source_identity,Source *)
JET_STRING_INTO(jet_rt_handle_show_data_snapshot_identity,Snapshot *)
extern Authority *jet_rt_record_new_data_authority(const JetString *,const JetString *);
JET_STRING_INTO(jet_rt_record_get_data_authority_scope,Authority *)
JET_STRING_INTO(jet_rt_record_get_data_authority_revision,Authority *)
extern Source *jet_rt_handle_field_data_provenance_source(Provenance *);
extern Authority *jet_rt_handle_field_data_provenance_authority(Provenance *);
extern void jet_rt_handle_field_data_source_identity_locator(Source *,View *);
extern void jet_rt_handle_field_data_source_identity_member(Source *,View *);
extern Snapshot *jet_rt_record_new_data_snapshot_identity(const JetString *,const JetString *,const JetString *,const JetString *,int64_t);
JET_STRING_INTO(jet_rt_record_get_data_snapshot_identity_id,Snapshot *)
JET_STRING_INTO(jet_rt_record_get_data_snapshot_identity_source,Snapshot *)
JET_STRING_INTO(jet_rt_record_get_data_snapshot_identity_content,Snapshot *)
JET_STRING_INTO(jet_rt_record_get_data_snapshot_identity_schema,Snapshot *)
extern int64_t jet_rt_record_get_data_snapshot_identity_format(Snapshot *);
static struct {void *ptr; int64_t size, align; unsigned frees;} watched[128];
static size_t count;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *ptr,int64_t size,int64_t align) {
    for(size_t i=0;i<count;i++) if(watched[i].ptr==ptr){assert(size==watched[i].size && align==watched[i].align);assert(++watched[i].frees==1);}
}
// Texts are shared by owner count, so a carrier and its clone can name the
// same text block; each block is watched once and must be freed exactly once.
static void watch(void *p,int64_t n,int64_t a){for(size_t i=0;i<count;i++)if(watched[i].ptr==p){assert(watched[i].size==n && watched[i].align==a);return;}assert(count<128);watched[count].ptr=p;watched[count].size=n;watched[count].align=a;watched[count++].frees=0;}
static void watch_handle(Text *t){watch((char *)(t)-8,104,8);if((const char *)t->data!=(const char *)t+32)watch(t->data,t->cap,1);}
static void watch_value(const JetString *v){jet_string_watch_blocks(v,watch);}
static void watch_authority(Authority *a){watch(a,sizeof(Authority),8);watch_value(&a->scope);watch_value(&a->revision);}
static void watch_source_shell(Source *s){watch(s,sizeof(Source),8);watch(s->parameters,24,8);if(s->parameters->cap)watch(s->parameters->data,s->parameters->cap*8,8);}
static void watch_source(Source *s){watch_source_shell(s);watch_value(&s->locator);watch_value(&s->member);for(int64_t i=0;i<s->parameters->len;i++)watch_handle(s->parameters->data[i]);}
static void done(void){for(size_t i=0;i<count;i++)assert(watched[i].frees==1);count=0;}
static int64_t handle_refs(Text *t){return *(int64_t *)((char *)t-8) & 0x3fffffffffffffff;}
// The owner count of a long String value (past the compact sizes): the word
// before its heap text.
static int64_t owners(const JetString *v){assert(jet_string_is_owned(v) && !(v->w2 & JET_STRING_COMPACT));return *(const int64_t *)(uintptr_t)(jet_string_owner(v)-8) & 0x3fffffffffffffff;}
static Text *handle_bytes(const void *s,size_t n){return jet_rt_string_from_static(s,(int64_t)n);}
static Text *handle(const char *s){return handle_bytes(s,strlen(s));}
static JetString bytes(const void *s,size_t n){JetString v;jet_rt_string_from_static_into(&v,s,(int64_t)n);return v;}
static JetString text(const char *s){return bytes(s,strlen(s));}
// An owned copy whose first byte differs, for inequality probes on shared texts.
static Text *flipped_handle(Text *t){unsigned char b[16];assert(t->len>0 && t->len<=16);memcpy(b,t->data,(size_t)t->len);b[0]^=0x20;Text *c=handle_bytes(b,(size_t)t->len);assert(c!=t && c->len==t->len && !memcmp(c->data,b,(size_t)t->len) && handle_refs(c)==1);return c;}
static JetString flipped(const JetString *v){unsigned char b[64];int64_t n=jet_string_len(v);assert(n>0 && n<=64);memcpy(b,jet_string_data(v),(size_t)n);b[0]^=0x20;JetString c=bytes(b,(size_t)n);assert(jet_string_len(&c)==n && !memcmp(jet_string_data(&c),b,(size_t)n) && !jet_rt_string_eq(&c,v));return c;}
// A record's text slot holds `source`'s text: a long one shares its owner,
// a short one is inline.
static void holds(const JetString *slot,const JetString *source){
    assert(jet_string_len(slot)==jet_string_len(source) && !memcmp(jet_string_data(slot),jet_string_data(source),(size_t)jet_string_len(source)));
    if(jet_string_is_owned(source))assert(jet_string_owner(slot)==jet_string_owner(source));else assert(jet_string_is_inline(slot));
}
// Checks the last holder of value `v` and drops it: each block it holds is freed once.
static void last(JetString *v,const void *s,size_t n){assert(jet_string_len(v)==(int64_t)n && !memcmp(jet_string_data(v),s,n));if(jet_string_is_owned(v))assert(owners(v)==1);watch_value(v);jet_rt_string_drop(v);done();}
// A rendering is a String value the caller owns: its drop frees each block it holds once.
static void shows(JetString v,const void *s,size_t n){assert(jet_string_len(&v)==(int64_t)n);assert(!memcmp(jet_string_data(&v),s,n));watch_value(&v);jet_rt_string_drop(&v);done();}
static void shown(JetString v,const char *s){shows(v,s,strlen(s));}
// Checks a getter's String value of field text `field` and drops it: a short
// text reads inline, a long one as one more owner of the field's; `after`
// owners remain.
static void read_is(JetString v,const JetString *field,const void *s,size_t n,int64_t after){
    assert(jet_string_len(&v)==(int64_t)n && !memcmp(jet_string_data(&v),s,n));
    if(n<=JET_STRING_INLINE_MAX){assert(jet_string_is_inline(&v));jet_rt_string_drop(&v);return;}
    assert(jet_string_owner(&v)==jet_string_owner(field) && owners(field)==after+1);jet_rt_string_drop(&v);assert(owners(field)==after);
}
// A Source made by hand, as Core lays it out: it takes `locator` and
// `member` as its own.
static Source *source(JetString locator,JetString member,Text *parameter){Source *s=jet_rt_alloc(sizeof(Source),8);s->kind=3;s->locator=locator;s->member=member;s->parameters=jet_rt_alloc(24,8);s->parameters->len=s->parameters->cap=parameter?1:0;s->parameters->data=parameter?jet_rt_alloc(8,8):(Text **)(uintptr_t)8;if(parameter)s->parameters->data[0]=parameter;return s;}
static void policy_goldens(void){
    for(size_t i=0;i<sizeof(parameter_goldens)/sizeof(*parameter_goldens);i++){
        const PublicGolden *g=&parameter_goldens[i];Source *s=source(text(""),text(""),handle_bytes(g->input,g->input_len));JetString out=jet_rt_handle_show_data_source_identity(s);const unsigned char *od=jet_string_data(&out);assert(jet_string_len(&out)==(int64_t)g->expected_len+7);assert(!memcmp(od,"Value:?",7));assert(!memcmp(od+7,g->expected,g->expected_len));jet_rt_string_drop(&out);jet_rt_handle_drop_data_source_identity(s);
    }
    for(size_t i=0;i<sizeof(locator_goldens)/sizeof(*locator_goldens);i++){
        const PublicGolden *g=&locator_goldens[i];Source *s=source(bytes(g->input,g->input_len),text(""),NULL);JetString out=jet_rt_handle_show_data_source_identity(s);const unsigned char *od=jet_string_data(&out);assert(jet_string_len(&out)==(int64_t)g->expected_len+6);assert(!memcmp(od,"Value:",6));assert(!memcmp(od+6,g->expected,g->expected_len));jet_rt_string_drop(&out);jet_rt_handle_drop_data_source_identity(s);
    }
    for(size_t i=0;i<sizeof(member_goldens)/sizeof(*member_goldens);i++){
        const PublicGolden *g=&member_goldens[i];Source *s=source(text(""),bytes(g->input,g->input_len),NULL);JetString out=jet_rt_handle_show_data_source_identity(s);const unsigned char *od=jet_string_data(&out);size_t prefix=g->input_len?7:6;assert(jet_string_len(&out)==(int64_t)(g->expected_len+prefix));assert(!memcmp(od,"Value:#",prefix));assert(!memcmp(od+prefix,g->expected,g->expected_len));jet_rt_string_drop(&out);jet_rt_handle_drop_data_source_identity(s);
    }
    for(size_t i=0;i<sizeof(authority_goldens)/sizeof(*authority_goldens);i++){
        const PublicGolden *g=&authority_goldens[i];JetString input=bytes(g->input,g->input_len),empty=text("");Authority *a=jet_rt_record_new_data_authority(&input,&empty);shows(jet_rt_handle_show_data_authority(a),g->expected,g->expected_len);assert(jet_rt_string_eq(&a->scope,&input));jet_rt_handle_drop_data_authority(a);
        a=jet_rt_record_new_data_authority(&empty,&input);JetString out=jet_rt_handle_show_data_authority(a);const unsigned char *od=jet_string_data(&out);size_t prefix=g->input_len?1:0;assert(jet_string_len(&out)==(int64_t)(g->expected_len+prefix));if(prefix)assert(od[0]=='@');assert(!memcmp(od+prefix,g->expected,g->expected_len));jet_rt_string_drop(&out);jet_rt_handle_drop_data_authority(a);jet_rt_string_drop(&input);jet_rt_string_drop(&empty);
    }
}
static void enums(void){
    const char *formats[]={"csv","json","jsonl","parquet","arrow"},*kinds[]={"File","URL","Database","Value"};
    for(int64_t i=0;i<5;i++){DataFormat *a=jet_rt_alloc(8,8);*a=i;DataFormat *b=jet_rt_handle_clone_data_format(a);assert(a!=b && *a==*b && jet_rt_handle_eq_data_format(a,b));shown(jet_rt_handle_show_data_format(a),formats[i]);*b=(i+1)%5;assert(!jet_rt_handle_eq_data_format(a,b));watch(a,8,8);watch(b,8,8);jet_rt_handle_drop_data_format(a);jet_rt_handle_drop_data_format(b);done();}
    for(int64_t i=0;i<4;i++){DataLoaderKind *a=jet_rt_alloc(8,8);*a=i;DataLoaderKind *b=jet_rt_handle_clone_data_loader_kind(a);assert(a!=b && jet_rt_handle_eq_data_loader_kind(a,b));shown(jet_rt_handle_show_data_loader_kind(a),kinds[i]);*b=(i+1)%4;assert(!jet_rt_handle_eq_data_loader_kind(a,b));watch(a,8,8);watch(b,8,8);jet_rt_handle_drop_data_loader_kind(a);jet_rt_handle_drop_data_loader_kind(b);done();}
    jet_rt_handle_drop_data_format(NULL);jet_rt_handle_drop_data_loader_kind(NULL);
}
// Past the compact sizes, so sharing shows in the owner count.
static const char LONG_SCOPE[]="scope.of-a-data-authority.past-the-compact-sizes";
static const char LONG_LOCATOR[]="file:///data/a-source-locator-past-the-compact-sizes.csv";
static void owners_shared(void){
    JetString scope=text(LONG_SCOPE),revision=text("rev");Authority *a=jet_rt_record_new_data_authority(&scope,&revision),*b=jet_rt_handle_clone_data_authority(a);
    assert(a!=b && jet_rt_handle_eq_data_authority(a,b));holds(&a->scope,&scope);holds(&b->scope,&scope);holds(&a->revision,&revision);holds(&b->revision,&revision);assert(owners(&scope)==3);
    char golden[96];snprintf(golden,sizeof golden,"%s@rev",LONG_SCOPE);shown(jet_rt_handle_show_data_authority(a),golden);
    read_is(jet_rt_record_get_data_authority_scope(a),&a->scope,LONG_SCOPE,strlen(LONG_SCOPE),3);read_is(jet_rt_record_get_data_authority_revision(a),&a->revision,"rev",3,0);
    JetString kept=b->scope;b->scope=flipped(&kept);assert(!jet_rt_handle_eq_data_authority(a,b));jet_rt_string_drop(&b->scope);b->scope=kept;kept=b->revision;b->revision=flipped(&kept);assert(!jet_rt_handle_eq_data_authority(a,b));jet_rt_string_drop(&b->revision);b->revision=kept;
    watch(a,sizeof(Authority),8);watch(b,sizeof(Authority),8);jet_rt_handle_drop_data_authority(a);jet_rt_handle_drop_data_authority(b);done();last(&scope,LONG_SCOPE,strlen(LONG_SCOPE));last(&revision,"rev",3);
    Source *s=source(text(LONG_LOCATOR),text("mem"),handle("key=value")),*copy=jet_rt_handle_clone_data_source_identity(s);
    assert(s!=copy && s->parameters!=copy->parameters && s->parameters->data!=copy->parameters->data && s->parameters->data[0]==copy->parameters->data[0] && handle_refs(s->parameters->data[0])==2);
    holds(&copy->locator,&s->locator);holds(&copy->member,&s->member);assert(owners(&s->locator)==2 && jet_string_is_inline(&s->member) && jet_rt_handle_eq_data_source_identity(s,copy));
    // The lent view reads the slot's bytes in place, with no owner of its own.
    View view;jet_rt_handle_field_data_source_identity_locator(s,&view);assert(view.data==jet_string_data(&s->locator) && view.len==(int64_t)strlen(LONG_LOCATOR) && view.cap==view.len && owners(&s->locator)==2);
    jet_rt_handle_field_data_source_identity_member(s,&view);assert(view.data==jet_string_data(&s->member) && view.len==3 && view.cap==3 && !memcmp(view.data,"mem",3));
    copy->kind=0;assert(!jet_rt_handle_eq_data_source_identity(s,copy));copy->kind=3;
    kept=copy->locator;copy->locator=flipped(&kept);assert(!jet_rt_handle_eq_data_source_identity(s,copy));jet_rt_string_drop(&copy->locator);copy->locator=kept;
    kept=copy->member;copy->member=flipped(&kept);assert(!jet_rt_handle_eq_data_source_identity(s,copy));jet_rt_string_drop(&copy->member);copy->member=kept;
    Text *shared=copy->parameters->data[0];copy->parameters->data[0]=flipped_handle(shared);assert(!jet_rt_handle_eq_data_source_identity(s,copy));jet_rt_string_drop(copy->parameters->data[0]);copy->parameters->data[0]=shared;
    watch_source_shell(copy);jet_rt_handle_drop_data_source_identity(copy);done();assert(owners(&s->locator)==1 && handle_refs(s->parameters->data[0])==1);
    Source *ordered=source(text(""),text(""),handle("x=1"));
    Text **items=jet_rt_alloc(24,8);items[0]=ordered->parameters->data[0];items[1]=handle("x=2");items[2]=handle("x=1");
    jet_rt_free(ordered->parameters->data,8,8);ordered->parameters->data=items;ordered->parameters->len=ordered->parameters->cap=3;
    Source *ordered_copy=jet_rt_handle_clone_data_source_identity(ordered);
    assert(jet_rt_handle_eq_data_source_identity(ordered,ordered_copy));shown(jet_rt_handle_show_data_source_identity(ordered),"Value:?x=1&x=2&x=1");
    Text *swap=ordered_copy->parameters->data[0];ordered_copy->parameters->data[0]=ordered_copy->parameters->data[1];ordered_copy->parameters->data[1]=swap;
    assert(!jet_rt_handle_eq_data_source_identity(ordered,ordered_copy));ordered_copy->parameters->len=2;assert(!jet_rt_handle_eq_data_source_identity(ordered,ordered_copy));ordered_copy->parameters->len=3;
    watch_source(ordered);watch_source(ordered_copy);jet_rt_handle_drop_data_source_identity(ordered);jet_rt_handle_drop_data_source_identity(ordered_copy);done();
    Source *empty_source=source(text(""),text(""),NULL),*empty_copy=jet_rt_handle_clone_data_source_identity(empty_source);
    assert(jet_rt_handle_eq_data_source_identity(empty_source,empty_copy));watch_source(empty_source);watch_source(empty_copy);jet_rt_handle_drop_data_source_identity(empty_source);jet_rt_handle_drop_data_source_identity(empty_copy);done();
    Provenance *p=jet_rt_alloc(24,8);p->source=s;p->format=1;scope=text(LONG_SCOPE);revision=text("");p->authority=jet_rt_record_new_data_authority(&scope,&revision);jet_rt_string_drop(&scope);jet_rt_string_drop(&revision);
    Provenance *q=jet_rt_handle_clone_data_provenance(p);assert(p!=q && p->source!=q->source && p->authority!=q->authority);holds(&q->authority->scope,&p->authority->scope);holds(&q->source->locator,&p->source->locator);assert(owners(&p->authority->scope)==2 && owners(&s->locator)==2 && jet_rt_handle_eq_data_provenance(p,q));
    assert(jet_rt_handle_field_data_provenance_source(p)==p->source && jet_rt_handle_field_data_provenance_authority(p)==p->authority);
    q->source->kind=1;assert(!jet_rt_handle_eq_data_provenance(p,q));q->source->kind=3;q->format=2;assert(!jet_rt_handle_eq_data_provenance(p,q));q->format=1;
    kept=q->authority->scope;q->authority->scope=flipped(&kept);assert(!jet_rt_handle_eq_data_provenance(p,q));jet_rt_string_drop(&q->authority->scope);q->authority->scope=kept;
    watch(p,24,8);watch_source(p->source);watch_authority(p->authority);watch(q,24,8);watch_source(q->source);watch_authority(q->authority);jet_rt_handle_drop_data_provenance(p);jet_rt_handle_drop_data_provenance(q);done();
    const char *names[]={"id","source","content","schema"};JetString inputs[4];for(size_t i=0;i<4;i++)inputs[i]=text(names[i]);
    Snapshot *n=jet_rt_record_new_data_snapshot_identity(&inputs[0],&inputs[1],&inputs[2],&inputs[3],4),*m=jet_rt_handle_clone_data_snapshot_identity(n);
    JetString *in_n[]={&n->id,&n->source,&n->content,&n->schema},*in_m[]={&m->id,&m->source,&m->content,&m->schema};
    assert(n!=m && jet_rt_handle_eq_data_snapshot_identity(n,m));for(size_t i=0;i<4;i++){holds(in_n[i],&inputs[i]);holds(in_m[i],&inputs[i]);}
    JetString (*getters[])(Snapshot *)={jet_rt_record_get_data_snapshot_identity_id,jet_rt_record_get_data_snapshot_identity_source,jet_rt_record_get_data_snapshot_identity_content,jet_rt_record_get_data_snapshot_identity_schema};
    for(size_t i=0;i<4;i++){read_is(getters[i](n),in_n[i],names[i],strlen(names[i]),0);kept=*in_m[i];*in_m[i]=flipped(&kept);assert(!jet_rt_handle_eq_data_snapshot_identity(n,m));jet_rt_string_drop(in_m[i]);*in_m[i]=kept;}
    assert(jet_rt_record_get_data_snapshot_identity_format(n)==4);shown(jet_rt_handle_show_data_snapshot_identity(n),"SnapshotIdentity { id: id, source: source, content: content, schema: schema, format: arrow }");m->format=0;assert(!jet_rt_handle_eq_data_snapshot_identity(n,m));watch(n,sizeof(Snapshot),8);watch(m,sizeof(Snapshot),8);jet_rt_handle_drop_data_snapshot_identity(n);jet_rt_handle_drop_data_snapshot_identity(m);done();for(size_t i=0;i<4;i++)last(&inputs[i],names[i],strlen(names[i]));
    static const unsigned char raw_id[]={'i',0,'d','\n'};
    unsigned char long_raw[4200];memset(long_raw,'x',sizeof(long_raw));memcpy(long_raw,"token=raw",9);
    JetString raw=bytes(raw_id,sizeof(raw_id)),long_text=bytes(long_raw,sizeof(long_raw));
    Snapshot *raw_snapshot=jet_rt_record_new_data_snapshot_identity(&raw,&long_text,&long_text,&long_text,0);
    assert(jet_string_is_inline(&raw_snapshot->id) && owners(&long_text)==4);
    read_is(jet_rt_record_get_data_snapshot_identity_id(raw_snapshot),&raw_snapshot->id,raw_id,sizeof(raw_id),0);
    read_is(jet_rt_record_get_data_snapshot_identity_source(raw_snapshot),&raw_snapshot->source,long_raw,sizeof(long_raw),4);
    JetString raw_show=jet_rt_handle_show_data_snapshot_identity(raw_snapshot);const unsigned char *raw_data=jet_string_data(&raw_show);
    assert(jet_string_len(&raw_show)==(int64_t)(sizeof("SnapshotIdentity { id: , source: , content: , schema: , format: csv }")-1+sizeof(raw_id)+3*sizeof(long_raw)) && !memcmp(raw_data,"SnapshotIdentity { id: ",23) && !memcmp(raw_data+23,raw_id,sizeof(raw_id)));
    assert(!memcmp(raw_data+37,long_raw,sizeof(long_raw)));jet_rt_string_drop(&raw_show);
    watch(raw_snapshot,sizeof(Snapshot),8);jet_rt_handle_drop_data_snapshot_identity(raw_snapshot);done();last(&raw,raw_id,sizeof(raw_id));last(&long_text,long_raw,sizeof(long_raw));
    jet_rt_handle_drop_data_authority(NULL);jet_rt_handle_drop_data_source_identity(NULL);jet_rt_handle_drop_data_provenance(NULL);jet_rt_handle_drop_data_snapshot_identity(NULL);
}
int main(int argc,char **argv){assert(jet_rt_alloc_check_observe(0,(int64_t)(uintptr_t)observe_free)==1);jet_rt_alloc_init();if(argc==2){JetString empty=text("");int64_t ordinal=!strcmp(argv[1],"negative")?-1:5;(void)jet_rt_record_new_data_snapshot_identity(&empty,&empty,&empty,&empty,ordinal);assert(!"invalid format returned");}enums();owners_shared();policy_goldens();puts("DataMetadata36 ownership/equality/render OK");}
