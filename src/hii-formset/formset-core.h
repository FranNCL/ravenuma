/* Internal RavenUMA helpers shared by the FormSet diagnostic and viewer. */
#ifndef RAVENUMA_FORMSET_CORE_H
#define RAVENUMA_FORMSET_CORE_H

#include <stddef.h>
#include <stdint.h>

#define EFIAPI __attribute__((ms_abi))
#define EFI_ERROR(code) (UINT64_C(0x8000000000000000) | (code))
#define EFI_UNSUPPORTED EFI_ERROR(3)
#define EFI_BAD_BUFFER_SIZE EFI_ERROR(4)
#define EFI_BUFFER_TOO_SMALL EFI_ERROR(5)
#define EFI_DEVICE_ERROR EFI_ERROR(7)
#define EFI_NOT_FOUND EFI_ERROR(14)
#define EFI_COMPROMISED_DATA EFI_ERROR(33)

enum {
    LOADER_DATA = 2, FORMS_PACKAGE = 2, END_PACKAGE = 0xdf,
    PACKAGE_LIST_HEADER = 20, PACKAGE_HEADER = 4,
    IFR_FORM_SET = 0x0e, IFR_END = 0x29, IFR_HEADER = 2, FORM_SET_HEADER = 23,
    MAX_HANDLE_BYTES = 64 * 1024, EXPORT_CAPACITY = 1024 * 1024, UNUSED_BYTE = 0xa5
};

typedef uint64_t Status;
typedef void *Handle;
typedef void *HiiHandle;
typedef struct { uint32_t a; uint16_t b, c; uint8_t d[8]; } Guid;
typedef struct Console Console;
struct Console {
    void *reset;
    Status (EFIAPI *output)(Console *, const uint16_t *);
};
typedef struct {
    uint8_t before_pool[0x40];
    Status (EFIAPI *allocate_pool)(uint32_t, size_t, void **);
    Status (EFIAPI *free_pool)(void *);
    uint8_t before_handle[0x48];
    Status (EFIAPI *handle_protocol)(Handle, const Guid *, void **);
    uint8_t before_stall[0x58];
    Status (EFIAPI *stall)(size_t);
    uint8_t before_locate[0x40];
    Status (EFIAPI *locate_protocol)(const Guid *, void *, void **);
} Boot;
typedef struct {
    uint8_t before_output[0x40];
    Console *output;
    uint8_t before_boot[0x18];
    Boot *boot;
} System;
typedef struct Database Database;
struct Database {
    uint8_t before_list[0x18];
    Status (EFIAPI *list)(Database *, uint8_t, const Guid *, size_t *, HiiHandle *);
    Status (EFIAPI *export)(Database *, HiiHandle, size_t *, void *);
    uint8_t before_owner[0x28];
    Status (EFIAPI *owner)(Database *, HiiHandle, Handle *);
};

_Static_assert(sizeof(size_t) == 8 && sizeof(wchar_t) == 2, "UEFI x64 ABI");
_Static_assert(sizeof(Guid) == 16, "EFI_GUID size");
_Static_assert(offsetof(System, output) == 0x40 && offsetof(System, boot) == 0x60, "system table");
_Static_assert(offsetof(Boot, allocate_pool) == 0x40 && offsetof(Boot, free_pool) == 0x48, "pool");
_Static_assert(offsetof(Boot, handle_protocol) == 0x98 && offsetof(Boot, stall) == 0xf8 &&
               offsetof(Boot, locate_protocol) == 0x140, "boot service");
_Static_assert(offsetof(Database, list) == 0x18 && offsetof(Database, export) == 0x20 &&
               offsetof(Database, owner) == 0x50, "HII database methods");

static const Guid database_guid =
    {0xef9fc172, 0xa1b2, 0x4693, {0xb3, 0x27, 0x6d, 0x32, 0xfc, 0x41, 0x60, 0x42}};
static const Guid *const volatile relocated_database_guid
    __attribute__((section(".reloc_anchor"))) = &database_guid;
static const Guid path_guid =
    {0x09576e91, 0x6d3f, 0x11d2, {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static const Guid config_guid =
    {0x330d4706, 0xf2a0, 0x4e4f, {0xa3, 0x69, 0xb6, 0x6f, 0xa8, 0xd5, 0x43, 0x85}};
static const uint8_t publisher_node[] = {
    1, 4, 20, 0, 0x02, 0x75, 0x99, 0x3a, 0x7a, 0x64, 0x82, 0x4c,
    0x99, 0x8e, 0x52, 0xef, 0x94, 0x86, 0xa2, 0x47
};
static const uint8_t end_node[] = {0x7f, 0xff, 4, 0};
static const uint8_t expected_ifr_guid[] = {
    0xe3, 0x35, 0x45, 0xb0, 0x04, 0x30, 0x46, 0x49,
    0x9e, 0xb7, 0x14, 0x94, 0x28, 0x98, 0x30, 0x53
};

#define LINE(console, text) ((console)->output((console), (const uint16_t *)L##text))

static void print_number(Console *console, size_t n)
{
    uint16_t text[21];
    size_t pos = 20;
    text[pos] = 0;
    do {
        text[--pos] = (uint16_t)('0' + n % 10);
        n /= 10;
    } while (n);
    console->output(console, text + pos);
}

static void print_status(Console *console, Status status)
{
    const uint16_t hex[] = L"0123456789ABCDEF";
    uint16_t text[19] = {'0', 'x'};
    for (size_t i = 0; i < 16; ++i)
        text[i + 2] = hex[(status >> ((15 - i) * 4)) & 15u];
    console->output(console, text);
}

static int equal_bytes(const uint8_t *a, const uint8_t *b, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        if (a[i] != b[i])
            return 0;
    return 1;
}

static uint32_t read_u32(const uint8_t *b)
{
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

typedef struct { size_t forms_packages, formsets, expected; } IfrCount;

static int scan_ifr(const uint8_t *data, size_t bytes, IfrCount *count)
{
    size_t depth = 0;
    size_t formsets_before = count->formsets;
    while (bytes) {
        if (bytes < IFR_HEADER)
            return 0;
        size_t length = data[1] & 0x7fu;
        int opens_scope = data[1] & 0x80u;
        if (length < IFR_HEADER || length > bytes)
            return 0;

        if (data[0] == IFR_END) {
            if (!depth || opens_scope || length != IFR_HEADER)
                return 0;
            --depth;
        } else if (data[0] == IFR_FORM_SET) {
            if (depth || !opens_scope || length < FORM_SET_HEADER)
                return 0;
            uint8_t flags = data[FORM_SET_HEADER - 1];
            if (flags & 0xfcu || length != FORM_SET_HEADER + 16u * (flags & 3u))
                return 0;
            ++count->formsets;
            if (equal_bytes(data + IFR_HEADER, expected_ifr_guid, sizeof(expected_ifr_guid)))
                ++count->expected;
        }

        if (opens_scope)
            ++depth;
        data += length;
        bytes -= length;
    }
    return depth == 0 && count->formsets > formsets_before;
}

/* Some databases leave the supplied capacity unchanged on success. The list
 * header bounds parsing, and the spare bytes must still contain the fill value. */
static int inspect_export(const uint8_t *buffer, size_t reported, size_t capacity, IfrCount *count)
{
    if (!buffer || reported < PACKAGE_LIST_HEADER + PACKAGE_HEADER || reported > capacity)
        return 0;
    size_t length = read_u32(buffer + 16);
    if (length < PACKAGE_LIST_HEADER + PACKAGE_HEADER || length > reported)
        return 0;
    if (length != reported && reported != capacity)
        return 0;
    for (size_t i = length; i < capacity; ++i)
        if (buffer[i] != UNUSED_BYTE)
            return 0;

    IfrCount parsed = {0};
    size_t offset = PACKAGE_LIST_HEADER;
    while (length - offset >= PACKAGE_HEADER) {
        uint32_t pkg = read_u32(buffer + offset);
        size_t bytes = pkg & 0x00ffffffu;
        uint8_t type = (uint8_t)(pkg >> 24);
        if (bytes < PACKAGE_HEADER || bytes > length - offset)
            return 0;
        if (type == END_PACKAGE) {
            if (bytes != PACKAGE_HEADER || bytes != length - offset || !parsed.forms_packages)
                return 0;
            *count = parsed;
            return 1;
        }
        if (type == FORMS_PACKAGE) {
            if (!scan_ifr(buffer + offset + PACKAGE_HEADER, bytes - PACKAGE_HEADER, &parsed))
                return 0;
            ++parsed.forms_packages;
        }
        offset += bytes;
    }
    return 0;
}

typedef struct { HiiHandle handle; size_t lists, matches, unresolved; } Candidates;

static void classify_owner(Boot *boot, Database *db, HiiHandle handle, Candidates *c)
{
    Handle owner = NULL;
    void *interface = NULL;
    if (!handle || db->owner(db, handle, &owner) || !owner ||
        boot->handle_protocol(owner, &path_guid, &interface) || !interface) {
        ++c->unresolved;
        return;
    }
    /* Device Path has no buffer length argument. Read its first header under
     * the protocol contract, then just the exact vendor node and end header. */
    const uint8_t *path = interface;
    size_t length = path[2] | ((size_t)path[3] << 8);
    if (length < 4 || (path[0] == 1 && path[1] == 4 && length < sizeof(publisher_node))) {
        ++c->unresolved;
        return;
    }
    if (length != sizeof(publisher_node) || !equal_bytes(path, publisher_node, sizeof(publisher_node)))
        return;
    const uint8_t *end = path + length;
    if (!equal_bytes(end, end_node, sizeof(end_node))) {
        if (end[0] == 0x7f || (end[2] | ((unsigned)end[3] << 8)) < 4)
            ++c->unresolved;
        return;
    }

    interface = NULL;
    Status status = boot->handle_protocol(owner, &config_guid, &interface);
    if (status == EFI_UNSUPPORTED)
        return;
    if (status || !interface) {
        ++c->unresolved;
        return;
    }
    c->handle = handle;
    ++c->matches;
}

static Status find_candidates(Boot *boot, Database *db, Candidates *c)
{
    size_t bytes = 0;
    Status status = db->list(db, FORMS_PACKAGE, NULL, &bytes, NULL);
    if (status == EFI_NOT_FOUND || (!status && !bytes))
        return 0;
    if (status != EFI_BUFFER_TOO_SMALL)
        return status ? status : EFI_BAD_BUFFER_SIZE;
    if (bytes < sizeof(HiiHandle) || bytes > MAX_HANDLE_BYTES || bytes % sizeof(HiiHandle))
        return EFI_BAD_BUFFER_SIZE;

    size_t capacity = bytes;
    void *allocation = NULL;
    status = boot->allocate_pool(LOADER_DATA, capacity, &allocation);
    if (status || !allocation)
        return status ? status : EFI_DEVICE_ERROR;
    HiiHandle *handles = allocation;
    for (size_t i = 0; i < capacity / sizeof(*handles); ++i)
        handles[i] = NULL;
    status = db->list(db, FORMS_PACKAGE, NULL, &bytes, handles);
    if (!status) {
        if (!bytes || bytes > capacity || bytes % sizeof(*handles)) {
            status = EFI_BAD_BUFFER_SIZE;
        } else {
            c->lists = bytes / sizeof(*handles);
            for (size_t i = 0; i < c->lists; ++i)
                classify_owner(boot, db, handles[i], c);
        }
    }
    Status released = boot->free_pool(allocation);
    return status ? status : released;
}

static Status export_candidate(Boot *boot, Database *db, HiiHandle handle, IfrCount *count)
{
    if (!handle)
        return EFI_DEVICE_ERROR;
    void *memory = NULL;
    Status status = boot->allocate_pool(LOADER_DATA, EXPORT_CAPACITY, &memory);
    if (status || !memory)
        return status ? status : EFI_DEVICE_ERROR;
    uint8_t *buffer = memory;
    for (size_t i = 0; i < EXPORT_CAPACITY; ++i)
        buffer[i] = UNUSED_BYTE;

    /* A size probe could itself notify handlers. Make one call, even on error. */
    size_t reported = EXPORT_CAPACITY;
    status = db->export(db, handle, &reported, buffer);
    if (!status && !inspect_export(buffer, reported, EXPORT_CAPACITY, count))
        status = EFI_COMPROMISED_DATA;
    volatile uint8_t *scrub = buffer;
    for (size_t i = 0; i < EXPORT_CAPACITY; ++i)
        scrub[i] = 0;
    Status released = boot->free_pool(memory);
    return status ? status : released;
}

#endif
