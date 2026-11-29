/* Exercises CBS-LIST within OVMF. Changes are confined to guest RAM. */
#include <stddef.h>
#include <stdint.h>
#include "payload.h"

#define EFIAPI __attribute__((ms_abi))
#define EFI_ERROR(code) (UINT64_C(0x8000000000000000) | (code))
typedef uint64_t Status;
typedef struct { uint32_t a; uint16_t b, c; uint8_t d[8]; } Guid;
typedef struct Console Console;
struct Console {
    void *reset;
    Status (EFIAPI *output)(Console *, const uint16_t *);
};
typedef struct {
    uint8_t before_vendor[0x18];
    const uint16_t *vendor;
    uint32_t revision;
    uint8_t before_output[0x1c];
    Console *output;
    uint8_t before_runtime[0x10];
    void *runtime;
    void *boot;
} System;
_Static_assert(offsetof(System, output) == 0x40, "ConOut");
_Static_assert(offsetof(System, runtime) == 0x58, "RuntimeServices");
_Static_assert(offsetof(System, boot) == 0x60, "BootServices");

typedef Status (EFIAPI *Locate)(const Guid *, void *, void **);
typedef Status (EFIAPI *Install)(void **, const Guid *, uint32_t, void *);
typedef Status (EFIAPI *Uninstall)(void *, const Guid *, void *);
typedef Status (EFIAPI *Load)(uint8_t, void *, void *, const void *, size_t, void **);
typedef Status (EFIAPI *Start)(void *, size_t *, uint16_t **);
typedef Status (EFIAPI *NewList)(void *, const void *, void *, void **);
typedef Status (EFIAPI *RemoveList)(void *, void *);
typedef Status (EFIAPI *SetVariable)(const uint16_t *, const Guid *, uint32_t, size_t, void *);
typedef Status (EFIAPI *ExportList)(void *, void *, size_t *, void *);
typedef Status (EFIAPI *SendForm)(void *, void **, size_t, const Guid *, uint16_t, void *, void *);
typedef Status (EFIAPI *RouteConfig)(void *, const uint16_t *, const uint16_t **);
typedef Status (EFIAPI *Crc32)(const void *, size_t, uint32_t *);

#define METHOD(type, table, offset) (*(type *)((uint8_t *)(table) + (offset)))
#define LINE(console, text) ((console)->output((console), (const uint16_t *)L##text))

static const Guid database_guid =
    {0xef9fc172, 0xa1b2, 0x4693, {0xb3, 0x27, 0x6d, 0x32, 0xfc, 0x41, 0x60, 0x42}};
static const Guid *const volatile relocated_database_guid
    __attribute__((section(".reloc_anchor"))) = &database_guid;
static const Guid device_path_guid =
    {0x09576e91, 0x6d3f, 0x11d2, {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static const Guid config_guid =
    {0x330d4706, 0xf2a0, 0x4e4f, {0xa3, 0x69, 0xb6, 0x6f, 0xa8, 0xd5, 0x43, 0x85}};
static const Guid browser_guid =
    {0xb9d4c360, 0xbcfb, 0x4f9b, {0x92, 0x98, 0x53, 0xc1, 0x36, 0x98, 0x22, 0x58}};
static const Guid routing_guid =
    {0x587e72d7, 0xcc50, 0x4f79, {0x82, 0x09, 0xca, 0x29, 0x1f, 0xc1, 0xa1, 0x0f}};

static const uint8_t owner_path[] = {
    0x01, 0x04, 0x14, 0x00, 0x02, 0x75, 0x99, 0x3a, 0x7a, 0x64, 0x82, 0x4c,
    0x99, 0x8e, 0x52, 0xef, 0x94, 0x86, 0xa2, 0x47, 0x7f, 0xff, 0x04, 0x00
};
static const uint8_t other_path[] = {
    0x01, 0x04, 0x14, 0x00, 0x03, 0x75, 0x99, 0x3a, 0x7a, 0x64, 0x82, 0x4c,
    0x99, 0x8e, 0x52, 0xef, 0x94, 0x86, 0xa2, 0x47, 0x7f, 0xff, 0x04, 0x00
};
/* List header, Forms package (FormSet, Form, End, End), end package. */
static const uint8_t package_template[] = {
    0x60, 0x71, 0x4c, 0x05, 0xfd, 0x08, 0xf7, 0x4b, 0xa4, 0x89, 0x9a, 0xfe, 0x42, 0xdc, 0xb1, 0x90,
    61, 0, 0, 0,
    37, 0, 0, 2,
    0x0e, 0x97, 0xe3, 0x35, 0x45, 0xb0, 0x04, 0x30, 0x46, 0x49,
    0x9e, 0xb7, 0x14, 0x94, 0x28, 0x98, 0x30, 0x53, 0, 0, 0, 0, 0,
    0x01, 0x86, 0x01, 0, 0, 0,
    0x29, 0x02, 0x29, 0x02,
    0x04, 0, 0, 0xdf
};
_Static_assert(sizeof(package_template) == 61, "package size");

/* Guard counters are on the application stack so the EFI image has only one relocation. */
enum Counter { VARIABLE, ROUTING, ROUTE, BROWSER, EXPORT, EXTRACT, CALLBACK, COUNTERS };
static unsigned *guard;

static Status rejected(enum Counter counter)
{
    if (guard) ++guard[counter];
    return EFI_ERROR(15);
}

static Status EFIAPI deny_variable(const uint16_t *n, const Guid *g, uint32_t a, size_t z, void *d)
{ (void)n; (void)g; (void)a; (void)z; (void)d; return rejected(VARIABLE); }
static Status EFIAPI deny_route(void *self, const uint16_t *c, const uint16_t **p)
{ (void)self; (void)c; (void)p; return rejected(ROUTE); }
static Status EFIAPI deny_routing(void *self, const uint16_t *c, const uint16_t **p)
{ (void)self; (void)c; (void)p; return rejected(ROUTING); }
static Status EFIAPI deny_browser(void *self, void **h, size_t n, const Guid *g, uint16_t f, void *s, void *a)
{ (void)self; (void)h; (void)n; (void)g; (void)f; (void)s; (void)a; return rejected(BROWSER); }
static Status EFIAPI deny_export(void *self, void *h, size_t *n, void *b)
{ (void)self; (void)h; (void)n; (void)b; return rejected(EXPORT); }
static Status EFIAPI deny_extract(void *self, const uint16_t *r, const uint16_t **p, uint16_t **b)
{ (void)self; (void)r; (void)p; (void)b; return rejected(EXTRACT); }
static Status EFIAPI deny_callback(void *self, size_t a, uint16_t q, uint8_t t, void *v, void *r)
{ (void)self; (void)a; (void)q; (void)t; (void)v; (void)r; return rejected(CALLBACK); }
typedef struct {
    __typeof__(&deny_extract) extract;
    __typeof__(&deny_route) route;
    __typeof__(&deny_callback) callback;
} Config;

static void print_number(Console *console, uint64_t number)
{
    uint16_t text[21];
    size_t i = 20;
    text[20] = 0;
    do { text[--i] = (uint16_t)('0' + number % 10); number /= 10; } while (number);
    console->output(console, text + i);
}

static Status run_child(void *parent, System *system, void *database)
{
    void *child = NULL, *browser = NULL, *routing = NULL;
    Locate locate = METHOD(Locate, system->boot, 0x140);
    if (locate(&browser_guid, NULL, &browser) || !browser ||
        locate(&routing_guid, NULL, &routing) || !routing) {
        LINE(system->output, "FIXTURE: unable to arm all guards\r\n");
        return EFI_ERROR(14);
    }
    Status status = METHOD(Load, system->boot, 0xc8)(0, parent, NULL, payload, sizeof(payload), &child);
    if (status) { LINE(system->output, "FIXTURE: LoadImage failed\r\n"); return status; }

    unsigned counters[COUNTERS] = {0};
    guard = counters;
    SetVariable saved_variable = METHOD(SetVariable, system->runtime, 0x58);
    ExportList saved_export = METHOD(ExportList, database, 0x20);
    SendForm saved_browser = METHOD(SendForm, browser, 0);
    RouteConfig saved_routing = METHOD(RouteConfig, routing, 0x10);
    uint32_t *runtime_crc = (uint32_t *)((uint8_t *)system->runtime + 0x10);
    uint32_t saved_crc = *runtime_crc;
    uint32_t table_size = *(uint32_t *)((uint8_t *)system->runtime + 0x0c);

    METHOD(SetVariable, system->runtime, 0x58) = deny_variable;
    METHOD(ExportList, database, 0x20) = deny_export;
    METHOD(SendForm, browser, 0) = deny_browser;
    METHOD(RouteConfig, routing, 0x10) = deny_routing;
    *runtime_crc = 0;
    status = METHOD(Crc32, system->boot, 0x158)(system->runtime, table_size, runtime_crc);
    if (!status) {
        int controls_ok = 1;
        controls_ok &= METHOD(SetVariable, system->runtime, 0x58)(NULL, NULL, 0, 0, NULL) == EFI_ERROR(15);
        controls_ok &= METHOD(ExportList, database, 0x20)(database, NULL, NULL, NULL) == EFI_ERROR(15);
        controls_ok &= METHOD(SendForm, browser, 0)(browser, NULL, 0, NULL, 0, NULL, NULL) == EFI_ERROR(15);
        controls_ok &= METHOD(RouteConfig, routing, 0x10)(routing, NULL, NULL) == EFI_ERROR(15);
        for (unsigned i = 0; i < COUNTERS; ++i) {
            unsigned expected = (i == VARIABLE || i == ROUTING || i == BROWSER || i == EXPORT);
            controls_ok &= (counters[i] == expected);
            counters[i] = 0;
        }
        if (controls_ok) {
            LINE(system->output, "FIXTURE: four guard slots calibrated (synthetic calls only)\r\n");
            status = METHOD(Start, system->boot, 0xd0)(child, NULL, NULL);
        } else {
            LINE(system->output, "FIXTURE: guard calibration failed\r\n");
            status = EFI_ERROR(7);
        }
    }

    METHOD(RouteConfig, routing, 0x10) = saved_routing;
    METHOD(SendForm, browser, 0) = saved_browser;
    METHOD(ExportList, database, 0x20) = saved_export;
    METHOD(SetVariable, system->runtime, 0x58) = saved_variable;
    *runtime_crc = saved_crc;
    guard = NULL;
    LINE(system->output, "FIXTURE: StartImage returned status=");
    print_number(system->output, status);
    LINE(system->output, "\r\nFIXTURE: SetVariable/RouteConfigRouting/RouteConfigOwner/SendForm/ExportPackageLists/ExtractConfig/Callback counts ");
    unsigned total = 0;
    for (unsigned i = 0; i < COUNTERS; ++i) {
        print_number(system->output, counters[i]);
        LINE(system->output, " ");
        total += counters[i];
    }
    LINE(system->output, "\r\n");
    return total ? EFI_ERROR(15) : status;
}

static Status new_list(void *database, void *owner, uint8_t n, void **handle)
{
    uint8_t package[sizeof(package_template)];
    for (size_t i = 0; i < sizeof(package); ++i) package[i] = package_template[i];
    package[0] += n;
    if (n) package[26] ^= n; /* Distinguish unrelated FormSets. */
    return METHOD(NewList, database, 0)(database, package, owner, handle);
}

Status EFIAPI efi_main(void *image, System *system)
{
    Console *console = system->output;
    LINE(console, "FIXTURE: entered via firmware. Vendor: ");
    console->output(console, system->vendor);
    LINE(console, "\r\n");
    void *database = NULL;
    Status status = METHOD(Locate, system->boot, 0x140)(relocated_database_guid, NULL, &database);
    if (status) { LINE(console, "FIXTURE: HII database unavailable\r\n"); return status; }
    LINE(console, "FIXTURE: BASELINE START\r\n");
    status = run_child(image, system, database);
    if (status) return status;

    void *matching = NULL, *unrelated = NULL, *forms[3] = {NULL, NULL, NULL};
    Config config = {deny_extract, deny_route, deny_callback};
    Install install = METHOD(Install, system->boot, 0x80);
    Uninstall uninstall = METHOD(Uninstall, system->boot, 0x90);
    status = install(&matching, &device_path_guid, 0, (void *)owner_path);
    if (!status) status = install(&matching, &config_guid, 0, &config);
    if (!status) status = install(&unrelated, &device_path_guid, 0, (void *)other_path);
    if (!status) status = new_list(database, matching, 0, &forms[0]);
    if (!status) status = new_list(database, unrelated, 1, &forms[1]);
    if (!status) status = new_list(database, NULL, 2, &forms[2]);
    if (!status) {
        LINE(console, "FIXTURE: POSITIVE START; 3 registered lists (CBS, unrelated, ownerless)\r\n");
        status = run_child(image, system, database);
    } else {
        LINE(console, "FIXTURE: fixture setup failed with status ");
        print_number(console, status);
        LINE(console, "\r\n");
    }
    for (unsigned i = 0; i < 3; ++i)
        if (forms[i]) METHOD(RemoveList, database, 8)(database, forms[i]);
    if (matching) {
        uninstall(matching, &config_guid, &config);
        uninstall(matching, &device_path_guid, (void *)owner_path);
    }
    if (unrelated) uninstall(unrelated, &device_path_guid, (void *)other_path);
    if (!status) LINE(console, "FIXTURE: DONE; controls restored and lists removed\r\n");
    return status;
}
