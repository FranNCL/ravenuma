# Provenance and licensing

| Material | Origin and distribution boundary |
| --- | --- |
| RavenUMA application sources and linker script | Project-authored implementations of the UEFI calls used in the investigation. The original enumerator source and linker script match the earlier validated project artifact byte for byte. The FormSet checker and viewer were developed separately for this project. |
| Host tests, virtual fixtures and runners | Project-authored mocks, independent scripts and synthetic HII data. The initial native and OVMF fixtures match the earlier validated project artifact. Later fixtures construct artificial package lists and callbacks. They do not contain OEM modules or exported OEM IFR. |
| UEFI interface references | The source uses C standard headers and locally defined subsets of protocol layouts, GUIDs and constants. The GUIDs identify protocols or a firmware publisher and FormSet. The reviewed release tree contains no imported EDK II or GNU-EFI headers. [UEFI HII protocols](https://uefi.org/specs/UEFI/2.11/34_HII_Protocols.html), [UEFI Form Browser](https://uefi.org/specs/UEFI/2.10/35_HII_Configuration_Processing_and_Browser_Protocol.html). |
| Build and validation dependencies | The EFI files use a freestanding compile and direct linker invocation. The host test executables link local sanitizer and C runtimes. See the external dependency notices below. |
| Lenovo, AMD and Insyde material | Official firmware was analyzed locally. The distributed text reports technical observations. Firmware images, extracted drivers, full disassemblies, screenshots, UEFI variable dumps and private transcripts stay outside the source distribution. Model and vendor names identify the tested hardware and published interfaces. |

## External dependency notices

The tested Ubuntu packages supply their notices in `/usr/share/doc/<package>/copyright`. This review uses those notices to distinguish the following dependency groups.

- **GCC, GNU binutils and GNU Make** are independently installed GPL-3.0-or-later build tools. The C headers used by the build are supplied by the system toolchain. GCC's library exception applies according to the notices on the relevant files. [GNU GPL FAQ on build tools](https://www.gnu.org/licenses/gpl-faq.html#CanIUseGPLToolsForNF), [GCC runtime exception](https://gcc.gnu.org/onlinedocs/libstdc%2B%2B/manual/license.html).
- **GNU C Library and GCC sanitizer packages** are used by the host test executables. GNU libc is primarily LGPL-2.1-or-later. The compiler's sanitizer packages carry component notices. Those host runtime binaries are outside the release archive.
- **Python and mtools** execute the local test runners. The runners use Python's standard library. Python is distributed under PSF License Version 2 with separate notices for incorporated components. The tested Ubuntu mtools package identifies GPL version 3 for the tools and GFDL 1.1 for its documentation. Neither is bundled. [Python licensing](https://docs.python.org/3/license.html).
- **QEMU and OVMF** are independently installed virtual test dependencies. QEMU is primarily GPL version 2 and EDK II primarily BSD-2-Clause-Patent, with component-specific terms in each distribution. Neither archive includes an emulator or OEM firmware image. [QEMU license](https://www.qemu.org/docs/master/about/license.html), [EDK II license](https://raw.githubusercontent.com/tianocore/edk2/edk2-stable202402/License.txt).

The separate kit includes the three exact prebuilt EFI applications. Their freestanding link and image checks are recorded in the [binary notices](BINARY-NOTICES.md).

## RavenUMA license

The original RavenUMA code, corresponding compiled EFI applications and original documentation are licensed under [MIT](../LICENSE). Copies and substantial portions retain the license and copyright notices. External packages and vendor materials remain under their respective terms. [MIT terms](https://opensource.org/license/mit).
