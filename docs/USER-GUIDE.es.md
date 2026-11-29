# RavenUMA v0.1.0 — guía experimental para usuarios

**Un cambio en la configuración del firmware puede impedir que la notebook complete el POST. El proyecto no demostró cómo recuperarla en ese caso.** Se probó una sola unidad física. Que coincidan el modelo, el firmware y los diagnósticos permite comparar con esa unidad, pero no garantiza la seguridad. Podés detenerte después de los diagnósticos o salir de CBS sin guardar. Leé primero las [advertencias de seguridad y compatibilidad](USER-KIT-SAFETY.md).

## 1. Identificá el equipo y registrá el estado inicial

El equipo probado fue un **Lenovo V330-14ARR (tipo 81B1), plataforma DLMVA, InsydeH2O 3ECN38WW (V3.05), AMD Ryzen 3 2200U con Vega 3 y Radeon 540**. RavenUMA identifica AMD CBS y puede abrir su navegador nativo. El propietario usó ese navegador para reducir la reserva de Vega de 2048 a 1024 y después a 512 MiB. Linux recuperó 1509,96 MiB de RAM utilizable (25,93 %). Radeon conservó 2048 MiB de VRAM dedicada y los gráficos híbridos funcionaron. El rendimiento sostenido de Radeon sigue sin calificación completa.

Consultá el modelo y la versión en la pantalla de información del firmware habitual o desde Linux. Estos comandos de Linux solo consultan el estado. En el equipo probado la versión se mostró como `3ECN38WW(V3.05)`.

```sh
grep -H . /sys/class/dmi/id/product_name /sys/class/dmi/id/product_version \
  /sys/class/dmi/id/board_name /sys/class/dmi/id/bios_version
lspci -nnk | grep -Ei -A3 'VGA compatible controller|3D controller|display controller'
mokutil --sb-state
```

En la notebook probada, `product_name` era `81B1`, `product_version` era `Lenovo V330-14ARR` y `board_name` mostraba el nombre genérico `LNVNB161216`. Ese último dato no confirma DLMVA por sí solo. DLMVA identifica la familia 3ECN38WW en el paquete original de Lenovo. Los diagnósticos verifican el publicador y el FormSet en vivo de ese perfil. Detenete si hay dudas sobre el modelo, la versión, las dos GPU o la plataforma.

Los ejecutables carecen de firma. El equipo probado tenía **Secure Boot desactivado y Setup Mode activo**. Si el estado difiere, no es claro o el firmware rechaza el archivo, detenete y conservá tu política de seguridad. Secure Boot protege la cadena de arranque. Cambiarlo puede afectar el acceso al sistema y sus opciones de recuperación. Esta guía no incluye pasos para cambiarlo.

Conectá el cargador, guardá el trabajo y verificá un respaldo externo de los archivos irremplazables. Tené esta guía a mano en otro dispositivo y utilizá el panel interno. Posponé el ensayo si hay una actualización de firmware pendiente o el equipo ya presenta fallos de arranque o gráficos. Registrá las opciones de arranque y el estado de seguridad. Conservá en privado las mediciones de la sección 6 y el estado de `Setup`, `AmdSetup` y `AMD_PBS_SETUP` si es accesible. Ese registro sirve para comparar. Si no podés verificarlo, detenete antes de guardar.

El procedimiento completo se validó desde Linux en la unidad probada. Los ejemplos de PowerShell sirven únicamente para verificar hashes.

## 2. Descargá, verificá y prepará el pendrive

1. En la sección **Releases** del proyecto en GitHub, elegí la versión preliminar `v0.1.0`. Descargá `ravenuma-v0.1.0-user-kit.zip` y el archivo `SHA256SUMS` de la publicación. En Linux, ejecutá `sha256sum ravenuma-v0.1.0-user-kit.zip` desde la carpeta de descargas y compará los 64 caracteres hexadecimales con la entrada del ZIP en el manifiesto. En PowerShell de Windows, la consulta equivalente es `Get-FileHash .\ravenuma-v0.1.0-user-kit.zip -Algorithm SHA256`. Detenete si hay alguna diferencia.
2. Extraé el ZIP en la computadora. Dentro de la carpeta extraída, ejecutá `sha256sum -c SHA256SUMS` en Linux. En PowerShell, usá `Get-FileHash .\efi\cbs-list.efi -Algorithm SHA256` para cada uno de los tres archivos y compará con el manifiesto del kit. Continuá solo si coinciden los tres.
3. Usá un pendrive de arranque conocido con una partición FAT32 sana y legible por UEFI x64. Identificalo por capacidad y modelo con la utilidad de discos y verificá el contenido y su respaldo. Preferí un medio dedicado. Si no es apto o el sistema de archivos presenta errores, elegí otro que ya sea apto. Conservá los archivos, las particiones y los discos internos. Si el pendrive ya tiene un `EFI/BOOT/BOOTX64.EFI` de otro sistema, usá uno distinto para preservar ese cargador.
4. En la partición del pendrive creá `EFI/BOOT` si hace falta. Copiá allí **un solo** archivo de la carpeta `efi/` del kit y poné a la copia el nombre **`BOOTX64.EFI`**. Empezá con `cbs-list.efi`. Compará el SHA-256 del archivo instalado con la entrada del manifiesto para esa herramienta. Expulsá o desmontá el volumen de forma segura y dejá el pendrive conectado. Para cambiar de etapa, volvé al sistema operativo y reemplazá únicamente la copia de RavenUMA que verificaste. Volvé a comprobar su SHA-256. [Ruta UEFI para medios extraíbles](https://uefi.org/specs/UEFI/2.11/03_Boot_Manager.html#removable-media-boot-behavior).

## 3. Ejecutá los dos diagnósticos por separado

En cada etapa, reiniciá manualmente, presioná **F12** al arrancar y seleccioná una sola vez **EFI USB Device** para el pendrive verificado. En la unidad probada decía **EFI USB Device (SanDisk)**. Conservá el orden de arranque. Si la entrada no aparece, es ambigua o el firmware rechaza el archivo, detenete y volvé al sistema operativo habitual si está disponible. Fotografiá el resultado y dejá que la aplicación retorne al firmware. Revisá el estado de arranque y seguridad antes de avanzar. En la unidad probada el firmware mantuvo una entrada USB adicional fuera de `BootOrder`. Revisá cualquier cambio persistente en tu equipo.

| Etapa | Archivo copiado a `EFI/BOOT/BOOTX64.EFI` | Qué verificar |
| --- | --- | --- |
| 1 — publicador | `efi/cbs-list.efi` | Una sola coincidencia y cero listas sin ruta de publicador inspeccionable. La ejecución observada mostró cinco listas con formularios y el índice 1. El total y el índice describen ese arranque. El GUID impreso es la referencia obtenida fuera de línea. El resultado permanece visible 12 segundos. |
| 2 — FormSet en vivo | `efi/cbs-formset.efi` | Un solo candidato y cero publicadores sin resolver. Buscá `FORMSET: Confirmed B04535E3-3004-4946-9EB7-149428983053.` Los recuentos observados fueron `5/1/0` y `1/1/1`. El resultado permanece visible unos dos segundos. |

Si falta un resultado, es ambiguo, difiere de forma inesperada o aparece un error, detenete antes de usar el visor. La exportación de FormSet puede ejecutar notificaciones del firmware. Un resultado positivo confirma la interfaz. La seguridad de una modificación sigue sin demostrarse.

## 4. Abrí el navegador nativo y salí una vez sin guardar

Prepará `efi/cbs-viewer.efi` con el mismo procedimiento de un archivo y elegí el pendrive por F12. El visor vuelve a verificar el FormSet y muestra `VIEWER: Verified AMD CBS. Calling SendForm for page 0x7000.` antes de abrir AMD CBS. En esta primera visualización, entrá solo a **NBIO Common Options → GFX Configuration**, registrá los campos visibles y salí con **Esc** si la interfaz lo identifica claramente como salida. Si aparece un aviso, usá una opción inequívoca de cancelar o descartar cuando exista. Fotografiá cualquier pantalla inesperada o ambigua y detenete antes de confirmar. El navegador puede ejecutar callbacks aun durante la visualización.

En la visualización observada aparecieron `VIEWER: SendForm status 0x0000000000000000`, `VIEWER: ActionRequest 0` y `VIEWER: Returning to caller.` El estado final permanece visible unos dos segundos. Revisá el estado inicial y las dos GPU desde el sistema operativo antes de considerar un guardado. El estado cero indica el resultado de la llamada al navegador.

## 5. Aplicá los cambios en la secuencia probada

**Aceptación antes de cada guardado.** Confirmá los valores iniciales esperados, el funcionamiento de las pantallas y los gráficos híbridos, el respaldo, el visor correcto y la alimentación estable. Aceptá que un fallo de POST puede dejar el equipo sin una vía de recuperación. Detenete si no podés confirmar estas condiciones o aceptar el riesgo. Conservá **Lenovo Graphic Device = Switchable Graphics**, **HybridGraphics** habilitado en AMD PBS y el adaptador interno como primario. Conservá los demás parámetros.

1. **2048 → 1024 MiB.** La unidad probada partió con el controlador, el modo UMA y el tamaño en `Auto`. Vega reservaba efectivamente 2048 MiB. En **AMD CBS → NBIO Common Options → GFX Configuration**, seleccioná **Forces** en **Integrated Graphics Controller** y después **UMA_SPECIFIED** en **UMA Mode**. Así aparece **UMA Frame Buffer Size**. Elegí **1G** y conservá **UMA Version = Auto**. Registrá los valores visibles. Usá **F10** una sola vez, únicamente si la interfaz lo identifica como **Save and Exit**. Confirmá solo si el mensaje pide inequívocamente guardar y salir. Si es confuso, cancelá si existe una acción clara y detenete. Mantené el cargador conectado y dejá que termine el firmware.
2. **Verificá los 1024 MiB por separado.** Completá la sección 6. El proyecto confirmó la reserva y los gráficos híbridos, y verificó renderizado, panel, HDMI y suspensión/reanudación en el primer hito antes del siguiente cambio. Resolvé cualquier diferencia inesperada antes de decidir si seguís.
3. **1024 → 512 MiB.** Abrí el visor en una sesión separada solo cuando la reserva de 1024 MiB esté aplicada y las comprobaciones hayan pasado. Confirmá **Forces / UMA_SPECIFIED / Auto / 1G** para controlador, modo, versión y tamaño, respectivamente. Cambiá **únicamente UMA Frame Buffer Size** a **512M**. Registrá los cuatro parámetros y repetí una sola vez la acción identificada como **Save and Exit**. Volvé a completar la sección 6.

La secuencia validada fue **2048 → 1024 → 512 MiB**. El salto directo de 2048 a 512 MiB quedó sin probar. **512 MiB es el mínimo cubierto por esta guía.**

## 6. Verificá después del guardado y de la inicialización

En los guardados observados apareció `ActionRequest 1`, seguido de `Reset requested by browser; returning to firmware.` El navegador solicitó reiniciar y el visor devolvió el control al firmware. El visor no reinició el equipo por sí mismo. Linux pudo arrancar con el valor nuevo persistido y la reserva anterior todavía activa. Un nuevo arranque de Linux por sí solo no acredita otro POST después de guardar.

1. Registrá el resultado del visor y si observaste un segundo arranque de la plataforma. En Linux, compará la configuración y el estado de arranque previamente registrados. Si el cambio persistió, Vega todavía informa la reserva anterior y no hay diferencias inexplicadas ni errores, la secuencia observada utilizó **un único reinicio manual normal a Linux**, sin F12 ni otro guardado. Si ya hubo otro POST automático y se aplicó el cambio, verificá directamente. Detenete si el firmware solicita una acción inesperada o la reserva sigue siendo incorrecta después de ese único reinicio normal.
2. Compará **MemTotal** y ambas GPU con el estado inicial. Usá `grep '^MemTotal:' /proc/meminfo` y la consulta PCI de la sección 1. Ambas GPU deberían usar `amdgpu`. Buscá cada dirección PCI con `lspci -Dnn` y leé `/sys/bus/pci/devices/<dirección-PCI>/mem_info_vram_total`, expresado en bytes. En esta configuración, Vega se identifica por `1002:15dd` y Radeon 540 por `1002:699f`.

   | Hito observado | MemTotal de Linux | Vega | Radeon 540 |
   | --- | ---: | ---: | ---: |
   | Original | 5.964.100 KiB | 2048 MiB | 2048 MiB |
   | 1G aplicado | 6.994.204 KiB | 1024 MiB | 2048 MiB |
   | 512M aplicado | 7.510.300 KiB | 512 MiB | 2048 MiB |

   MemTotal puede variar con el kernel y el mapa de memoria reservada. Para Vega, las cifras en bytes son 2.147.483.648, 1.073.741.824 y 536.870.912 en ese orden. Para Radeon se observaron 2.147.483.648 bytes en todos los hitos.
3. Verificá el panel interno, HDMI y su reconexión. Comprobá renderizado acelerado con ambas GPU y revisá el journal del kernel del arranque actual. Si probás suspensión/reanudación, guardá primero tu trabajo y revisá las pantallas y el trackpad al volver. Detenete si falta una GPU, falla una salida, hay bloqueos, reinicios de GPU o timeouts de los anillos. Un estado `EFI_SUCCESS` y las mediciones de Linux no verifican el contenido de APCB.
4. Revisá en privado las diferencias persistentes. El primer guardado modificó también un byte separado de Combo CBS en `AmdSetup`, de `FE → 01`. Registralo como observación de aquella prueba. Ante cualquier diferencia inexplicada o lectura incompleta, detenete y revisala antes de guardar o probar de nuevo. `BootCurrent` en Linux es volátil y se revisa aparte de las entradas persistentes.

## 7. Restauración condicionada

**Si no hay POST o no podés entrar por F12 al mismo AMD CBS, detenete.** Registrá lo último que muestra el equipo. Evitá cortar la alimentación durante operaciones del firmware, probar teclas a ciegas, repetir intentos o usar imágenes de recuperación sin validar.

Si POST, F12 y el mismo navegador nativo siguen funcionando, se propuso volver de forma limitada al estado anterior. Estas vías de restauración **no se demostraron** en el proyecto. Revisá y aceptá el riesgo de otro guardado antes de hacerlo.

- **De 512M al hito de 1G.** Confirmá el estado esperado de 512M y cambiá solo **UMA Frame Buffer Size** a **1G**. Conservá Forces, UMA_SPECIFIED y UMA Version Auto.
- **Del hito de 1G hacia el estado original.** Restaurá **UMA Frame Buffer Size = Auto primero**, **UMA Mode = Auto segundo** y **Integrated Graphics Controller = Auto al final**. Verificá cada valor mientras siga visible. Al salir del modo correspondiente pueden desaparecer los selectores. Conservá la configuración híbrida independiente.

Detenete si difieren los valores iniciales, los selectores o la confirmación. Aplicá la misma regla de un único **Save and Exit** explícito y verificá el siguiente POST y el estado de Linux según la sección 6. Restaurar un campo de CBS no garantiza restaurar exactamente APCB.

## 8. Consultas opcionales de referencia en Linux

Con Linux iniciado, `sudo efibootmgr -v` lista las opciones de arranque, `BootOrder`, `BootCurrent` y `BootNext` si está definido. Guardá esa salida en privado antes y después de cada etapa. Detenete antes de arrancar una herramienta si hay un `BootNext` o una actualización de firmware pendiente. Este comando también permite registrar en privado la huella de las variables de configuración. Antes de continuar, compará los bytes de cualquier registro modificado con tu propia referencia. Dos hashes por sí solos no identifican qué campo cambió. Pedí ayuda si no podés completar esa comprobación.

```sh
sudo sha256sum /sys/firmware/efi/efivars/Setup-* \
  /sys/firmware/efi/efivars/AmdSetup-* /sys/firmware/efi/efivars/AMD_PBS_SETUP-*
```

En el **firmware exacto de la prueba**, estos comandos de solo lectura consultan los cuatro campos de UMA. Cada comando requiere que haya un solo archivo `AmdSetup` coincidente. Los offsets incluyen los cuatro bytes de atributos de efivarfs.

```sh
sudo od -An -tx1 -j 186 -N 3 /sys/firmware/efi/efivars/AmdSetup-*
sudo od -An -tx1 -j 190 -N 4 /sys/firmware/efi/efivars/AmdSetup-*
```

La primera línea mostró originalmente `0f 0f 0f` y después de ambos guardados, `02 01 0f`. La segunda mostró `ff ff ff ff` en Auto, `00 04 00 00` en 1G y `00 02 00 00` en 512M. Estos campos verifican la selección guardada. La reserva efectiva se comprueba por separado, según la sección 6. En un escritorio Linux con Mesa, `glxinfo -B` muestra el renderizador OpenGL actual y `DRI_PRIME=pci-0000_01_00_0 glxinfo -B` selecciona la dirección PCI de Radeon observada en el estudio. Usá esa dirección solo si `lspci -Dnn` ubica allí tu Radeon. Comprobá ambos renderizadores y una imagen real en las pantallas antes de continuar.

[English](USER-GUIDE.en.md) · [Seguridad y compatibilidad](USER-KIT-SAFETY.md) · [Avisos de licencia de los binarios](BINARY-NOTICES.md)
