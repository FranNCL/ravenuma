#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cbs-list.c"

enum Scenario {
    NORMAL, NO_FORMS, ZERO_FORMS, INVALID_SMALL, INVALID_LARGE, INVALID_ALIGN,
    SUCCESS_POSITIVE_WITHOUT_BUFFER, GROWTH, SUCCESS_OVERSIZE, SUCCESS_ODD, SECOND_ERROR,
    HII_MISSING, HII_NULL, ALLOCATION_ERROR, ALLOCATION_NULL, SCENARIOS
};
static enum Scenario scenario;
static char output[1024];
static size_t written, list_calls, allocs, frees, invalid_frees, stalls;

static Status EFIAPI write_console(Console *console, const uint16_t *text)
{
    (void)console;
    while (*text) {
        assert(written + 1 < sizeof(output));
        output[written++] = (char)*text++;
    }
    output[written] = 0;
    return 0;
}

static Status EFIAPI alloc(uint32_t type, size_t size, void **buffer)
{
    assert(type == 2 && size == 6 * sizeof(HiiHandle));
    ++allocs;
    if (scenario == ALLOCATION_ERROR) return EFI_ERROR(9);
    if (scenario == ALLOCATION_NULL) { *buffer = NULL; return 0; }
    *buffer = malloc(size);
    assert(*buffer);
    return 0;
}

static Status EFIAPI release(void *buffer)
{
    if (!buffer) ++invalid_frees;
    free(buffer);
    ++frees;
    return 0;
}

static Status EFIAPI list(HiiDatabase *db, uint8_t type, const Guid *guid,
                          size_t *bytes, HiiHandle *handles)
{
    assert(db && type == 2 && guid == NULL);
    ++list_calls;
    if (!handles) {
        if (*bytes != 0) {
            assert(scenario == ALLOCATION_NULL);
            return EFI_BUFFER_TOO_SMALL;
        }
        if (scenario == NO_FORMS) return EFI_NOT_FOUND;
        if (scenario == ZERO_FORMS) return 0;
        *bytes = 6 * sizeof(*handles);
        if (scenario == INVALID_SMALL) *bytes = 1;
        if (scenario == INVALID_LARGE) *bytes = 2 * 1024 * 1024;
        if (scenario == INVALID_ALIGN) ++*bytes;
        if (scenario == SUCCESS_POSITIVE_WITHOUT_BUFFER) return 0;
        return EFI_BUFFER_TOO_SMALL;
    }
    assert(*bytes == 6 * sizeof(*handles));
    if (scenario == GROWTH || scenario == SUCCESS_OVERSIZE) {
        *bytes += sizeof(*handles);
        return scenario == GROWTH ? EFI_BUFFER_TOO_SMALL : 0;
    }
    if (scenario == SUCCESS_ODD) { --*bytes; return 0; }
    if (scenario == SECOND_ERROR) return EFI_ERROR(7);
    for (size_t i = 0; i < 6; ++i) handles[i] = (void *)(uintptr_t)(i + 1);
    return 0;
}

static Status EFIAPI get_owner(HiiDatabase *db, HiiHandle handle, Handle *owner)
{
    assert(db);
    if ((uintptr_t)handle == 3) return EFI_NOT_FOUND;
    if ((uintptr_t)handle != 4) *owner = handle;
    return 0;
}

static Status EFIAPI protocol(Handle owner, const Guid *guid, void **interface)
{
    static uint8_t other_path[] = {0x7f, 0xff, 4, 0};
    if (guid == &device_path_guid) {
        if ((uintptr_t)owner == 5) return EFI_NOT_FOUND;
        *interface = (uintptr_t)owner == 2 ? other_path : (void *)cbs_device_path;
        return 0;
    }
    assert(guid == &config_access_guid);
    if ((uintptr_t)owner == 6) return EFI_NOT_FOUND;
    assert((uintptr_t)owner == 1);
    *interface = owner;
    return 0;
}

static HiiDatabase database = {
    .list_package_lists = list, .get_package_list_handle = get_owner
};

static Status EFIAPI locate(const Guid *guid, void *registration, void **interface)
{
    assert(guid == &database_guid && !registration);
    if (scenario == HII_MISSING) return EFI_NOT_FOUND;
    *interface = scenario == HII_NULL ? NULL : &database;
    return 0;
}

static Status EFIAPI stall(size_t interval)
{
    assert(interval == 12000000);
    ++stalls;
    return 0;
}

static void run(enum Scenario test)
{
    static const char *const names[SCENARIOS] = {
        "multiple lists and failed/null owner resolution", "EFI_NOT_FOUND forms",
        "zero lists EFI_SUCCESS", "size less than a handle", "size over limit",
        "misaligned first size", "positive size with EFI_SUCCESS and no buffer",
        "list grew, BUFFER_TOO_SMALL", "EFI_SUCCESS with size over capacity",
        "misaligned second size", "second query error", "HII protocol absent",
        "LocateProtocol success with NULL", "allocation error", "allocation success with NULL"
    };
    static const Status expected[SCENARIOS] = {
        0, 0, 0, EFI_BAD_BUFFER_SIZE, EFI_BAD_BUFFER_SIZE, EFI_BAD_BUFFER_SIZE,
        EFI_BAD_BUFFER_SIZE, EFI_BUFFER_TOO_SMALL, EFI_BAD_BUFFER_SIZE, EFI_BAD_BUFFER_SIZE,
        EFI_ERROR(7), EFI_NOT_FOUND, EFI_ERROR(7), EFI_ERROR(9), EFI_ERROR(7)
    };
    Console console = {.output_string = write_console};
    BootServices boot = {
        .allocate_pool = alloc, .free_pool = release, .handle_protocol = protocol,
        .stall = stall, .locate_protocol = locate
    };
    SystemTable system = {.console_out = &console, .boot_services = &boot};
    scenario = test;
    output[0] = 0;
    written = list_calls = allocs = frees = invalid_frees = stalls = 0;
    printf("MOCK %d %s: ", test, names[test]);
    fflush(stdout);
    const Status status = efi_main(NULL, &system);
    if (status != expected[test] || invalid_frees || stalls != 1) {
        printf("FAIL status=%#llx expected=%#llx invalid_frees=%zu stalls=%zu\n",
               (unsigned long long)status, (unsigned long long)expected[test], invalid_frees, stalls);
        exit(1);
    }
    if (test == NORMAL) {
        assert(strstr(output, "HII lists with forms: 6"));
        assert(strstr(output, "match at list index 0"));
        assert(strstr(output, "Matches: 1  Lists without inspectable owner path: 3"));
        assert(list_calls == 2 && allocs == 1 && frees == 1);
    }
    if (test == ALLOCATION_NULL) assert(list_calls == 1 && !frees);
    if (test == GROWTH || test == SUCCESS_OVERSIZE || test == SUCCESS_ODD || test == SECOND_ERROR)
        assert(list_calls == 2 && frees == 1);
    if (test == NO_FORMS || test == ZERO_FORMS)
        assert(strstr(output, "No HII package lists with forms.") && !allocs && !frees);
    if (status) assert(strstr(output, "Enumeration failed."));
    puts("PASS");
}

int main(int argc, char **argv)
{
    if (argc == 2) run((enum Scenario)atoi(argv[1]));
    else for (unsigned i = 0; i < SCENARIOS; ++i) run((enum Scenario)i);
}
