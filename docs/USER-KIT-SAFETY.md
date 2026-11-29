# Safety and compatibility · Seguridad y compatibilidad

## English

**Firmware configuration can make the machine fail POST. No recovery method was demonstrated for that case.**

- Physical evidence covers one Lenovo V330-14ARR (81B1), DLMVA, InsydeH2O 3ECN38WW (V3.05), Ryzen 3 2200U, Vega 3 and Radeon 540. A matching model or positive diagnostic provides no assurance for another unit.
- The three EFI images are unsigned. The tested state was Secure Boot disabled and Setup Mode active. If your state differs, is unclear or the firmware refuses the image, stop and retain your boot security policy.
- The enumerator queries the firmware. A targeted HII export can invoke notification handlers. The viewer opens an editable browser that can invoke callbacks and cause persistent writes, including through the native save action. Guest guards used in QEMU do not exist on physical hardware.
- The experimental changes used the native settings browser with the original BIOS image. They can still update firmware-managed settings. The contents and exact reversibility of APCB are unverified. A working native fallback requires a functioning POST, F12 and the same CBS browser.
- Before every save, confirm independent backups, AC power, expected values, both GPUs and the current boot state. Decide whether you accept a potentially unrecoverable failure. Stop on unexpected results or prompts. Both GPUs were functional on the tested unit; sustained Radeon performance remains unqualified.
- Only 2048 → 1024 → 512 MiB was tested. Complete the post-POST checks for the first milestone before considering the second.

[Read the English guide](USER-GUIDE.en.md).

## Español

**Una configuración de firmware puede impedir el POST. No se demostró cómo recuperar el equipo en ese caso.**

- La evidencia física corresponde a un solo Lenovo V330-14ARR (81B1), DLMVA, InsydeH2O 3ECN38WW (V3.05), Ryzen 3 2200U, Vega 3 y Radeon 540. Un modelo coincidente o un diagnóstico positivo no garantizan el resultado en otra unidad.
- Las tres imágenes EFI carecen de firma. En la unidad probada, Secure Boot estaba desactivado y Setup Mode activo. Detenete si el estado difiere, es incierto o el firmware rechaza el archivo. Conservá la política de seguridad de arranque.
- El enumerador consulta al firmware. La exportación HII dirigida puede activar notificaciones. El visor abre un navegador editable capaz de ejecutar callbacks y producir escrituras persistentes, incluso al usar el guardado nativo. Los controles usados en QEMU no existen en el equipo físico.
- Los cambios experimentales se hicieron en el navegador de configuración nativo con la imagen original de BIOS. Pueden actualizar configuraciones administradas por el firmware. El contenido y la reversibilidad exacta de APCB quedaron sin verificar. Una posible restauración nativa requiere POST, F12 y acceso al mismo navegador CBS.
- Antes de cada guardado, confirmá respaldos independientes, alimentación, valores esperados, ambas GPU y estado de arranque. Decidí si aceptás un fallo potencialmente irrecuperable. Detenete ante resultados o mensajes inesperados. Ambas GPU funcionaron en la unidad probada y su uso no acreditó el rendimiento sostenido de Radeon.
- Solo se probó **2048 → 1024 → 512 MiB**. Completá las verificaciones posteriores al POST del primer hito antes de considerar el segundo.

[Leé la guía en español](USER-GUIDE.es.md).
