/* Virtual only. Exercise the child against the stock OVMF HII database. */
#include <stddef.h>
#include <stdint.h>
#include "formset-payload.h"

#define EFIAPI __attribute__((ms_abi))
#define ERR(n) (UINT64_C(0x8000000000000000) | (n))
#define SLOT(type, table, offset) (*(type *)((uint8_t *)(table) + (offset)))
#define TEXT(c, s) ((c)->output((c), (const uint16_t *)L##s))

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
typedef Status (EFIAPI *Install)(void **, const Guid *, uint32_t, void *);
typedef Status (EFIAPI *Uninstall)(void *, const Guid *, void *);
typedef Status (EFIAPI *Load)(uint8_t, void *, void *, const void *, size_t, void **);
typedef Status (EFIAPI *Start)(void *, size_t *, uint16_t **);
typedef Status (EFIAPI *Unload)(void *);
typedef Status (EFIAPI *Crc32)(const void *, size_t, uint32_t *);
typedef Status (EFIAPI *SetVariable)(const uint16_t *, const Guid *, uint32_t, size_t, void *);
typedef Status (EFIAPI *SendForm)(void *, void **, size_t, const Guid *, uint16_t, void *, void *);
typedef Status (EFIAPI *Route)(void *, const uint16_t *, const uint16_t **);
typedef Status (EFIAPI *Export)(void *, void *, size_t *, void *);
typedef Status (EFIAPI *NewList)(void *, const void *, void *, void **);
typedef Status (EFIAPI *ChangeList)(void *, void *, const void *);
typedef Status (EFIAPI *Remove)(void *, void *);
typedef Status (EFIAPI *Notify)(uint8_t, const Guid *, const void *, void *, size_t);
typedef Status (EFIAPI *Register)(void *, uint8_t, const Guid *, Notify, size_t, void **);

static const Guid database_guid =
    {0xef9fc172, 0xa1b2, 0x4693, {0xb3, 0x27, 0x6d, 0x32, 0xfc, 0x41, 0x60, 0x42}};
static const Guid *const volatile relocated_database_guid
    __attribute__((section(".reloc_anchor"))) = &database_guid;
static const Guid path_guid =
    {0x09576e91, 0x6d3f, 0x11d2, {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static const Guid config_guid =
    {0x330d4706, 0xf2a0, 0x4e4f, {0xa3, 0x69, 0xb6, 0x6f, 0xa8, 0xd5, 0x43, 0x85}};
static const Guid browser_guid =
    {0xb9d4c360, 0xbcfb, 0x4f9b, {0x92, 0x98, 0x53, 0xc1, 0x36, 0x98, 0x22, 0x58}};
static const Guid routing_guid =
    {0x587e72d7, 0xcc50, 0x4f79, {0x82, 0x09, 0xca, 0x29, 0x1f, 0xc1, 0xa1, 0x0f}};

static const uint8_t owner_path[] = {
    1, 4, 20, 0, 0x02, 0x75, 0x99, 0x3a, 0x7a, 0x64, 0x82, 0x4c,
    0x99, 0x8e, 0x52, 0xef, 0x94, 0x86, 0xa2, 0x47, 0x7f, 0xff, 4, 0
};
static const uint8_t other_path[] = {
    1, 4, 20, 0, 0x03, 0x75, 0x99, 0x3a, 0x7a, 0x64, 0x82, 0x4c,
    0x99, 0x8e, 0x52, 0xef, 0x94, 0x86, 0xa2, 0x47, 0x7f, 0xff, 4, 0
};

static const uint8_t ifr[] = {
    0x0e, 0x97, 0xe3, 0x35, 0x45, 0xb0, 0x04, 0x30, 0x46, 0x49,
    0x9e, 0xb7, 0x14, 0x94, 0x28, 0x98, 0x30, 0x53, 0, 0, 0, 0, 0,
    0x01, 0x86, 1, 0, 0, 0,
    0x29, 2, 0x29, 2
};

static Status add_list(void *db, void *owner, uint8_t id, int expected, unsigned copies, void **handle)
{
    uint8_t list[20 + 4 + 2 * sizeof(ifr) + 4] = {0};
    size_t end = 24 + copies * sizeof(ifr);
    list[0] = id;
    list[15] = 0x9d; /* Synthetic package-list GUID, different from the FormSet GUID. */
    list[16] = (uint8_t)(end + 4);
    list[20] = (uint8_t)(end - 20);
    list[23] = 2;
    for (unsigned copy = 0; copy < copies; ++copy) {
        for (size_t j = 0; j < sizeof(ifr); ++j)
            list[24 + copy * sizeof(ifr) + j] = ifr[j];
        if (!expected)
            list[26 + copy * sizeof(ifr)] ^= 1;
    }
    list[end] = 4;
    list[end + 3] = 0xdf;
    return SLOT(NewList, db, 0)(db, list, owner, handle);
}

enum Reply { STOCK, KEEP_CAPACITY, BAD_OPCODE, SMALL_BUFFER };
typedef struct {
    void *expected, *db, *runtime;
    Export export;
    unsigned calls, notifications, unexpected, outside, inside;
    int exporting, exercise_indirect;
    enum Reply reply;
} Trace;
static Trace *trace;

static Status denied(void)
{
    if (trace) {
        if (trace->exporting) ++trace->inside;
        else ++trace->outside;
    }
    return ERR(15);
}

static Status EFIAPI block_variable(const uint16_t *n, const Guid *g, uint32_t a, size_t z, void *d)
{ (void)n; (void)g; (void)a; (void)z; (void)d; return denied(); }
static Status EFIAPI block_send(void *p, void **h, size_t n, const Guid *g, uint16_t f, void *s, void *a)
{ (void)p; (void)h; (void)n; (void)g; (void)f; (void)s; (void)a; return denied(); }
static Status EFIAPI block_route(void *p, const uint16_t *c, const uint16_t **n)
{ (void)p; (void)c; (void)n; return denied(); }
static Status EFIAPI block_extract(void *p, const uint16_t *q, const uint16_t **n, uint16_t **b)
{ (void)p; (void)q; (void)n; (void)b; return denied(); }
static Status EFIAPI block_callback(void *p, size_t a, uint16_t q, uint8_t t, void *v, void *r)
{ (void)p; (void)a; (void)q; (void)t; (void)v; (void)r; return denied(); }
static Status EFIAPI block_new(void *p, const void *b, void *o, void **h)
{ (void)p; (void)b; (void)o; (void)h; return denied(); }
static Status EFIAPI block_update(void *p, void *h, const void *b)
{ (void)p; (void)h; (void)b; return denied(); }
static Status EFIAPI block_remove(void *p, void *h)
{ (void)p; (void)h; return denied(); }
static Status EFIAPI block_register(void *p, uint8_t k, const Guid *g, Notify f, size_t t, void **h)
{ (void)p; (void)k; (void)g; (void)f; (void)t; (void)h; return denied(); }

static Status EFIAPI export_requested(void *db, void *handle, size_t *bytes, void *buffer)
{
    if (!trace)
        return ERR(15);
    ++trace->calls;
    if (trace->calls != 1 || trace->exporting || db != trace->db ||
        !handle || handle != trace->expected || !bytes || *bytes != 1024 * 1024 || !buffer) {
        ++trace->unexpected;
        return ERR(15);
    }
    if (trace->reply == SMALL_BUFFER) {
        ++*bytes;
        return ERR(5);
    }
    size_t capacity = *bytes;
    trace->exporting = 1;
    Status status = trace->export(db, handle, bytes, buffer);
    trace->exporting = 0;
    if (!status && trace->reply == KEEP_CAPACITY)
        *bytes = capacity;
    if (!status && trace->reply == BAD_OPCODE) {
        uint8_t *data = buffer;
        size_t limit = (size_t)data[16] | ((size_t)data[17] << 8) |
                       ((size_t)data[18] << 16) | ((size_t)data[19] << 24);
        for (size_t i = 20; limit <= capacity && i + 4 <= limit;) {
            size_t len = (size_t)data[i] | ((size_t)data[i + 1] << 8) | ((size_t)data[i + 2] << 16);
            if (len < 4 || len > limit - i)
                break;
            if (data[i + 3] == 2 && len >= 6) {
                data[i + 5] = 0x80;
                return 0;
            }
            i += len;
        }
        ++trace->unexpected;
        return ERR(7);
    }
    return status;
}

static Status EFIAPI note_export(uint8_t type, const Guid *guid, const void *package,
                                 void *handle, size_t reason)
{
    if (!trace || !trace->exporting)
        return 0;
    if (type != 2 || reason != 4 || guid || !package || handle != trace->expected) {
        ++trace->unexpected;
        return ERR(7);
    }
    ++trace->notifications;
    if (trace->exercise_indirect) {
        /* Both calls must be caught before any state change. */
        if (SLOT(SetVariable, trace->runtime, 0x58)(NULL, NULL, 0, 0, NULL) != ERR(15) ||
            SLOT(ChangeList, trace->db, 0x10)(trace->db, handle, NULL) != ERR(15))
            ++trace->unexpected;
    }
    return 0;
}

static void number(Console *console, uint64_t value)
{
    uint16_t text[21];
    size_t i = 20;
    text[20] = 0;
    do { text[--i] = (uint16_t)('0' + value % 10); value /= 10; } while (value);
    console->output(console, text + i);
}

typedef struct {
    __typeof__(&block_extract) extract;
    Route route;
    __typeof__(&block_callback) callback;
} Config;
typedef struct {
    const uint16_t *name;
    void *target;
    enum Reply reply;
    unsigned calls, notes, nested;
    Status child_status;
} Case;

#define GUARD(type, table, offset, replacement, name) \
    type name = SLOT(type, table, offset); SLOT(type, table, offset) = replacement

static Status run_case(void *parent, System *system, void *db, void *browser, void *routing, Case test)
{
    Console *console = system->output;
    TEXT(console, "FIXTURE: CASE ");
    console->output(console, test.name);
    TEXT(console, "\r\n");
    void *child = NULL;
    Status status = SLOT(Load, system->boot, 0xc8)(0, parent, NULL, payload, sizeof(payload), &child);
    if (status || !child)
        return status ? status : ERR(7);

    Trace local = {.expected = test.target, .db = db, .runtime = system->runtime,
                   .exercise_indirect = test.nested != 0, .reply = test.reply};
    trace = &local;
    GUARD(SetVariable, system->runtime, 0x58, block_variable, saved_var);
    GUARD(SendForm, browser, 0, block_send, saved_send);
    GUARD(Route, routing, 0x10, block_route, saved_route);
    GUARD(NewList, db, 0, block_new, saved_new);
    GUARD(Remove, db, 8, block_remove, saved_remove);
    GUARD(ChangeList, db, 0x10, block_update, saved_update);
    GUARD(Export, db, 0x20, export_requested, saved_export);
    GUARD(Register, db, 0x28, block_register, saved_register);
    GUARD(Remove, db, 0x30, block_remove, saved_unregister);
    local.export = saved_export;

    uint32_t *crc = (uint32_t *)((uint8_t *)system->runtime + 0x10);
    uint32_t saved_crc = *crc;
    uint32_t len = *(uint32_t *)((uint8_t *)system->runtime + 0x0c);
    *crc = 0;
    status = SLOT(Crc32, system->boot, 0x158)(system->runtime, len, crc);
    int started = 0;
    if (!status) {
        /* Calibrate one outside guard. Reset before the observed window. */
        if (SLOT(SetVariable, system->runtime, 0x58)(NULL, NULL, 0, 0, NULL) != ERR(15) ||
            local.outside != 1) {
            status = ERR(7);
        } else {
            local.outside = 0;
            started = 1;
            status = SLOT(Start, system->boot, 0xd0)(child, NULL, NULL);
        }
    }
    SLOT(Remove, db, 0x30) = saved_unregister;
    SLOT(Register, db, 0x28) = saved_register;
    SLOT(Export, db, 0x20) = saved_export;
    SLOT(ChangeList, db, 0x10) = saved_update;
    SLOT(Remove, db, 8) = saved_remove;
    SLOT(NewList, db, 0) = saved_new;
    SLOT(Route, routing, 0x10) = saved_route;
    SLOT(SendForm, browser, 0) = saved_send;
    SLOT(SetVariable, system->runtime, 0x58) = saved_var;
    *crc = saved_crc;
    trace = NULL;
    if (!started)
        SLOT(Unload, system->boot, 0xe0)(child);

    TEXT(console, "FIXTURE: calls/notifications/forbidden-outside/forbidden-nested/unexpected/status ");
    const uint64_t numbers[] = {local.calls, local.notifications, local.outside,
                                 local.inside, local.unexpected, status};
    for (size_t i = 0; i < sizeof(numbers) / sizeof(numbers[0]); ++i) {
        number(console, numbers[i]);
        TEXT(console, " ");
    }
    TEXT(console, "\r\n");
    return local.calls == test.calls && local.notifications == test.notes &&
           !local.outside && local.inside == test.nested && !local.unexpected &&
           status == test.child_status ? 0 : ERR(7);
}

#define CASE(n, target, mode, calls, notes, nested, status) \
    (Case){(const uint16_t *)L##n, target, mode, calls, notes, nested, status}

Status EFIAPI efi_main(void *parent, System *system)
{
    void *db = NULL, *browser = NULL, *routing = NULL, *notify = NULL;
    void *matching = NULL, *unrelated = NULL, *background = NULL, *candidate = NULL, *other = NULL;
    Locate locate = SLOT(Locate, system->boot, 0x140);
    Install install = SLOT(Install, system->boot, 0x80);
    Uninstall uninstall = SLOT(Uninstall, system->boot, 0x90);
    Config config = {block_extract, block_route, block_callback};

    Status status = locate(relocated_database_guid, NULL, &db);
    if (!status) status = locate(&browser_guid, NULL, &browser);
    if (!status) status = locate(&routing_guid, NULL, &routing);
    if (status || !db || !browser || !routing)
        return status ? status : ERR(7);
    Remove remove = SLOT(Remove, db, 8);

    status = SLOT(Register, db, 0x28)(db, 2, NULL, note_export, 4, &notify);
    if (!status) status = run_case(parent, system, db, browser, routing, CASE("baseline", NULL, STOCK, 0, 0, 0, 0));
    if (!status) status = install(&unrelated, &path_guid, 0, (void *)other_path);
    if (!status) status = add_list(db, unrelated, 1, 0, 1, &background);
    if (!status) status = install(&matching, &path_guid, 0, (void *)owner_path);
    if (!status) status = install(&matching, &config_guid, 0, &config);
    if (!status) status = add_list(db, matching, 2, 1, 1, &candidate);
    if (!status) status = run_case(parent, system, db, browser, routing, CASE("stock-target", candidate, STOCK, 1, 1, 0, 0));
    if (!status) status = run_case(parent, system, db, browser, routing, CASE("unchanged-capacity", candidate, KEEP_CAPACITY, 1, 1, 0, 0));
    if (!status) status = run_case(parent, system, db, browser, routing, CASE("indirect-denied", candidate, STOCK, 1, 1, 2, 0));
    if (!status) status = run_case(parent, system, db, browser, routing, CASE("invalid-opcode", candidate, BAD_OPCODE, 1, 1, 0, ERR(33)));
    if (!status) status = run_case(parent, system, db, browser, routing, CASE("larger-than-cap", candidate, SMALL_BUFFER, 1, 0, 0, ERR(5)));
    if (!status) status = add_list(db, matching, 3, 0, 1, &other);
    if (!status) status = run_case(parent, system, db, browser, routing, CASE("ambiguous-publisher", NULL, STOCK, 0, 0, 0, ERR(33)));
    if (candidate && !remove(db, candidate)) candidate = NULL;
    if (!status && candidate) status = ERR(7);
    if (!status) status = run_case(parent, system, db, browser, routing, CASE("wrong-guid", other, STOCK, 1, 1, 0, 0));
    if (other && !remove(db, other)) other = NULL;
    if (!status && other) status = ERR(7);
    if (!status) status = add_list(db, matching, 4, 1, 2, &candidate);
    if (!status) status = run_case(parent, system, db, browser, routing, CASE("duplicate-guid", candidate, STOCK, 1, 1, 0, ERR(33)));

    if (candidate && remove(db, candidate)) status = ERR(7);
    if (other && remove(db, other)) status = ERR(7);
    if (background && remove(db, background)) status = ERR(7);
    if (matching && uninstall(matching, &config_guid, &config)) status = ERR(7);
    if (matching && uninstall(matching, &path_guid, (void *)owner_path)) status = ERR(7);
    if (unrelated && uninstall(unrelated, &path_guid, (void *)other_path)) status = ERR(7);
    if (notify && SLOT(Remove, db, 0x30)(db, notify)) status = ERR(7);
    if (!status) TEXT(system->output, "FIXTURE: DONE; controls restored and lists removed.\r\n");
    return status;
}
