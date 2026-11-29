# RavenUMA v0.1.0 — experimental user guide

**A firmware settings change can leave the notebook unable to complete POST. The project has no demonstrated recovery procedure for that failure.** The test covered one physical unit. Matching the model, firmware and diagnostics narrows the scope of comparison but gives no safety guarantee. You can stop after the diagnostics or after viewing CBS without saving. Read the [safety and compatibility notes](USER-KIT-SAFETY.md) before starting.

## 1. Identify your system and make a baseline

The tested unit was a **Lenovo V330-14ARR (type 81B1), DLMVA platform, InsydeH2O 3ECN38WW (V3.05), AMD Ryzen 3 2200U with Vega 3 and Radeon 540**. RavenUMA identifies the AMD CBS firmware interface and can open its native browser. The owner used that browser to reduce the Vega reservation from 2048 to 1024 and then 512 MiB. Linux gained 1509.96 MiB of usable RAM (25.93%). Radeon retained its 2048 MiB of dedicated VRAM and hybrid graphics worked. Sustained Radeon performance remains unqualified.

Check the model and BIOS version in the normal firmware information screen or in Linux. These optional Linux commands only read information. The firmware version on the tested system printed as `3ECN38WW(V3.05)`.

```sh
grep -H . /sys/class/dmi/id/product_name /sys/class/dmi/id/product_version \
  /sys/class/dmi/id/board_name /sys/class/dmi/id/bios_version
lspci -nnk | grep -Ei -A3 'VGA compatible controller|3D controller|display controller'
mokutil --sb-state
```

On the tested notebook, `product_name` was `81B1`, `product_version` was `Lenovo V330-14ARR`, and `board_name` was the generic `LNVNB161216`. The latter cannot confirm DLMVA by itself. DLMVA identifies the 3ECN38WW firmware family in the original Lenovo package; the diagnostics check the live publisher and FormSet for that profile. Stop if the exact model, version, GPU pair or platform association is unclear.

The images are unsigned. The tested unit had **Secure Boot disabled and Setup Mode active**. If your state differs, is unclear, or the firmware rejects the image, stop and keep your current security policy. Secure Boot protects the boot chain and changing it can affect system access and recovery. This guide contains no steps for changing it.

Connect AC, save work, and verify a backup of irreplaceable files on separate storage. Have this guide available on another device and use the internal panel. Postpone the experiment if a firmware update is pending or the current machine already has boot or graphics problems. Record the current boot options and security state. Keep a private baseline of the settings and measurements in section 6, including `Setup`, `AmdSetup` and `AMD_PBS_SETUP` when accessible. A baseline is comparison evidence; it provides no proven recovery method. If you cannot verify the baseline, stop before saving.

The full procedure was validated from Linux on the test unit. The PowerShell examples cover checksum verification only.

## 2. Download, check and prepare the USB

1. In the project’s GitHub **Releases** section, choose the `v0.1.0` pre-release. Download `ravenuma-v0.1.0-user-kit.zip` and its release `SHA256SUMS`. On Linux, run `sha256sum ravenuma-v0.1.0-user-kit.zip` from the download folder and compare all 64 hexadecimal characters with the ZIP entry in the release manifest. On Windows PowerShell, the equivalent read-only check is `Get-FileHash .\ravenuma-v0.1.0-user-kit.zip -Algorithm SHA256`. Stop on any mismatch.
2. Extract the ZIP to the computer. In the extracted kit folder, run `sha256sum -c SHA256SUMS` on Linux, or use `Get-FileHash .\efi\cbs-list.efi -Algorithm SHA256` for each of the three files in PowerShell and compare with the kit manifest. Proceed only if all three match.
3. Use a known bootable USB drive with a healthy FAT32 partition that the x64 UEFI firmware can read. Identify it by capacity and model in the disk utility, and verify its contents and your backup. Prefer a dedicated drive. If the USB is unsuitable or its filesystem shows errors, use another already suitable drive. Preserve existing files, partitions and internal disks. If the drive already has `EFI/BOOT/BOOTX64.EFI` belonging to another system, use another drive to keep that loader intact.
4. In the USB partition, create `EFI/BOOT` if needed. Copy **one** of the kit’s `efi/` files there and name the copy **`BOOTX64.EFI`**. Start with `cbs-list.efi`. Compare the installed file’s SHA-256 with that tool’s kit entry. Safely unmount or eject the volume; leave it plugged in. When changing stages, return to the OS and replace only the RavenUMA copy you verified. Recheck its new digest. [UEFI removable boot path](https://uefi.org/specs/UEFI/2.11/03_Boot_Manager.html#removable-media-boot-behavior).

## 3. Run the two diagnostics separately

For each stage, restart manually, press **F12** at startup and select the **EFI USB Device** entry for your verified USB once. It was labeled **EFI USB Device (SanDisk)** on the tested unit. Keep the existing boot order. If the USB entry is absent, ambiguous or rejected, stop and return to the usual OS entry if available. Photograph the result and allow normal firmware return. After each run, review the machine’s boot and security state before moving on. The firmware was observed maintaining an extra USB boot entry outside `BootOrder` on the test unit; review any persistent change on your machine.

| Stage | File copied to `EFI/BOOT/BOOTX64.EFI` | What to verify |
| --- | --- | --- |
| 1 — publisher | `efi/cbs-list.efi` | Exactly one publisher match and zero lists without an inspectable owner path. The observed run printed five form lists and index 1. The index and total are observations from that run. The printed GUID is the offline reference. The display is held for 12 seconds. |
| 2 — live FormSet | `efi/cbs-formset.efi` | Exactly one candidate and zero unresolved owners, then `FORMSET: Confirmed B04535E3-3004-4946-9EB7-149428983053.` The tested counts were `5/1/0` and `1/1/1`. The result is held for about two seconds. |

If either stage is missing, ambiguous, unexpectedly different or ends with an error, stop before the viewer. The FormSet export can invoke firmware notifications. A positive result confirms the interface, while modification safety remains unproven.

## 4. Open the native browser and exit once without saving

Prepare `efi/cbs-viewer.efi` using the same single-file USB procedure and F12 selection. The viewer checks the live FormSet again and prints `VIEWER: Verified AMD CBS. Calling SendForm for page 0x7000.` before presenting AMD CBS. For the first viewing, navigate only to **NBIO Common Options → GFX Configuration**, record the visible fields and exit using **Esc** if the interface clearly identifies it as exit. If a prompt appears, use an unambiguous cancel or discard action where available. Photograph an unexpected or ambiguous screen and stop before confirming it. The browser can run callbacks even during viewing.

The observed viewing run returned `VIEWER: SendForm status 0x0000000000000000`, `VIEWER: ActionRequest 0`, and `VIEWER: Returning to caller.` The final status is displayed for about two seconds. Review the OS baseline and both GPUs before considering any save. A zero status reports the browser call’s result.

## 5. Apply changes in the tested sequence

**Approval before each save.** Confirm the expected starting values, working displays and hybrid rendering, verified backup, correct viewer and a stable AC connection. Accept that failed POST may be unrecoverable. Stop if you cannot confirm these conditions or accept that risk. Leave Lenovo **Graphic Device = Switchable Graphics**, AMD PBS **HybridGraphics** enabled, and the internal adapter primary. Keep all unrelated settings unchanged.

1. **2048 → 1024 MiB.** The tested machine began with the controller, UMA mode and size set to `Auto`; Vega actually reserved 2048 MiB. In **AMD CBS → NBIO Common Options → GFX Configuration**, set **Integrated Graphics Controller** to **Forces**, then **UMA Mode** to **UMA_SPECIFIED**. This exposes **UMA Frame Buffer Size**. Select **1G** and keep **UMA Version = Auto**. Record the visible settings. Use **F10** once only if the interface labels it **Save and Exit**. Confirm only a prompt that clearly asks to save and exit. If a prompt is unclear, cancel if that action is explicit and stop. Keep AC connected and wait for the firmware to finish.
2. **Verify 1024 MiB independently.** Complete section 6. The project verified the reservation and hybrid graphics on the first milestone and tested rendering, the panel, HDMI and suspend/resume before attempting another change. Resolve any unexpected differences before deciding to continue.
3. **1024 → 512 MiB.** Start a separate viewer session only when the 1024 MiB reservation has taken effect and the checks passed. Confirm **Forces / UMA_SPECIFIED / Auto / 1G** for controller, mode, version and size, respectively. Change **only UMA Frame Buffer Size** to **512M**. Record all four values and repeat the same single labeled **Save and Exit** action. Complete section 6 again.

The validated sequence was **2048 → 1024 → 512 MiB**. A direct 2048 → 512 MiB change was untested. **512 MiB is the minimum covered by this guide.**

## 6. Verify after saving and after platform initialization

In the save experiments the viewer reported `ActionRequest 1`, followed by `Reset requested by browser; returning to firmware.` The browser requested a reset and the viewer returned to its caller. The viewer did not reset the machine itself. On the tested unit, Linux could return with the new value stored and the old allocation still active. A new Linux boot alone gives no evidence of another POST after the save.

1. Record the viewer result and whether a second platform startup occurred. In Linux, compare the recorded settings and boot configuration before proceeding. If the change stored correctly, Vega still reports the prior size and there are no unexplained changes or errors, the observed sequence used **one normal manual restart into Linux**, without F12 or another CBS save. If an automatic second POST already applied the change, verify it directly. Stop if the firmware prompts for an unexpected action or if the allocation stays wrong after the single normal restart.
2. Compare **MemTotal** and both GPUs against the baseline. Use `grep '^MemTotal:' /proc/meminfo` and the Linux PCI command in section 1. Both graphics drivers should be `amdgpu`. Find each PCI address with `lspci -Dnn` and read `/sys/bus/pci/devices/<PCI-address>/mem_info_vram_total` in bytes. Identify Vega by `1002:15dd` and Radeon 540 by `1002:699f` on this configuration.

   | Observed milestone | Linux MemTotal | Vega | Radeon 540 |
   | --- | ---: | ---: | ---: |
   | Original | 5,964,100 KiB | 2048 MiB | 2048 MiB |
   | 1G applied | 6,994,204 KiB | 1024 MiB | 2048 MiB |
   | 512M applied | 7,510,300 KiB | 512 MiB | 2048 MiB |

   MemTotal can vary with the kernel and reserved memory map. Expected Vega byte counts are 2,147,483,648, 1,073,741,824 and 536,870,912, in order. The Radeon count was 2,147,483,648 bytes throughout.
3. Inspect the internal panel, HDMI and HDMI reconnection. Check accelerated rendering on both adapters and look for graphical faults in the current kernel journal. If you check suspend/resume, save your work first and verify the displays and trackpad after resuming. A missing GPU, newly broken output, freezes, GPU resets or ring timeouts are reasons to stop. An `EFI_SUCCESS` status and Linux measurements cannot establish APCB contents.
4. Review persistent UEFI changes privately. The first save also changed a separate Combo CBS byte in `AmdSetup`; the observed initial change was `FE → 01`. Keep it as a disclosed observation. If any difference is unexplained or a checked value cannot be read, stop and review before another save or hardware test. The Linux `BootCurrent` value is volatile and is interpreted separately from changes to persistent entries.

## 7. Conditional restoration

**If POST, F12 or AMD CBS is inaccessible, stop.** Record the last visible behavior. Avoid interrupting active firmware operations, blind key presses, repeated boot experiments or unverified recovery images.

If POST, F12 and the same native browser still work, a narrowly scoped return to the previous setting was proposed. These restoration routes were **not demonstrated** in the project. Review and accept the risk of another save first.

- **From 512M back to the 1G milestone.** Confirm the expected 512M settings and change only **UMA Frame Buffer Size** to **1G**. Keep Forces, UMA_SPECIFIED and UMA Version Auto.
- **From the 1G milestone back toward the original settings.** Restore **UMA Frame Buffer Size = Auto first**, **UMA Mode = Auto second** and **Integrated Graphics Controller = Auto last**. Verify each while visible; the other selectors can disappear when leaving the corresponding mode. Keep the independent hybrid settings unchanged.

Stop if any starting value, selector or save prompt differs. Apply the same single labeled **Save and Exit** rule, then verify the next POST and Linux state as in section 6. Restoring a CBS field cannot guarantee restoration of the exact APCB contents.

## 8. Optional Linux reference checks

With Linux running, `sudo efibootmgr -v` lists the boot choices, `BootOrder`, `BootCurrent`, and `BootNext` when set. Record it privately before and after each stage. Stop before booting a tool if `BootNext` or a queued firmware update is present. A read-only hash of the setup variables can also be recorded privately using the following command. Compare the bytes of any changed record with your own baseline before advancing. Two hashes alone cannot identify which field changed. Ask for help if you cannot complete that check.

```sh
sudo sha256sum /sys/firmware/efi/efivars/Setup-* \
  /sys/firmware/efi/efivars/AmdSetup-* /sys/firmware/efi/efivars/AMD_PBS_SETUP-*
```

On the **exact tested firmware**, the following read-only commands check the four UMA fields. Each command expects one matching `AmdSetup` file. The offsets include the four efivarfs attribute bytes.

```sh
sudo od -An -tx1 -j 186 -N 3 /sys/firmware/efi/efivars/AmdSetup-*
sudo od -An -tx1 -j 190 -N 4 /sys/firmware/efi/efivars/AmdSetup-*
```

The first line was `0f 0f 0f` originally and `02 01 0f` after both saves. The second line was `ff ff ff ff` at Auto, `00 04 00 00` at 1G and `00 02 00 00` at 512M. These fields verify the stored selection. Section 6 checks the active reservation separately. For a Linux desktop using Mesa, `glxinfo -B` shows the current OpenGL renderer and `DRI_PRIME=pci-0000_01_00_0 glxinfo -B` selects the Radeon PCI address observed in the study. Use that address only if `lspci -Dnn` identifies your Radeon there. Check both renderers and real display output before proceeding.

[Español](USER-GUIDE.es.md) · [Safety and compatibility](USER-KIT-SAFETY.md) · [Binary license notices](BINARY-NOTICES.md)
