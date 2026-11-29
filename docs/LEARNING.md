# Guía de aprendizaje

## HII, FormSet e IFR

HII es la infraestructura con la que UEFI publica formularios, cadenas y otros recursos. Un *package list* agrupa recursos registrados por un controlador. Un *FormSet* agrupa formularios y tiene un GUID. IFR es la representación binaria de esos formularios.

En RavenUMA, el enumerador identifica al publicador por su ruta de dispositivo y comprueba que exponga Config Access. El GUID que muestra esa primera herramienta se conocía por el análisis estático. La segunda herramienta exporta una lista concreta y analiza IFR en memoria. Así puede confirmar qué GUID estaba publicado en vivo en ese arranque.

## Leer, mostrar y guardar

La base HII y el navegador son servicios diferentes. Exportar un paquete puede activar una notificación. Mostrar el formulario mediante `SendForm` puede ejecutar callbacks OEM y ofrece una interfaz capaz de guardar cambios. En OVMF, un caso sintético intentó escribir una variable al abrirse. El fixture de laboratorio interceptó ese intento dentro del invitado. Los controles del fixture no existen en la notebook.

Una selección de menú, el valor persistido y la memoria que Linux detecta al arrancar son tres observaciones distintas. Para atribuir el resultado a la reserva UMA, el proyecto comparó `MemTotal`, la reserva de Vega, la memoria dedicada de Radeon y el funcionamiento gráfico antes y después. El cambio efectivo se verificó tras un reinicio normal.

## Qué demuestra cada entorno

Los mocks prueban errores de protocolo, tamaños y casos ambiguos. QEMU/OVMF permite ejecutar aplicaciones EFI y probar servicios UEFI reales con formularios sintéticos. La prueba física confirma el resultado de una unidad y una versión de firmware. El hito funcional tampoco mide estabilidad absoluta ni ofrece una vía de recuperación ante fallo de POST.

[Resultados de la unidad](../research/lenovo-v330-14arr/RESULTS.md), [Reproducibilidad](REPRODUCIBILITY.md), [Referencia UEFI de HII](https://uefi.org/specs/UEFI/2.10/33_Human_Interface_Infrastructure.html).
