# RavenUMA v0.1.0 — Initial Experimental Release

RavenUMA is an experimental x86-64 UEFI research toolkit. It includes three reproducible EFI applications, synthetic QEMU/OVMF fixtures and a bilingual user kit. The tools identify an AMD CBS publisher, confirm the live FormSet and open the native firmware browser. Changes in the study were made manually through that browser.

## Verified result on one Lenovo V330-14ARR

The tested unit used DLMVA, InsydeH2O 3ECN38WW (V3.05), Ryzen 3 2200U with Vega 3 and Radeon 540. The tested sequence was **2048 → 1024 → 512 MiB** of reserved Vega UMA.

| Measurement | Original | Final |
| --- | ---: | ---: |
| Linux usable RAM (`MemTotal`) | 5,964,100 KiB | 7,510,300 KiB |
| Vega reserved memory | 2048 MiB | 512 MiB |
| Radeon 540 dedicated VRAM | 2048 MiB | 2048 MiB |

Linux recovered **1,546,200 KiB (1509.96 MiB, 25.93%)**. Hybrid graphics remained functional on the tested unit.

## Scope and risk

The physical evidence covers a single unit and provides no compatibility guarantee for another device. The EFI executables are **unsigned**. The procedure and post-boot checks were validated with Linux. Windows was outside that validation.

The viewer opens an editable firmware browser. Native settings changes used the original BIOS image, and the scope of internal persistent firmware writes remains unverified. A change can prevent POST, and **recovery after failed POST has not been demonstrated**. Sustained Radeon performance remains unqualified. Start with the safety guidance and the diagnostics.

## Downloads

| Asset | Contents |
| --- | --- |
| `ravenuma-v0.1.0-user-kit.zip` | Three verified prebuilt EFI images, per-image SHA-256, bilingual guides and safety notes |
| `ravenuma-v0.1.0-source.tar.gz` | Source snapshot, automated tests, technical guides and reference EFI manifests |
| `SHA256SUMS` | SHA-256 of both archives |

Original RavenUMA code, corresponding executables and original documentation are distributed under [MIT](../LICENSE). OpenAI Codex and ChatGPT assisted with research, implementation, documentation and technical review.

[English user guide](USER-GUIDE.en.md) · [Guía en español](USER-GUIDE.es.md) · [Safety and compatibility](USER-KIT-SAFETY.md) · [Reproducibility](REPRODUCIBILITY.md)
