/* Diagnostic for DLMVA / 3ECN38WW. UEFI x64 only. */
#include <stddef.h>
#include <stdint.h>

#define EFIAPI __attribute__((ms_abi))
#define EFI_ERROR(code) (UINT64_C(0x8000000000000000) | (code))
#define EFI_BUFFER_TOO_SMALL EFI_ERROR(5)
#define EFI_NOT_FOUND EFI_ERROR(14)
#define EFI_BAD_BUFFER_SIZE EFI_ERROR(4)
#define EFI_DEVICE_ERROR EFI_ERROR(7)

typedef uint64_t Status;
typedef void *Handle;
typedef void *HiiHandle;

typedef struct {
    uint32_t data1;
    uint16_t data2;
    uint16_t data3;
    uint8_t data4[8];
} Guid;

typedef struct Console Console;
struct Console {
    void *reset;
    Status (EFIAPI *output_string)(Console *, const uint16_t *);
};

typedef struct {
    uint8_t header_and_unused[0x40];
    Status (EFIAPI *allocate_pool)(uint32_t, size_t, void **);
    Status (EFIAPI *free_pool)(void *);
    uint8_t unused_before_handle_protocol[0x48];
    Status (EFIAPI *handle_protocol)(Handle, const Guid *, void **);
    uint8_t unused_before_stall[0x58];
    Status (EFIAPI *stall)(size_t);
    uint8_t unused_before_locate_protocol[0x40];
    Status (EFIAPI *locate_protocol)(const Guid *, void *, void **);
} BootServices;

typedef struct {
    uint8_t header_and_unused[0x40];
    Console *console_out;
    uint8_t unused_before_boot_services[0x18];
    BootServices *boot_services;
} SystemTable;

typedef struct HiiDatabase HiiDatabase;
struct HiiDatabase {
    uint8_t unused_before_list[0x18];
    Status (EFIAPI *list_package_lists)(HiiDatabase *, uint8_t, const Guid *,
                                       size_t *, HiiHandle *);
    uint8_t unused_before_get_owner[0x30];
    Status (EFIAPI *get_package_list_handle)(HiiDatabase *, HiiHandle, Handle *);
};

_Static_assert(sizeof(size_t) == 8 && sizeof(wchar_t) == 2, "UEFI x64 ABI");
_Static_assert(sizeof(Guid) == 16, "UEFI GUID");
_Static_assert(offsetof(SystemTable, console_out) == 0x40, "UEFI x64 console");
_Static_assert(offsetof(SystemTable, boot_services) == 0x60, "UEFI x64 boot services");
_Static_assert(offsetof(BootServices, allocate_pool) == 0x40, "UEFI x64 allocate");
_Static_assert(offsetof(BootServices, free_pool) == 0x48, "UEFI x64 free");
_Static_assert(offsetof(BootServices, handle_protocol) == 0x98, "UEFI x64 handle");
_Static_assert(offsetof(BootServices, stall) == 0xf8, "UEFI x64 stall");
_Static_assert(offsetof(BootServices, locate_protocol) == 0x140, "UEFI x64 locate");
_Static_assert(offsetof(HiiDatabase, list_package_lists) == 0x18, "HII list");
_Static_assert(offsetof(HiiDatabase, get_package_list_handle) == 0x50, "HII owner");

static const Guid database_guid =
    {0xef9fc172, 0xa1b2, 0x4693, {0xb3, 0x27, 0x6d, 0x32, 0xfc, 0x41, 0x60, 0x42}};
static const Guid device_path_guid =
    {0x09576e91, 0x6d3f, 0x11d2, {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static const Guid config_access_guid =
    {0x330d4706, 0xf2a0, 0x4e4f, {0xa3, 0x69, 0xb6, 0x6f, 0xa8, 0xd5, 0x43, 0x85}};

/* DLMVA CbsSetupDxeRV offset 0x8258, hardware vendor node plus end node. */
static const uint8_t cbs_device_path[] = {
    0x01, 0x04, 0x14, 0x00, 0x02, 0x75, 0x99, 0x3a,
    0x7a, 0x64, 0x82, 0x4c, 0x99, 0x8e, 0x52, 0xef,
    0x94, 0x86, 0xa2, 0x47, 0x7f, 0xff, 0x04, 0x00
};

/* Keep a real DIR64 relocation for UEFI image loaders. */
static const Guid *const volatile relocated_database_guid
    __attribute__((section(".reloc_anchor"))) = &database_guid;

#define LINE(console, text) ((console)->output_string((console), (const uint16_t *)L##text))

static void print_number(Console *console, uint64_t number)
{
    uint16_t text[21];
    size_t i = 20;

    text[20] = 0;
    do {
        text[--i] = (uint16_t)('0' + number % 10);
        number /= 10;
    } while (number);
    console->output_string(console, text + i);
}

static int matches_cbs_path(const uint8_t *path)
{
    for (size_t i = 0; i < sizeof(cbs_device_path); ++i) {
        if (path[i] != cbs_device_path[i]) {
            return 0;
        }
    }
    return 1;
}

static Status list_cbs(BootServices *boot, Console *console, HiiDatabase *database)
{
    const uint8_t forms_package = 2;
    const uint32_t loader_data = 2;
    size_t bytes = 0;
    HiiHandle *handles = NULL;
    Status status = database->list_package_lists(database, forms_package, NULL, &bytes, NULL);
    if (status == EFI_NOT_FOUND || (status == 0 && bytes == 0)) {
        LINE(console, "No HII package lists with forms.\r\n");
        return 0;
    }
    if (status != EFI_BUFFER_TOO_SMALL) {
        return status ? status : EFI_BAD_BUFFER_SIZE;
    }
    if (bytes > 1024 * 1024 || bytes < sizeof(*handles) || bytes % sizeof(*handles)) {
        return EFI_BAD_BUFFER_SIZE;
    }

    const size_t capacity = bytes;
    void *allocation = NULL;
    status = boot->allocate_pool(loader_data, bytes, &allocation);
    if (status || !allocation) {
        return status ? status : EFI_DEVICE_ERROR;
    }
    handles = allocation;
    status = database->list_package_lists(database, forms_package, NULL, &bytes, handles);
    if (!status && (bytes > capacity || bytes % sizeof(*handles))) {
        status = EFI_BAD_BUFFER_SIZE;
    }
    if (status) {
        boot->free_pool(handles);
        return status;
    }

    const size_t count = bytes / sizeof(*handles);
    size_t matches = 0, unresolved = 0;
    LINE(console, "HII lists with forms: ");
    print_number(console, count);
    LINE(console, "\r\n");
    for (size_t i = 0; i < count; ++i) {
        Handle owner = NULL;
        void *path = NULL;
        void *config = NULL;
        if (database->get_package_list_handle(database, handles[i], &owner) || !owner ||
            boot->handle_protocol(owner, &device_path_guid, &path) || !path) {
            ++unresolved;
            continue;
        }
        if (matches_cbs_path(path) &&
            !boot->handle_protocol(owner, &config_access_guid, &config) && config) {
            ++matches;
            LINE(console, "AMD CBS publisher match at list index ");
            print_number(console, i);
            LINE(console, " (zero-based)\r\n");
        }
    }

    LINE(console, "Matches: ");
    print_number(console, matches);
    LINE(console, "  Lists without inspectable owner path: ");
    print_number(console, unresolved);
    LINE(console, "\r\nExpected FormSet (verified offline):\r\n");
    LINE(console, "B04535E3-3004-4946-9EB7-149428983053\r\n");
    boot->free_pool(handles);
    return 0;
}

Status EFIAPI efi_main(Handle image, SystemTable *system)
{
    (void)image;
    BootServices *boot = system->boot_services;
    Console *console = system->console_out;
    void *database = NULL;

    LINE(console, "DLMVA HII list (owner-path check only)\r\n");
    Status status = boot->locate_protocol(relocated_database_guid, NULL, &database);
    if (!status) {
        status = database ? list_cbs(boot, console, database) : EFI_DEVICE_ERROR;
    }
    if (status) {
        LINE(console, "Enumeration failed. UEFI status (decimal): ");
        print_number(console, status);
        LINE(console, "\r\n");
    }
    LINE(console, "Returning to firmware in 12 seconds.\r\n");
    boot->stall(12000000);
    return status;
}
