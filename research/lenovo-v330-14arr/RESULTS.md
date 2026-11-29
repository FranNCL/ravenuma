# Lenovo V330-14ARR case study

## Tested system and result

One DLMVA-platform Lenovo V330-14ARR with InsydeH2O 3ECN38WW, an AMD Ryzen 3 2200U (Raven Ridge), Vega 3 and a Radeon 540 was tested. At the functional milestone, Linux reported **7,510,300 KiB `MemTotal`** versus **5,964,100 KiB** initially. Vega's reservation fell from **2048 MiB** to **512 MiB** and Radeon retained **2048 MiB** of dedicated VRAM. This recovered **1,546,200 KiB (1509.96 MiB, 25.93%)**. The earlier 1024 MiB setting had yielded **6,994,204 KiB**, so the final milestone gained a further **516,096 KiB (504 MiB)**.

Both GPUs initialized and rendered through AMDGPU. The bounded Vega load reached 85.4% of its reported global VRAM with sampled pixel integrity confirmed. Radeon passed sampled pixel checks but showed an intermittent low clock under load, with reduced throughput in some observations. It also briefly recovered its dynamic clocks while the same UMA setting was in effect. The symptom had been observed before the project, and causal attribution to UMA remains open. The owner verified the internal panel, HDMI reconnection, trackpad and a suspend/resume cycle in the installed Linux configuration. The journal corroborated `s2idle` and the platform-specific Linux recovery hooks. These checks qualify the recorded scenario.

## Offline reference

The local vendor package used for the static work was `DLMVA305.Win` (3ECN38WW / V3.05). Its SHA-256 was rechecked as `46a0a8ed43aaa57d7d332d8fab7ca86f4421c0cc3c5463b2dc16b96c53e00a37`. The package is independently sourced and is outside the distribution. [Lenovo model support](https://pcsupport.lenovo.com/pr/en/products/laptops-and-netbooks/lenovo-v-series-laptops/v330-14arr/downloads/ds503163), [Lenovo platform specification](https://psref.lenovo.com/syspool/Sys/PDF/Lenovo/Lenovo_V330_14ARR/Lenovo_V330_14ARR_Spec.PDF).

Offline analysis associated the HII publication with `CbsSetupDxeRV` and found that the conventional `SetupUtilityApp` menu filters CBS visibility through a platform setting tied to an EC response. The condition for that response remained unknown. That filtering is separate from HII publication and helps explain why the public tool looks for the live publisher. The device path carries vendor GUID `3A997502-647A-4C82-998E-52EF9486A247`. It identifies an interface shared by the firmware profile.

## Evidence chain

1. Offline analysis of an official firmware package identified the OEM HII publisher, the AMD CBS IFR FormSet `B04535E3-3004-4946-9EB7-149428983053`, and the firmware's UMA controls. The owner path uses a hardware vendor node with a firmware-level vendor GUID. This is a common firmware identifier for the profile.
2. The enumerator found one publisher candidate on the Lenovo. A later directed export confirmed the expected FormSet GUID in the live list. Neither result required trusting a fixed list index.
3. The native browser presented the CBS FormSet at FormId `0x7000`. The screen and successful return were observed separately from the later save experiments. Firmware callbacks remain able to act during display.
4. The owner changed the UMA settings in native CBS. The final reduction from 1024 to 512 MiB changed the frame-buffer size while the other previously selected graphics values stayed in place. A post-save Linux boot confirmed persisted settings but initially still reported the previous reservation. A subsequent normal reboot confirmed the 512 MiB reservation in the AMDGPU driver and the recovered memory in `MemTotal`.

The workflow used the existing firmware UI and did not replace or patch the BIOS image. It did not establish which internal storage locations were written by the native firmware. Static analysis identified a route consistent with CBS settings reaching APCB and flash. The physical save did not directly verify APCB contents or establish rollback after a failed POST.

## Limits

- This is one unit on one firmware revision. Other Raven Ridge, Lenovo or InsydeH2O systems may differ.
- HII detection, browser display, a persisted setting and a working smaller memory reservation are separate results.
- Runtime measurements qualify functionality. Sustained near-reference Radeon performance remains unverified, and the recorded short gameplay observations lack a matched pre-change baseline.
- Recovery from a failed POST and complete external restoration were not demonstrated. [Safety scope](../../docs/RESEARCH-SAFETY.md).
