# Reproducibility and test coverage

The publication review rebuilt all three applications from a clean copy of the proposed source distribution. The SHA-256 values matched the existing laboratory manifests. Each file is a PE32+ x64 EFI application with an empty import directory, built using a freestanding C compile and direct linker invocation.

| Output | Bytes | SHA-256 manifest |
| --- | ---: | --- |
| `build/cbs-list.efi` | 4608 | [SHA256SUMS](../SHA256SUMS) |
| `build/cbs-formset.efi` | 7168 | [SHA256SUMS.formset](../SHA256SUMS.formset) |
| `build/cbs-viewer.efi` | 7680 | [SHA256SUMS.viewer](../SHA256SUMS.viewer) |

The reproduction used x86-64 Ubuntu, GCC 13.3.0 (`13.3.0-6ubuntu2~24.04.1`), GNU binutils 2.42 (`2.42-4ubuntu2.10`), GNU Make 4.3 and Python 3.12.3. Integration used QEMU 8.2.2, Ubuntu OVMF `2024.02-2ubuntu0.10` and mtools `4.0.43-1build1`. For exact binary comparison, match the reference GNU toolchain. A different OVMF build may change callback counts or console behavior.

| OVMF file | Bytes | SHA-256 |
| --- | ---: | --- |
| `OVMF_CODE_4M.fd` | 3653632 | `ad23261d43116abc3747d59a7837fbf578c9586a8993f4eeba064cd07eccb083` |
| `OVMF_VARS_4M.fd` | 540672 | `5d2ac383371b408398accee7ec27c8c09ea5b74a0de0ceea6513388b15be5d1e` |

Use trusted matching distribution files and see the commands in the [README](../README.md). Ubuntu commonly installs them under `/usr/share/OVMF/`. Override both paths together if needed. The runners accept ordinary files of the expected size. Use only the virtual firmware and disposable test media described here.

## Native and virtual checks

- **Enumerator** — All 15 native mock cases passed, including multiple lists, missing or unresolved owners, malformed counts and null success replies. Two OVMF guests verified the baseline, a synthetic matching publisher, an unresolved owner, guarded calls and return to the firmware UI.
- **FormSet checker** — 25 native protocol cases passed, plus parser tests for truncation and all 256 IFR opcode length/scope values. Stock OVMF and nine fixture cases verified directed export, matching and ambiguous IFR, a synthetic export notification and guarded calls. The callback attempting writes is an explicit fixture case.
- **Viewer** — All 19 native scenarios passed. Seven OVMF cases tested absence, incorrect GUID, ambiguity, navigation, an open hook, a synthetic apply, and forwarding a reset request back to firmware without a direct reset. The real OVMF browser consumed synthetic HII forms under instrumentation.

Native tests run under AddressSanitizer and UndefinedBehaviorSanitizer, with leak detection disabled by the test targets. The QEMU runners use TCG with one vCPU and 128 MiB of guest RAM. They create temporary FAT images, copy virtual VARS, and open the virtual disk and both pflash files read-only. The VARS copy is compared byte for byte after each guest run. The guests have no networking, shared folders, physical USB, physical disk or access to host UEFI variables. The tests are independent of the BIOS on the development host.

Host mocks and OVMF establish application behavior within the covered cases. The synthetic cases cannot exercise the Lenovo's proprietary callbacks and do not establish firmware safety or compatibility. The earlier physical observations are documented separately. [Device results](../research/lenovo-v330-14arr/RESULTS.md), [QEMU system options](https://www.qemu.org/docs/master/system/qemu-manpage.html).
