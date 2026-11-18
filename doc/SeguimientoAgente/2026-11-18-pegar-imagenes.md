# Imágenes del portapapeles

Abierto el 18/11/2026. El atajo estándar de pegado debe colocar una imagen en la página visible y permitir guardarla en el PDF. En un campo de texto se conserva el pegado de texto.

La [vista](../../src/trazo-0.7.1/src/Main.qml) calcula el centro visible de la página y el [backend](../../src/trazo-0.7.1/src/backend.cpp) incrusta la imagen como sello PDF. La conversión ocurre cuando se invoca el pegado. Se conserva la proporción de la imagen y el raster utiliza el mismo flujo que las demás anotaciones.

## Verificación

Las [pruebas de portapapeles](../../src/trazo-0.7.1/tests/trazo_tests.cpp) ejercitan el atajo estándar, la selección de página, el pegado de texto dentro del editor y una imagen transparente sobre páginas vertical y girada. Comprueban colores renderizados, deshacer, rehacer y la reapertura del archivo.

La resolución de inserción se limita a 240 ppp según el tamaño físico de la anotación y a 3072 píxeles en su lado mayor. Cualquier reducción mantiene la proporción. Al ampliar mucho una captura reducida se podrá ver ese límite de detalle.

En este equipo se ejecutaron tres pares de procesos Qt offscreen con una página A4 en blanco. Cada proceso guardó el PDF y renderizó 16 regiones de 900 píxeles de ancho desplazadas verticalmente. Se descartó la primera región y se tomó la mediana de las demás y de las tres ejecuciones. La captura sintética de 2560 × 1440 contenía una cabecera y 80 líneas de texto.

| Medida | Página vacía | Página con captura |
|---|---:|---:|
| Tiempo de pegar | — | 12,0 ms |
| Render por región | 0,58 ms | 7,60 ms |
| Pico de memoria del proceso, incluido el portapapeles | 46,5 MiB | 115,5 MiB |
| PDF guardado | 595 bytes | 269 506 bytes |

Estas cifras describen una captura y una página concretas. El instrumento llamó a `pasteClipboardImage` sobre la imagen de Qt y a `previewRegion` sobre la página. El tiempo del render excluye la presentación en pantalla.
