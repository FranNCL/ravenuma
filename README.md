# RavenUMA

RavenUMA is an x86-64 UEFI research toolkit for inspecting the AMD Common BIOS Settings (CBS) interface and documenting recovery of RAM reserved for integrated graphics. The project began with a Lenovo V330-14ARR that reserved 2 GiB for its integrated Vega GPU. It traced the firmware interface, reproduced three diagnostic tools in a virtual environment, and verified a smaller reservation on that notebook.

## For end users

**Experimental pre-release. A saved firmware setting can prevent POST, and recovery for that failure has not been demonstrated.** Confirm your exact model and firmware and preserve your current Secure Boot policy.

From the [v0.1.0 pre-release](https://github.com/FranNCL/ravenuma/releases/tag/v0.1.0), download `ravenuma-v0.1.0-user-kit.zip` and the accompanying `SHA256SUMS`. The kit contains the three prebuilt EFI tools. Start with the diagnostics. Follow the guide for verification, a manual USB setup, stop conditions and the staged experiment.

[English user guide](docs/USER-GUIDE.en.md) · [Guía en español](docs/USER-GUIDE.es.md) · [Safety and compatibility](docs/USER-KIT-SAFETY.md)

## Verified result

The physical result applies to **one Lenovo V330-14ARR, DLMVA platform, InsydeH2O 3ECN38WW, AMD Ryzen 3 2200U (Raven Ridge) with Vega 3 and Radeon 540**.

| Measurement | Original | At the 512 MiB milestone |
| --- | ---: | ---: |
| Linux usable RAM (`MemTotal`) | 5,964,100 KiB | 7,510,300 KiB |
| Vega reserved memory | 2048 MiB | 512 MiB |
| Radeon 540 dedicated VRAM | 2048 MiB | 2048 MiB |

Linux gained **1,546,200 KiB (1509.96 MiB, 25.93%)**. Both GPUs remained available through AMDGPU, and the internal panel, HDMI reconnection, one tested suspend/resume cycle and trackpad worked. The milestone covers observed function on this unit. Sustained Radeon performance remained variable, and there is no matched pre-change gameplay dataset or cross-model compatibility evidence. [Hardware measurements and limitations](research/lenovo-v330-14arr/RESULTS.md).

## For developers and researchers

### Approach and tools

The investigation combined offline firmware analysis, native protocol mocks, QEMU/OVMF with synthetic HII packages, and narrowly scoped observations on the Lenovo. HII is UEFI's Human Interface Infrastructure. A FormSet groups setup forms, and IFR is the binary representation of the forms.

| Tool | Operation |
| --- | --- |
| `cbs-list.efi` | Enumerates HII lists with forms and matches the known CBS publisher path. Its printed FormSet GUID is an offline reference. |
| `cbs-formset.efi` | Exports a single candidate HII list into memory and checks its IFR FormSet GUID. Firmware notifications can run during an export. |
| `cbs-viewer.efi` | Validates the same live FormSet before asking the firmware's native browser to display it. The firmware can run callbacks and offer to save configuration. |

The owner used the native firmware interface to change UMA. The BIOS image was never replaced. Native saving can still write firmware-managed persistent storage, and the experiment did not establish all internal writes or an end-to-end recovery method after a failed POST. A native browser is an editable firmware interface. **Use the virtual validation workflow as the starting point.** [Methodology and evidence](research/lenovo-v330-14arr/RESULTS.md), [Safety and recovery limits](docs/RESEARCH-SAFETY.md).

### Build and validate

Use x86-64 Linux with GNU Make, GCC and GNU binutils. The byte-for-byte reference uses **GCC 13.3.0** and **GNU binutils 2.42**. For the native tests, install the C development headers and matching AddressSanitizer and UndefinedBehaviorSanitizer runtimes. For QEMU testing, also install Python 3.9 or later, mtools, QEMU x86-64 and matching split 4 MiB x64 OVMF images. On Ubuntu these are provided by packages such as `build-essential`, `python3`, `mtools`, `qemu-system-x86` and `ovmf`.

Run from the source root.

```sh
make verify verify-formset verify-viewer
make test test-formset test-viewer
make test-ovmf test-formset-ovmf test-viewer-ovmf
```

The first command builds all three EFI applications and checks their SHA-256 manifests. The second exercises native tests with ASan and UBSan. The third runs isolated OVMF guests, one at a time, with no networking or physical device passthrough. Generated files and transcripts stay in `build/`. Set `OVMF_CODE` and `OVMF_VARS` if the matching images are installed elsewhere. The exact environment, image hashes and expected coverage are in the [reproducibility record](docs/REPRODUCIBILITY.md).

## Project status

The unit-specific 512 MiB hardware investigation and the scoped follow-up are complete. The source distribution supports research and virtual validation. The separate user kit carries the same historical EFI images and firmware safety guidance. See the [architecture decisions](docs/DECISIONS.md), the [Spanish learning guide](docs/LEARNING.md), the [changelog](CHANGELOG.md) and the [release notes](docs/RELEASE-NOTES.md).

## License

RavenUMA's original code, corresponding EFI executables and documentation are distributed under the [MIT License](LICENSE). External tools and vendor materials retain their own terms. [Provenance and license review](docs/PROVENANCE.md), [Binary notices](docs/BINARY-NOTICES.md).

## Acknowledgments

OpenAI Codex and ChatGPT assisted with research, implementation, documentation and technical review. The records distinguish the owner's physical tests from agent-assisted preparation and analysis.
