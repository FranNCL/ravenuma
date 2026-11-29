# Experimental binary distribution notices

The kit contains exact historical RavenUMA builds of three original x86-64 EFI applications. They were compiled freestanding with GCC 13.3.0, linked directly with GNU ld using one project object per application, then converted using GNU objcopy. The linker inputs contain no standard runtime startup objects or libraries. The intermediate ELFs had no undefined symbols or dynamic dependencies, and the PE images have empty import and certificate directories. The binaries use firmware services provided by the running system through UEFI. They contain protocol layouts and configuration identifiers, with no embedded OEM firmware module or OEM IFR payload.

The package has no GCC or sanitizer runtime, standard C library, GNU-EFI or EDK II headers, QEMU, OVMF, Python, mtools, test fixtures, vendor firmware, or proprietary binaries. These tools have their own terms when separately obtained. The GCC invocation does not itself set the license for the project's own output. This review is based on the available build provenance and the actual packaged binaries. [GNU GPL FAQ on build tools](https://www.gnu.org/licenses/gpl-faq.html#CanIUseGPLToolsForNF), [GCC Runtime Library Exception](https://www.gnu.org/licenses/gcc-exception-3.1.html).

The original RavenUMA source, corresponding compiled EFI applications and original documentation are distributed under the [MIT License](../LICENSE). The complete license and copyright notice accompany both packages. External software and vendor materials retain their own terms.

## Resumen en español

El kit contiene tres aplicaciones EFI de RavenUMA compiladas a partir de sus fuentes históricas. El enlace usa objetos del proyecto y los binarios no redistribuyen módulos de firmware OEM. La [licencia MIT](../LICENSE) cubre las fuentes, sus ejecutables y la documentación originales. Las dependencias externas y los materiales de terceros conservan sus propias condiciones.
