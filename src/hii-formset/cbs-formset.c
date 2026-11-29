/* Lab-only, x64. Query a unique DLMVA publisher and inspect its IFR in memory. */
#include "formset-core.h"

static Status diagnose(Boot *boot, Console *console, Database *db)
{
    Candidates c = {0};
    Status status = find_candidates(boot, db, &c);
    if (status) {
        LINE(console, "FORMSET: Enumeration failed.\r\n");
        return status;
    }
    LINE(console, "FORMSET: Lists/candidates/unresolved ");
    print_number(console, c.lists);
    LINE(console, "/");
    print_number(console, c.matches);
    LINE(console, "/");
    print_number(console, c.unresolved);
    LINE(console, "\r\n");
    if (c.matches > 1 || c.unresolved) {
        LINE(console, "FORMSET: Publisher selection inconclusive; no export.\r\n");
        return EFI_COMPROMISED_DATA;
    }
    if (!c.matches) {
        LINE(console, "FORMSET: No publisher candidate; no export.\r\n");
        return 0;
    }
    if (!db->export) {
        LINE(console, "FORMSET: Export method unavailable.\r\n");
        return EFI_UNSUPPORTED;
    }

    IfrCount count = {0};
    status = export_candidate(boot, db, c.handle, &count);
    if (status) {
        LINE(console, "FORMSET: Export or validation failed; no retry.\r\n");
        return status;
    }
    LINE(console, "FORMSET: Forms packages/FormSets/expected GUID occurrences ");
    print_number(console, count.forms_packages);
    LINE(console, "/");
    print_number(console, count.formsets);
    LINE(console, "/");
    print_number(console, count.expected);
    LINE(console, "\r\n");
    if (count.expected == 1) {
        LINE(console, "FORMSET: Confirmed B04535E3-3004-4946-9EB7-149428983053.\r\n");
    } else if (count.expected == 0) {
        LINE(console, "FORMSET: Expected GUID absent from the candidate export.\r\n");
    } else {
        LINE(console, "FORMSET: Repeated expected GUID; result ambiguous.\r\n");
        return EFI_COMPROMISED_DATA;
    }
    return 0;
}

Status EFIAPI efi_main(Handle image, System *system)
{
    (void)image;
    if (!system || !system->output || !system->output->output)
        return EFI_DEVICE_ERROR;
    Console *console = system->output;
    Boot *boot = system->boot;
    LINE(console, "FORMSET: DLMVA directed IFR check (laboratory build).\r\n");
    Status status = EFI_UNSUPPORTED;
    if (boot && boot->locate_protocol && boot->allocate_pool && boot->free_pool && boot->handle_protocol) {
        void *interface = NULL;
        status = boot->locate_protocol(relocated_database_guid, NULL, &interface);
        if (!status) {
            Database *db = interface;
            status = db && db->list && db->owner ? diagnose(boot, console, db) : EFI_DEVICE_ERROR;
        }
    }
    if (status) {
        LINE(console, "FORMSET: UEFI status ");
        print_status(console, status);
        LINE(console, "\r\n");
    }
    LINE(console, "FORMSET: Returning to caller.\r\n");
    if (boot && boot->stall)
        boot->stall(2000000);
    return status;
}
