/* Laboratory runner for the native browser. SendForm can change configuration. */
#include "../hii-formset/formset-core.h"

typedef struct FormBrowser FormBrowser;
struct FormBrowser {
    Status (EFIAPI *send_form)(FormBrowser *, HiiHandle *, size_t, const Guid *,
                               uint16_t, const void *, size_t *);
};

static const Guid browser_guid =
    {0xb9d4c360, 0xbcfb, 0x4f9b, {0x92, 0x98, 0x53, 0xc1, 0x36, 0x98, 0x22, 0x58}};
static const Guid cbs_formset_guid =
    {0xb04535e3, 0x3004, 0x4946, {0x9e, 0xb7, 0x14, 0x94, 0x28, 0x98, 0x30, 0x53}};
enum { CBS_INITIAL_FORM = 0x7000 };

static Status launch_browser(Boot *boot, Console *console, Database *db)
{
    Candidates c = {0};
    Status result = find_candidates(boot, db, &c);
    if (result) {
        LINE(console, "VIEWER: HII enumeration failed.\r\n");
        return result;
    }
    LINE(console, "VIEWER: Lists/candidates/unresolved ");
    print_number(console, c.lists);
    LINE(console, "/");
    print_number(console, c.matches);
    LINE(console, "/");
    print_number(console, c.unresolved);
    LINE(console, "\r\n");
    if (!c.matches && !c.unresolved)
        return EFI_NOT_FOUND;
    if (c.matches != 1 || c.unresolved || !c.handle)
        return EFI_COMPROMISED_DATA;

    void *interface = NULL;
    result = boot->locate_protocol(&browser_guid, NULL, &interface);
    if (result || !interface) {
        LINE(console, "VIEWER: Form Browser2 unavailable.\r\n");
        return result ? result : EFI_DEVICE_ERROR;
    }
    FormBrowser *browser = interface;
    if (!browser->send_form || !db->export) {
        LINE(console, "VIEWER: Required method unavailable.\r\n");
        return EFI_UNSUPPORTED;
    }

    IfrCount ifr = {0};
    result = export_candidate(boot, db, c.handle, &ifr);
    if (result) {
        LINE(console, "VIEWER: Directed IFR check failed.\r\n");
        return result;
    }
    if (ifr.expected != 1 || ifr.formsets != 1) {
        LINE(console, "VIEWER: Live FormSet missing or ambiguous.\r\n");
        return ifr.expected == 0 ? EFI_NOT_FOUND : EFI_COMPROMISED_DATA;
    }

    LINE(console, "VIEWER: Verified AMD CBS. Calling SendForm for page 0x7000.\r\n");
    size_t request = SIZE_MAX;
    HiiHandle selected = c.handle;
    result = browser->send_form(browser, &selected, 1, &cbs_formset_guid,
                                CBS_INITIAL_FORM, NULL, &request);
    LINE(console, "VIEWER: SendForm status ");
    print_status(console, result);
    LINE(console, "\r\nVIEWER: ActionRequest ");
    if (request == SIZE_MAX)
        LINE(console, "unreported");
    else
        print_number(console, request);
    LINE(console, "\r\n");
    if (request == 1)
        LINE(console, "VIEWER: Reset requested by browser; returning to firmware.\r\n");
    return result;
}

Status EFIAPI efi_main(Handle image, System *system)
{
    (void)image;
    if (!system || !system->output || !system->output->output)
        return EFI_DEVICE_ERROR;
    Console *console = system->output;
    Boot *boot = system->boot;
    LINE(console, "VIEWER: Native AMD CBS browser laboratory build.\r\n");
    Status result = EFI_UNSUPPORTED;
    if (boot && boot->locate_protocol && boot->allocate_pool && boot->free_pool && boot->handle_protocol) {
        void *interface = NULL;
        result = boot->locate_protocol(relocated_database_guid, NULL, &interface);
        if (!result) {
            Database *db = interface;
            result = db && db->list && db->owner ? launch_browser(boot, console, db) : EFI_DEVICE_ERROR;
        }
    }
    if (result) {
        LINE(console, "VIEWER: UEFI status ");
        print_status(console, result);
        LINE(console, "\r\n");
    }
    LINE(console, "VIEWER: Returning to caller.\r\n");
    if (boot && boot->stall)
        boot->stall(2000000);
    return result;
}
