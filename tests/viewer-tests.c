#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/hii-viewer/cbs-viewer.c"

enum Case {
    ABSENT, MULTIPLE, OWNER_NULL, PATH_NULL, DATABASE_MISSING, DATABASE_NULL,
    LIST_ERROR, BROWSER_MISSING, BROWSER_NULL, SEND_NULL, EXPORT_NULL,
    EXPORT_GROWS, BAD_IFR, WRONG_GUID, TWO_FORMSETS, OPEN, RESET, UNREPORTED, BROWSER_ERROR
};
static enum Case test;
static Database db;
static FormBrowser browser;
static int expected_owner, other_owner;
static unsigned exports, sends, allocations;
static void *export_memory;
static uint16_t transcript[4096];
static size_t used;
static const uint8_t expected_path[] = {
    1,4,20,0,2,0x75,0x99,0x3a,0x7a,0x64,0x82,0x4c,0x99,0x8e,0x52,0xef,0x94,0x86,0xa2,0x47,0x7f,0xff,4,0
};
static const uint8_t unrelated_path[] = {0x7f,0xff,4,0};

static Status EFIAPI print(Console *console, const uint16_t *value)
{
    assert(console && value);
    while (*value) {
        assert(used + 1 < sizeof(transcript) / sizeof(*transcript));
        transcript[used++] = *value++;
    }
    transcript[used] = 0;
    return 0;
}

static int has_text(const char *needle)
{
    for (size_t i = 0; i < used; ++i) {
        size_t j = 0;
        while (needle[j] && i + j < used && transcript[i + j] == (uint8_t)needle[j])
            ++j;
        if (!needle[j])
            return 1;
    }
    return 0;
}

static Status EFIAPI allocate(uint32_t kind, size_t bytes, void **out)
{
    assert(kind == LOADER_DATA);
    ++allocations;
    *out = malloc(bytes);
    assert(*out);
    if (bytes == EXPORT_CAPACITY)
        export_memory = *out;
    return 0;
}

static Status EFIAPI release(void *p)
{
    assert(allocations && p);
    if (p == export_memory) {
        const uint8_t *data = p;
        for (size_t i = 0; i < EXPORT_CAPACITY; ++i)
            assert(data[i] == 0);
        export_memory = NULL;
    }
    --allocations;
    free(p);
    return 0;
}

static Status EFIAPI locate(const Guid *g, void *registration, void **out)
{
    assert(!registration);
    if (g == &database_guid) {
        if (test == DATABASE_MISSING)
            return EFI_NOT_FOUND;
        if (test != DATABASE_NULL)
            *out = &db;
    } else {
        assert(g == &browser_guid);
        if (test == BROWSER_MISSING)
            return EFI_NOT_FOUND;
        if (test != BROWSER_NULL)
            *out = &browser;
    }
    return 0;
}

static Status EFIAPI list(Database *self, uint8_t type, const Guid *g, size_t *size, HiiHandle *out)
{
    assert(self == &db && type == FORMS_PACKAGE && !g);
    if (test == ABSENT || test == LIST_ERROR)
        return test == ABSENT ? EFI_NOT_FOUND : EFI_DEVICE_ERROR;
    if (!out) {
        assert(!*size);
        *size = 2 * sizeof(HiiHandle);
        return EFI_BUFFER_TOO_SMALL;
    }
    assert(*size == 2 * sizeof(HiiHandle));
    out[0] = &other_owner;
    out[1] = &expected_owner;
    return 0;
}

static Status EFIAPI owner(Database *self, HiiHandle handle, Handle *result)
{
    assert(self == &db);
    if (test != OWNER_NULL || handle == &expected_owner)
        *result = handle;
    return 0;
}

static Status EFIAPI protocol(Handle handle, const Guid *g, void **result)
{
    int candidate = handle == &expected_owner || test == MULTIPLE;
    if (g == &path_guid) {
        if (test != PATH_NULL || handle == &expected_owner)
            *result = (void *)(candidate ? expected_path : unrelated_path);
    } else {
        assert(g == &config_guid && candidate);
        *result = handle;
    }
    return 0;
}

static Status EFIAPI export(Database *self, HiiHandle target, size_t *size, void *out)
{
    assert(self == &db && target == &expected_owner && out == export_memory);
    assert(++exports == 1 && *size == EXPORT_CAPACITY);
    if (test == EXPORT_GROWS) {
        ++*size;
        return EFI_BUFFER_TOO_SMALL;
    }
    uint8_t *data = out;
    unsigned copies = test == TWO_FORMSETS ? 2 : 1;
    size_t opcodes = copies * 25;
    size_t length = 28 + opcodes;
    memset(data, 0, length);
    data[16] = (uint8_t)length;
    data[20] = (uint8_t)(opcodes + 4);
    data[23] = FORMS_PACKAGE;
    for (unsigned i = 0; i < copies; ++i) {
        uint8_t *form = data + 24 + i * 25;
        form[0] = IFR_FORM_SET;
        form[1] = test == BAD_IFR ? 0x80 : 0x97;
        memcpy(form + 2, expected_ifr_guid, 16);
        form[2] ^= test == WRONG_GUID;
        form[23] = IFR_END;
        form[24] = 2;
    }
    data[length - 4] = 4;
    data[length - 1] = END_PACKAGE;
    *size = length;
    return 0;
}

static Status EFIAPI send(FormBrowser *self, HiiHandle *handles, size_t count, const Guid *guid,
                         uint16_t form, const void *dimensions, size_t *action)
{
    assert(self == &browser && handles && handles[0] == &expected_owner && count == 1);
    assert(memcmp(guid, expected_ifr_guid, 16) == 0);
    assert(form == 0x7000 && !dimensions && *action == SIZE_MAX && exports == 1 && allocations == 0);
    ++sends;
    if (test != UNREPORTED)
        *action = test == RESET ? 1 : 0;
    return test == BROWSER_ERROR ? EFI_DEVICE_ERROR : 0;
}

static Status EFIAPI stall(size_t ticks)
{
    assert(ticks == 2000000);
    return 0;
}

int main(void)
{
    const struct { enum Case kind; Status status; unsigned export_calls, send_calls; } cases[] = {
        {ABSENT, EFI_NOT_FOUND, 0, 0}, {MULTIPLE, EFI_COMPROMISED_DATA, 0, 0},
        {OWNER_NULL, EFI_COMPROMISED_DATA, 0, 0}, {PATH_NULL, EFI_COMPROMISED_DATA, 0, 0},
        {DATABASE_MISSING, EFI_NOT_FOUND, 0, 0}, {DATABASE_NULL, EFI_DEVICE_ERROR, 0, 0},
        {LIST_ERROR, EFI_DEVICE_ERROR, 0, 0}, {BROWSER_MISSING, EFI_NOT_FOUND, 0, 0},
        {BROWSER_NULL, EFI_DEVICE_ERROR, 0, 0}, {SEND_NULL, EFI_UNSUPPORTED, 0, 0},
        {EXPORT_NULL, EFI_UNSUPPORTED, 0, 0}, {EXPORT_GROWS, EFI_BUFFER_TOO_SMALL, 1, 0},
        {BAD_IFR, EFI_COMPROMISED_DATA, 1, 0}, {WRONG_GUID, EFI_NOT_FOUND, 1, 0},
        {TWO_FORMSETS, EFI_COMPROMISED_DATA, 1, 0}, {OPEN, 0, 1, 1}, {RESET, 0, 1, 1},
        {UNREPORTED, 0, 1, 1}, {BROWSER_ERROR, EFI_DEVICE_ERROR, 1, 1}
    };
    Console output = {.output = print};
    Boot boot = {.allocate_pool = allocate, .free_pool = release, .handle_protocol = protocol,
                 .stall = stall, .locate_protocol = locate};
    System system = {.output = &output, .boot = &boot};
    assert(efi_main(NULL, NULL) == EFI_DEVICE_ERROR);
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        test = cases[i].kind;
        used = exports = sends = 0;
        db = (Database){.list = list, .export = test == EXPORT_NULL ? NULL : export, .owner = owner};
        browser = (FormBrowser){.send_form = test == SEND_NULL ? NULL : send};
        assert(efi_main(NULL, &system) == cases[i].status);
        assert(exports == cases[i].export_calls && sends == cases[i].send_calls && !allocations && !export_memory);
        assert(has_text("VIEWER: Returning to caller."));
        if (test == RESET)
            assert(has_text("ActionRequest 1") && has_text("Reset requested"));
        if (test == UNREPORTED)
            assert(has_text("ActionRequest unreported"));
        if (test == BROWSER_ERROR)
            assert(has_text("SendForm status 0x8000000000000007"));
    }
    printf("PASS: %zu viewer scenarios (guarded selection, one SendForm at most, ActionRequest and return).\n",
           sizeof(cases) / sizeof(cases[0]));
}
