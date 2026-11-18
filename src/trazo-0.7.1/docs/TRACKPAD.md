# Trackpad físico en Wayland — 14 de noviembre de 2026

Se probó con el usuario el ELAN06D8:00 04F3:3195 Touchpad, Qt 6.12 y Hyprland.
El PDF se copió a un directorio temporal para las pruebas. Los registros contienen
los eventos entregados a esa ventana y sus fotogramas, no el contenido del PDF.

## Diagnóstico y correcciones

La captura inicial tiene 306 eventos de rueda, con 20 finales correspondientes
a 10 gestos. Qt entrega repetido el paquete final sin desplazamiento. Trazo
calculaba la velocidad con el primero y emitía velocidad cero con el segundo,
que detenía inmediatamente la inercia recién iniciada. Los desplazamientos
observados tras levantar los dedos quedaban en cero.

La nueva terminación es idempotente. En la segunda captura hay 16 paquetes
finales y solo ocho señales de terminación. Tras los siete gestos verticales,
la vista continúa aproximadamente entre 54 y 114 píxeles, antes de la ampliación
de sensibilidad. El usuario confirmó que se sentía más suave.

Los paquetes precisos se acumulan y se aplican en `QQuickItem::updatePolish()`,
en el hilo de interfaz antes de sincronizar la escena. Así se conserva toda la
suma de desplazamientos y el producto de factores de zoom, con una actualización
por fotograma. Funciona sin animaciones activas y en ambos bucles de render.
El último paquete se aplica al terminar el gesto, aunque el puntero haya salido
del visor. El componente de movimiento inicial de un pellizco queda descartado
cuando el mismo grupo de eventos se reconoce como zoom.

La sensibilidad inicial pasa de 1× a 3× para los paquetes precisos, con el mismo
factor para la inercia. La referencia utiliza la configuración del lector.
`set_scroll_speed 1` permite volver a la distancia de los paquetes originales;
`set_scroll_speed 3` es el valor inicial.

## Ajuste de este equipo

`~/.config/hypr/input.lua` tenía `input.touchpad.scroll_factor = 0.1`.
Después de la prueba a 3×, el usuario pidió todavía más avance. Se añadió:

```lua
o.window("trazo", { scroll_touchpad = 0.2 })
```

Esta regla sustituye el factor global solo para las ventanas de Trazo. La distancia
resultante es aproximadamente seis veces la original: factor 2 en Hyprland y
factor 3 en el lector. Aumentar los deltas antes de Qt reduce la importancia de su
redondeo a píxeles en movimientos pequeños. Las demás aplicaciones conservan su
configuración. Se guardó `input.lua.bak-20261114-trazo`, se ejecutó `hyprctl reload`
y `hyprctl configerrors` no devolvió errores. La regla es un ajuste local del equipo;
no se instala desde el código del proyecto.

La regla está respaldada por la [documentación de Hyprland](https://wiki.hypr.land/configuring/core/rules/window-rules/).
La [implementación de Qt para Wayland](https://github.com/qt/qtbase/blob/dev/src/plugins/platforms/wayland/qwaylandinputdevice.cpp)
acumula el error de redondeo de los paquetes precisos, de modo que la app conserva
la clasificación de gesto incluso en los paquetes de cero píxeles.

## Reconocimiento inicial de los dedos

El usuario observó que algunos intentos de scroll mueven el cursor, especialmente
cuando apoya los dedos en momentos diferentes. También lo observa ocasionalmente
en otras aplicaciones. Esto apunta al reconocimiento anterior al lector, pero
las capturas realizadas no permiten atribuirlo con certeza al controlador ni
confirmar que el segundo dedo se clasificara como pulgar o como arrastre.

libinput permite la secuencia de un dedo y luego el segundo; no exige simultaneidad
exacta. Su clasificación de contactos y sus umbrales deciden cuándo empiezan los
eventos de scroll. Véanse [gestos](https://wayland.freedesktop.org/libinput/doc/latest/gestures.html)
y [scroll de dos dedos](https://wayland.freedesktop.org/libinput/doc/latest/scrolling).
No se ha introducido una espera artificial en el puntero ni cambiado el controlador.
Si persiste, requiere una captura de contactos a nivel de libinput para precisar
la causa; el lector no recibe la posición de cada dedo en los eventos de rueda.

## Verificación

- El caso de `ScrollEnd` duplicado falla con el código anterior y pasa con el nuevo.
- `trackpadFramePackets` verifica suma exacta de ambos ejes, factores de pellizco,
  terminación duplicada, puntero fuera de la superficie y aplicación sin otra animación.
- Las pruebas de QML comprueban la sensibilidad 3×, el anclaje del zoom, el scroll
  lateral, la parada con un gesto nuevo y la referencia con igual sensibilidad.
- Pasan 27 comprobaciones en la suite completa y con AddressSanitizer y detección
  de fugas. `trackpadFramePackets` pasa además en Wayland con render nativo.
- El usuario confirmó mayor suavidad tras la corrección de gestos y mayor avance
  con la primera ampliación. El ajuste local posterior vuelve a duplicar el avance.

Las capturas manuales usan secuencias diferentes. Sus tiempos no se presentan como
un benchmark controlado ni como latencia física entrada→pantalla.
Los [resultados y registros](benchmarks/2026-11-14-trackpad/results.json) incluyen
las tres capturas comprimidas y los registros de validación. Las reproducciones
temporales usadas durante el desarrollo no forman parte de estas cifras.
