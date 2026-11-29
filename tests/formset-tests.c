#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/hii-formset/cbs-formset.c"

static const uint8_t formset[] = {
    0x0e, 0x97, 0xe3, 0x35, 0x45, 0xb0, 0x04, 0x30, 0x46, 0x49,
    0x9e, 0xb7, 0x14, 0x94, 0x28, 0x98, 0x30, 0x53, 0, 0, 0, 0, 0,
    0x29, 2
};

static size_t make_list(uint8_t *data, unsigned copies)
{
    size_t forms = PACKAGE_HEADER + copies * sizeof(formset);
    size_t total = PACKAGE_LIST_HEADER + forms + PACKAGE_HEADER;
    memset(data, 0, total);
    data[16] = (uint8_t)total;
    data[20] = (uint8_t)forms;
    data[23] = FORMS_PACKAGE;
    for (unsigned i = 0; i < copies; ++i)
        memcpy(data + 24 + i * sizeof(formset), formset, sizeof(formset));
    data[total - 4] = PACKAGE_HEADER;
    data[total - 1] = END_PACKAGE;
    return total;
}

static void test_parser(void)
{
    uint8_t data[128];
    IfrCount count;
    size_t length = make_list(data, 1);
    assert(inspect_export(data, length, length, &count));
    assert(count.forms_packages == 1 && count.formsets == 1 && count.expected == 1);

    data[26] ^= 1;
    assert(inspect_export(data, length, length, &count) && count.expected == 0);
    length = make_list(data, 2);
    assert(inspect_export(data, length, length, &count) && count.formsets == 2 && count.expected == 2);
    data[26] ^= 1;
    assert(inspect_export(data, length, length, &count) && count.formsets == 2 && count.expected == 1);

    length = make_list(data, 1);
    for (size_t i = 0; i < length; ++i) {
        uint8_t *truncated = malloc(i ? i : 1);
        assert(truncated);
        memcpy(truncated, data, i);
        assert(!inspect_export(truncated, i, i, &count));
        free(truncated);
    }
    assert(!inspect_export(NULL, length, length, &count));
    assert(!inspect_export(data, length, length - 1, &count));
    memset(data + length, UNUSED_BYTE, sizeof(data) - length);
    assert(inspect_export(data, sizeof(data), sizeof(data), &count) && count.expected == 1);
    assert(!inspect_export(data, length + 1, sizeof(data), &count));
    data[length] = 0;
    assert(!inspect_export(data, sizeof(data), sizeof(data), &count));
    assert(!inspect_export(data, length, sizeof(data), &count));

    const struct { size_t offset; uint8_t value; } mutations[] = {
        {16, 0}, {16, 255}, {20, 0}, {20, 3}, {22, 255}, {23, 4}, {25, 0},
        {25, 1}, {25, 0x80}, {25, 0x81}, {25, 0xff}, {25, 0x83}, {25, 23},
        {46, 3}, {46, 0x80}, {47, 0x0e}, {48, 0x82}, {48, 3}, {49, 3}, {52, 2}
    };
    for (size_t i = 0; i < sizeof(mutations) / sizeof(mutations[0]); ++i) {
        length = make_list(data, 1);
        data[mutations[i].offset] = mutations[i].value;
        assert(!inspect_export(data, length, length, &count));
    }
    /* Actual allocation ends immediately after the opcode header. */
    uint8_t short_ifr[] = {IFR_FORM_SET, 0xff};
    count = (IfrCount){0};
    assert(!scan_ifr(short_ifr, sizeof(short_ifr), &count));
    for (unsigned opcode_length = 0; opcode_length <= 255; ++opcode_length) {
        short_ifr[1] = (uint8_t)opcode_length;
        count = (IfrCount){0};
        assert(!scan_ifr(short_ifr, sizeof(short_ifr), &count));
    }

    /* One class GUID and a balanced FormSet scope. */
    length = make_list(data, 1);
    memmove(data + 63, data + 47, length - 47);
    memset(data + 47, 0, 16);
    data[25] = 0x80u | 39u;
    data[46] = 1;
    data[20] += 16;
    data[16] += 16;
    assert(inspect_export(data, length + 16, length + 16, &count) && count.expected == 1);
}

enum Scenario {
    ABSENT, MATCH, WRONG_GUID, DUPLICATE_GUID, TWO_CANDIDATES, OWNER_ERROR, NULL_OWNER,
    NULL_PATH, CONFIG_NULL, CONFIG_UNSUPPORTED, FIRST_LIST_SIZE, LIST_GROWS, LIST_ZERO,
    NULL_HANDLE, EXPORT_TOO_SMALL, EXPORT_OVERSIZE, EXPORT_TRUNCATED, EXPORT_STALE_TAIL,
    EXPORT_CAPACITY_OK, MALFORMED_EXPORT, ALLOCATE_NULL_LIST, ALLOCATE_NULL_EXPORT, FREE_ERROR,
    DATABASE_NULL, MISSING_EXPORT
};

static enum Scenario scenario;
static uint8_t matching_path[] = {
    1, 4, 20, 0, 0x02, 0x75, 0x99, 0x3a, 0x7a, 0x64, 0x82, 0x4c,
    0x99, 0x8e, 0x52, 0xef, 0x94, 0x86, 0xa2, 0x47, 0x7f, 0xff, 4, 0
};
static uint8_t other_path[] = {0x7f, 0xff, 4, 0};
static int mock_handles[3];
static unsigned exports, allocations, releases, outstanding, stalls;
static void *export_buffer;
static Database database;

static Status EFIAPI mock_output(Console *console, const uint16_t *text)
{
    assert(console && text);
    return 0;
}

static Status EFIAPI mock_allocate(uint32_t type, size_t length, void **allocation)
{
    assert(type == LOADER_DATA);
    ++allocations;
    if ((scenario == ALLOCATE_NULL_LIST && allocations == 1) ||
        (scenario == ALLOCATE_NULL_EXPORT && allocations == 2))
        return 0;
    *allocation = malloc(length);
    assert(*allocation);
    ++outstanding;
    if (length == EXPORT_CAPACITY)
        export_buffer = *allocation;
    return 0;
}

static Status EFIAPI mock_free(void *memory)
{
    assert(memory && outstanding);
    if (memory == export_buffer) {
        const uint8_t *bytes = memory;
        for (size_t i = 0; i < EXPORT_CAPACITY; ++i)
            assert(bytes[i] == 0);
        export_buffer = NULL;
    }
    free(memory);
    --outstanding;
    ++releases;
    return scenario == FREE_ERROR ? EFI_DEVICE_ERROR : 0;
}

static Status EFIAPI mock_stall(size_t wait)
{
    assert(wait == 2000000);
    ++stalls;
    return 0;
}

static Status EFIAPI mock_locate(const Guid *guid, void *registration, void **interface)
{
    assert(guid == &database_guid && !registration);
    if (scenario != DATABASE_NULL)
        *interface = &database;
    return 0;
}

static Status EFIAPI mock_list(Database *db, uint8_t type, const Guid *guid,
                               size_t *bytes, HiiHandle *handles)
{
    assert(db == &database && type == FORMS_PACKAGE && !guid);
    if (!handles) {
        assert(*bytes == 0);
        if (scenario == ABSENT)
            return EFI_NOT_FOUND;
        *bytes = scenario == FIRST_LIST_SIZE ? 5 : sizeof(HiiHandle) * 3;
        return EFI_BUFFER_TOO_SMALL;
    }
    assert(*bytes == 3 * sizeof(*handles));
    if (scenario == LIST_GROWS) {
        *bytes += sizeof(*handles);
        return EFI_BUFFER_TOO_SMALL;
    }
    if (scenario == LIST_ZERO) {
        *bytes = 0;
        return 0;
    }
    handles[0] = &mock_handles[0];
    handles[1] = &mock_handles[1];
    handles[2] = scenario == NULL_HANDLE ? NULL : &mock_handles[2];
    return 0;
}

static Status EFIAPI mock_owner(Database *db, HiiHandle handle, Handle *owner)
{
    assert(db == &database && handle);
    if (handle == &mock_handles[0] && scenario == OWNER_ERROR)
        return EFI_NOT_FOUND;
    if (handle != &mock_handles[0] || scenario != NULL_OWNER)
        *owner = handle;
    return 0;
}

static Status EFIAPI mock_protocol(Handle owner, const Guid *guid, void **interface)
{
    int candidate = owner == &mock_handles[2] || (scenario == TWO_CANDIDATES && owner == &mock_handles[0]);
    if (guid == &path_guid) {
        if (scenario != NULL_PATH || owner != &mock_handles[0])
            *interface = candidate ? matching_path : other_path;
        return 0;
    }
    assert(guid == &config_guid && candidate);
    if (scenario == CONFIG_UNSUPPORTED)
        return EFI_UNSUPPORTED;
    if (scenario != CONFIG_NULL)
        *interface = owner;
    return 0;
}

static Status EFIAPI mock_export(Database *db, HiiHandle target, size_t *bytes, void *buffer)
{
    assert(db == &database && target == &mock_handles[2] && buffer == export_buffer);
    assert(*bytes == EXPORT_CAPACITY);
    ++exports;
    if (scenario == EXPORT_TOO_SMALL) {
        ++*bytes;
        return EFI_BUFFER_TOO_SMALL;
    }
    uint8_t *data = buffer;
    size_t length = make_list(data, scenario == DUPLICATE_GUID ? 2 : 1);
    *bytes = length;
    if (scenario == WRONG_GUID)
        data[26] ^= 1;
    if (scenario == EXPORT_OVERSIZE)
        *bytes = EXPORT_CAPACITY + 1;
    if (scenario == EXPORT_TRUNCATED)
        --*bytes;
    if (scenario == EXPORT_STALE_TAIL || scenario == EXPORT_CAPACITY_OK) {
        *bytes = EXPORT_CAPACITY;
        if (scenario == EXPORT_STALE_TAIL)
            data[length] = 0;
    }
    if (scenario == MALFORMED_EXPORT)
        data[25] = 0x80;
    return 0;
}

static void test_protocols(void)
{
    const struct { enum Scenario kind; Status result; unsigned expected_exports; } cases[] = {
        {ABSENT, 0, 0}, {MATCH, 0, 1}, {WRONG_GUID, 0, 1}, {DUPLICATE_GUID, EFI_COMPROMISED_DATA, 1},
        {TWO_CANDIDATES, EFI_COMPROMISED_DATA, 0}, {OWNER_ERROR, EFI_COMPROMISED_DATA, 0},
        {NULL_OWNER, EFI_COMPROMISED_DATA, 0}, {NULL_PATH, EFI_COMPROMISED_DATA, 0},
        {CONFIG_NULL, EFI_COMPROMISED_DATA, 0}, {CONFIG_UNSUPPORTED, 0, 0},
        {FIRST_LIST_SIZE, EFI_BAD_BUFFER_SIZE, 0}, {LIST_GROWS, EFI_BUFFER_TOO_SMALL, 0},
        {LIST_ZERO, EFI_BAD_BUFFER_SIZE, 0}, {NULL_HANDLE, EFI_COMPROMISED_DATA, 0},
        {EXPORT_TOO_SMALL, EFI_BUFFER_TOO_SMALL, 1}, {EXPORT_OVERSIZE, EFI_COMPROMISED_DATA, 1},
        {EXPORT_TRUNCATED, EFI_COMPROMISED_DATA, 1}, {EXPORT_STALE_TAIL, EFI_COMPROMISED_DATA, 1},
        {EXPORT_CAPACITY_OK, 0, 1}, {MALFORMED_EXPORT, EFI_COMPROMISED_DATA, 1},
        {ALLOCATE_NULL_LIST, EFI_DEVICE_ERROR, 0}, {ALLOCATE_NULL_EXPORT, EFI_DEVICE_ERROR, 0},
        {FREE_ERROR, EFI_DEVICE_ERROR, 0}, {DATABASE_NULL, EFI_DEVICE_ERROR, 0},
        {MISSING_EXPORT, EFI_UNSUPPORTED, 0}
    };
    Console console = {.output = mock_output};
    Boot boot = {.allocate_pool = mock_allocate, .free_pool = mock_free, .handle_protocol = mock_protocol,
                 .stall = mock_stall, .locate_protocol = mock_locate};
    System system = {.output = &console, .boot = &boot};
    assert(efi_main(NULL, NULL) == EFI_DEVICE_ERROR);
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        scenario = cases[i].kind;
        exports = allocations = releases = outstanding = stalls = 0;
        export_buffer = NULL;
        database = (Database){.list = mock_list, .owner = mock_owner, .export = mock_export};
        if (scenario == MISSING_EXPORT)
            database.export = NULL;
        assert(efi_main(NULL, &system) == cases[i].result);
        assert(exports == cases[i].expected_exports && !outstanding && !export_buffer && stalls == 1);
        assert(releases + (scenario == ALLOCATE_NULL_LIST || scenario == ALLOCATE_NULL_EXPORT) == allocations);
    }
    printf("PASS: %zu protocol scenarios with selection, one export at most and pool cleanup.\n",
           sizeof(cases) / sizeof(cases[0]));
}

int main(void)
{
    test_parser();
    puts("PASS: IFR/package parser, all shorter prefixes and 256 opcode length/scope byte values.");
    test_protocols();
    return 0;
}
