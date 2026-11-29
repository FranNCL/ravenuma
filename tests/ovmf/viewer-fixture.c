/* QEMU/OVMF only. The child calls the stock guest browser. */
#include <stddef.h>
#include <stdint.h>
#include "viewer-payload.h"
#include "viewer-packages.h"

#define EFIAPI __attribute__((ms_abi))
#define ERR(n) (UINT64_C(0x8000000000000000) | (n))
#define SLOT(t, p, o) (*(t *)((uint8_t *)(p) + (o)))
#define LINE(c,s) ((c)->output((c),(const uint16_t *)L##s))

typedef uint64_t Status;
typedef struct { uint32_t a; uint16_t b, c; uint8_t d[8]; } Guid;
typedef struct Console Console;
struct Console { void *reset; Status (EFIAPI *output)(Console *, const uint16_t *); };
typedef struct {
    uint8_t before_output[0x40];
    Console *output;
    uint8_t before_runtime[0x10];
    void *runtime, *boot;
} System;
_Static_assert(offsetof(System, runtime) == 0x58 && offsetof(System, boot) == 0x60, "UEFI x64");

typedef Status (EFIAPI *Locate)(const Guid *, void *, void **);
typedef Status (EFIAPI *Install)(void **, const Guid *, uint32_t, const void *);
typedef Status (EFIAPI *Uninstall)(void *, const Guid *, const void *);
typedef Status (EFIAPI *Load)(uint8_t, void *, void *, const void *, size_t, void **);
typedef Status (EFIAPI *Start)(void *, size_t *, uint16_t **);
typedef Status (EFIAPI *NewList)(void *, const void *, void *, void **);
typedef Status (EFIAPI *Remove)(void *, void *);
typedef Status (EFIAPI *Crc)(const void *, size_t, uint32_t *);
typedef Status (EFIAPI *SetVariable)(const uint16_t *, const Guid *, uint32_t, size_t, const void *);
typedef void (EFIAPI *Reset)(uint32_t, Status, size_t, const void *);
typedef Status (EFIAPI *Route)(void *, const uint16_t *, const uint16_t **);
typedef Status (EFIAPI *BlockToConfig)(void *, const uint16_t *, const void *, size_t,
                                         uint16_t **, const uint16_t **);
typedef Status (EFIAPI *Send)(void *, void **, size_t, const Guid *, uint16_t, const void *, size_t *);
typedef Status (EFIAPI *Export)(void *, void *, size_t *, void *);

static const Guid database_guid =
    {0xef9fc172,0xa1b2,0x4693,{0xb3,0x27,0x6d,0x32,0xfc,0x41,0x60,0x42}};
static const Guid *const volatile relocated_guid
    __attribute__((section(".reloc_anchor"))) = &database_guid;
static const Guid device_path_guid =
    {0x09576e91,0x6d3f,0x11d2,{0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static const Guid access_guid =
    {0x330d4706,0xf2a0,0x4e4f,{0xa3,0x69,0xb6,0x6f,0xa8,0xd5,0x43,0x85}};
static const Guid browser_guid =
    {0xb9d4c360,0xbcfb,0x4f9b,{0x92,0x98,0x53,0xc1,0x36,0x98,0x22,0x58}};
static const Guid routing_guid =
    {0x587e72d7,0xcc50,0x4f79,{0x82,0x09,0xca,0x29,0x1f,0xc1,0xa1,0x0f}};
static const Guid fake_var_guid =
    {0xb55da42b,0x8097,0x46eb,{0xa5,0xc6,0x02,0x66,0x45,0xed,0x50,0xa5}};
static const Guid expected_guid =
    {0xb04535e3,0x3004,0x4946,{0x9e,0xb7,0x14,0x94,0x28,0x98,0x30,0x53}};
static const uint8_t path[] = {
    1,4,20,0,2,0x75,0x99,0x3a,0x7a,0x64,0x82,0x4c,0x99,0x8e,0x52,0xef,0x94,0x86,0xa2,0x47,0x7f,0xff,4,0
};

typedef struct {
    void *runtime, *routing, *candidate;
    Send send;
    Export export;
    Route route;
    unsigned calls, explicit_exports, internal_exports, outside, extract, routing_calls, owner_route;
    unsigned open, close, retrieve, changing, changed, reset_request, variable, reset_service;
    int in_browser, probe_on_open;
} Trace;
static Trace *trace;

static void number(Console *c, uint64_t val)
{
    uint16_t buf[21];
    size_t i=20;
    buf[20]=0;
    do { buf[--i]=(uint16_t)('0'+val%10); val/=10; } while(val);
    c->output(c,buf+i);
}

static int guid_match(const Guid *a, const Guid *b)
{
    const uint8_t *left=(const uint8_t *)a, *right=(const uint8_t *)b;
    for (size_t i=0;i<sizeof(*a);++i)
        if (left[i]!=right[i])
            return 0;
    return 1;
}

static Status EFIAPI watch_send(void *self, void **handles, size_t count, const Guid *g,
                                uint16_t id, const void *screen, size_t *action)
{
    if (!trace || trace->calls++ || !handles || count!=1 || *handles!=trace->candidate ||
        !g || !guid_match(g,&expected_guid) || id!=0x7000 || screen || !action)
        return ERR(15);
    trace->in_browser=1;
    Status result=trace->send(self,handles,count,g,id,screen,action);
    trace->in_browser=0;
    return result;
}

static Status EFIAPI watch_export(void *self, void *h, size_t *n, void *buf)
{
    if (!trace)
        return ERR(15);
    if (trace->in_browser) {
        ++trace->internal_exports;
    } else if (++trace->explicit_exports != 1 || !h || h!=trace->candidate || !buf) {
        ++trace->outside;
        return ERR(15);
    }
    return trace->export(self,h,n,buf);
}

static Status EFIAPI deny_variable(const uint16_t *n,const Guid *g,uint32_t a,size_t z,const void *d)
{
    (void)n; (void)g; (void)a; (void)z; (void)d;
    if (trace) {
        ++trace->variable;
        if (!trace->in_browser)
            ++trace->outside;
    }
    return ERR(8);
}

static void EFIAPI deny_reset(uint32_t type,Status s,size_t z,const void *data)
{
    (void)type; (void)s; (void)z; (void)data;
    if (trace) {
        ++trace->reset_service;
        if (!trace->in_browser)
            ++trace->outside;
    }
}

static Status EFIAPI watch_route(void *self,const uint16_t *cfg,const uint16_t **progress)
{
    if (!trace)
        return ERR(8);
    if (!trace->in_browser) {
        ++trace->outside;
        return ERR(8);
    }
    ++trace->routing_calls;
    return trace->route(self,cfg,progress);
}

static Status EFIAPI extract(void *self,const uint16_t *request,const uint16_t **progress,uint16_t **result)
{
    (void)self;
    const uint8_t value=0;
    if (!trace || !trace->in_browser)
        return ERR(15);
    ++trace->extract;
    if (!request || !progress || !result)
        return ERR(2);
    return SLOT(BlockToConfig,trace->routing,0x18)(trace->routing,request,&value,1,result,progress);
}

static Status EFIAPI consume_without_write(void *self,const uint16_t *data,const uint16_t **progress)
{
    (void)self;
    if (!trace || !trace->in_browser || !data || !progress)
        return ERR(8);
    ++trace->owner_route;
    /* Acknowledge the synthetic save in the guest without committing storage. */
    while (*data)
        ++data;
    *progress=data;
    return 0;
}

static Status blocked_probe(void)
{
    const uint8_t data=1;
    Status denied=SLOT(SetVariable,trace->runtime,0x58)(
        (const uint16_t *)L"RavenViewerLabProbe",&fake_var_guid,7,1,&data);
    return denied==ERR(8) ? 0 : ERR(7);
}

static Status EFIAPI callback(void *self,size_t action,uint16_t question,uint8_t type,void *value,size_t *request)
{
    (void)self; (void)type; (void)value;
    if (!trace || !trace->in_browser || !request)
        return ERR(15);
    *request=0;
    switch (action) {
    case 0: ++trace->changing; break;
    case 1:
        ++trace->changed;
        if (question==3)
            *request=6;
        if (question==4) {
            if (blocked_probe())
                return ERR(7);
            *request=1;
            ++trace->reset_request;
        }
        break;
    case 2: ++trace->retrieve; break;
    case 3:
        ++trace->open;
        if (trace->probe_on_open)
            return blocked_probe();
        break;
    case 4: ++trace->close; break;
    default: return ERR(3);
    }
    return 0;
}

typedef struct {
    __typeof__(&extract) extract;
    Route route;
    __typeof__(&callback) callback;
} Access;

static Status run_case(void *parent,System *sys,void *db,void *browser,void *routing,
                       void *candidate,const uint16_t *name,Status expected_status,int probe_on_open)
{
    Console *out=sys->output;
    LINE(out,"OVMFVIEW: CASE ");
    out->output(out,name);
    LINE(out,"\r\n");
    void *child=NULL;
    Status status=SLOT(Load,sys->boot,0xc8)(0,parent,NULL,payload,sizeof(payload),&child);
    if (status || !child)
        return status ? status : ERR(7);

    Trace t={.runtime=sys->runtime,.routing=routing,.candidate=candidate,.probe_on_open=probe_on_open,
             .send=SLOT(Send,browser,0),.route=SLOT(Route,routing,0x10),.export=SLOT(Export,db,0x20)};
    SetVariable original_set=SLOT(SetVariable,sys->runtime,0x58);
    Reset original_reset=SLOT(Reset,sys->runtime,0x68);
    uint32_t *crc=(uint32_t *)((uint8_t *)sys->runtime+0x10);
    uint32_t saved_crc=*crc;
    trace=&t;
    SLOT(SetVariable,sys->runtime,0x58)=deny_variable;
    SLOT(Reset,sys->runtime,0x68)=deny_reset;
    SLOT(Send,browser,0)=watch_send;
    SLOT(Export,db,0x20)=watch_export;
    SLOT(Route,routing,0x10)=watch_route;
    *crc=0;
    status=SLOT(Crc,sys->boot,0x158)(sys->runtime,*(uint32_t *)((uint8_t *)sys->runtime+0x0c),crc);
    if (!status)
        status=SLOT(Start,sys->boot,0xd0)(child,NULL,NULL);
    SLOT(SetVariable,sys->runtime,0x58)=original_set;
    SLOT(Reset,sys->runtime,0x68)=original_reset;
    SLOT(Send,browser,0)=t.send;
    SLOT(Export,db,0x20)=t.export;
    SLOT(Route,routing,0x10)=t.route;
    *crc=saved_crc;
    trace=NULL;

    LINE(out,"OVMFVIEW: send/export/inner-export/outside/extract/route/owner/open/close/retrieve/changing/changed/reset-request/setvar/reset/status ");
    uint64_t counters[]={t.calls,t.explicit_exports,t.internal_exports,t.outside,t.extract,t.routing_calls,
        t.owner_route,t.open,t.close,t.retrieve,t.changing,t.changed,t.reset_request,t.variable,t.reset_service,status};
    for (size_t i=0;i<sizeof(counters)/sizeof(*counters);++i) {
        number(out,counters[i]);
        LINE(out," ");
    }
    LINE(out,"\r\n");
    return status==expected_status && t.outside==0 && t.reset_service==0 ? 0 : ERR(7);
}

static Status new_list(void *db,void *owner,const void *bytes,void **out)
{
    return SLOT(NewList,db,0)(db,bytes,owner,out);
}

Status EFIAPI efi_main(void *parent,System *sys)
{
    void *db=NULL,*browser=NULL,*routing=NULL,*owner=NULL,*first=NULL,*second=NULL;
    Locate locate=SLOT(Locate,sys->boot,0x140);
    Install install=SLOT(Install,sys->boot,0x80);
    Uninstall uninstall=SLOT(Uninstall,sys->boot,0x90);
    Access access={extract,consume_without_write,callback};
    Status status=locate(relocated_guid,NULL,&db);
    if (!status) status=locate(&browser_guid,NULL,&browser);
    if (!status) status=locate(&routing_guid,NULL,&routing);
    if (status || !db || !browser || !routing)
        return status ? status : ERR(7);
    Remove remove=SLOT(Remove,db,8);
    status=run_case(parent,sys,db,browser,routing,NULL,(const uint16_t *)L"no-publisher",ERR(14),0);
    if (!status) status=install(&owner,&device_path_guid,0,path);
    if (!status) status=install(&owner,&access_guid,0,&access);
    if (!status) status=new_list(db,owner,different_list,&first);
    if (!status) status=run_case(parent,sys,db,browser,routing,first,(const uint16_t *)L"wrong-guid",ERR(14),0);
    if (!status) status=new_list(db,owner,navigation_list,&second);
    if (!status) status=run_case(parent,sys,db,browser,routing,NULL,(const uint16_t *)L"ambiguous",ERR(33),0);
    if (first && !remove(db,first)) first=NULL;
    if (!status && first) status=ERR(7);
    if (!status) status=run_case(parent,sys,db,browser,routing,second,(const uint16_t *)L"navigate",0,0);
    if (!status) status=run_case(parent,sys,db,browser,routing,second,(const uint16_t *)L"open-hook",0,1);
    if (second && !remove(db,second)) second=NULL;
    if (!status && second) status=ERR(7);
    if (!status) status=new_list(db,owner,apply_list,&first);
    if (!status) status=run_case(parent,sys,db,browser,routing,first,(const uint16_t *)L"apply",0,0);
    if (first && !remove(db,first)) first=NULL;
    if (!status && first) status=ERR(7);
    if (!status) status=new_list(db,owner,reset_list,&second);
    if (!status) status=run_case(parent,sys,db,browser,routing,second,(const uint16_t *)L"reset",0,0);
    if (first && remove(db,first)) status=ERR(7);
    if (second && remove(db,second)) status=ERR(7);
    if (owner && uninstall(owner,&access_guid,&access)) status=ERR(7);
    if (owner && uninstall(owner,&device_path_guid,path)) status=ERR(7);
    if (!status)
        LINE(sys->output,"OVMFVIEW: DONE.\r\n");
    return status;
}
