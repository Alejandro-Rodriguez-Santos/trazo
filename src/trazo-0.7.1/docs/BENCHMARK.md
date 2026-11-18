# Rendimiento con WarhammerBenchmark.pdf

## Comparación 0.3–0.4

El archivo usado tiene 60 páginas y **20.026.709 bytes** (20,03 MB o 19,10 MiB).
SHA-256 `353baf71b0e075cc60feda8493d9c382f70fbc5b430b94449b2a1a9a630c95ce`.
Los trazos del benchmark se crearon y borraron en memoria.

| Medición | 0.3.0 | 0.4.0 |
|---|---:|---:|
| Abrir hasta el primer raster | 159,8 ms | 141,2 ms |
| Raster de página nueva, mediana | 189,6 ms | 174,2 ms |
| Raster de página nueva, p95 | 336,7 ms | 321,6 ms |
| Desplazar una región con zoom, mediana | 183,0 ms | 68,1 ms |
| Buscar «Warhammer» por primera vez | 116,7 ms | 115,5 ms |
| Repetir la búsqueda con el PDF abierto | 77,6 ms | 13,1 ms |
| Borrar un trazo, p95 del trabajo de CPU | 0,87 ms | 0,49 ms |
| Esperar el raster tras el último borrado | 526,5 ms | 1,2 ms |

Cada columna usa la mediana de tres ejecuciones alternadas de ambas versiones.
Se ejecutó en el mismo Ryzen 5 Pro 7535U con Qt y MuPDF iguales. Los tiempos se
miden en el backend, desde la petición hasta que el raster está disponible,
sin incluir la presentación del compositor ni la latencia del dispositivo.
La medición de página nueva recorre 59 páginas a escala 1,5. La de zoom
recorre 12 regiones parcialmente solapadas de la página 13 a escala 5.
La prueba de goma añade 120 trazos y hace 150 llamadas de borrado.
Ambas versiones devolvieron 34 coincidencias de «Warhammer».

Para repetir la medición con la versión actual, ejecuta desde el proyecto:

```sh
bin/benchmark /ruta/a/WarhammerBenchmark.pdf
```

## Comparación 0.4–0.5, 11 de noviembre de 2026

El archivo actual tiene 60 páginas y **21.097.401 bytes**. Se congeló una copia
para ejecutar ambas versiones sobre los mismos bytes. Su SHA-256 es
`cab22d094e7d1fa264df2d7f22aaf9b79544abe52d27feb04e57503a81eeafc5`.

| Medición | 0.4.0 | 0.5.0 |
|---|---:|---:|
| Abrir hasta el primer raster | 147,8 ms | 151,3 ms |
| Raster de página nueva, mediana | 196,6 ms | 197,3 ms |
| Raster de página nueva, p95 | 359,2 ms | 360,4 ms |
| Desplazar una región con zoom, mediana | 79,0 ms | 79,7 ms |
| Consulta de anotación mientras se rasteriza otra página, mediana | 310,4 ms | <0,1 ms |
| Consulta de anotación mientras se rasteriza otra página, peor caso | 454,3 ms | ≤0,1 ms |

Se alternaron tres ejecuciones de ambas versiones, en el mismo equipo y con las
mismas bibliotecas. La comparación incluye una nueva prueba que lanza ocho renders
a escala 5 y consulta una anotación 10 ms después de iniciar cada render. Es la
consulta que utiliza el cursor para localizar anotaciones. Las cifras de la tabla
son las medianas de las tres ejecuciones, incluido el peor caso de cada ejecución.

En 0.5 el raster utiliza un contexto de MuPDF clonado y listas de dibujo inmutables.
La edición accede al documento mientras el contexto de render compone las imágenes.
La textura de la página se desplaza con el grafo de escena de Qt Quick y los trazos
se pintan en una capa independiente. El scroll interpola el movimiento entre frames.

La carga inicial de páginas y el coste del raster siguen prácticamente iguales.
Queda pendiente reducir ese coste. La mejora medida corresponde a la espera de las
interacciones durante el render. Los eventos de trackpad se validaron en QtTest;
falta contrastar la sensación del desplazamiento con el dispositivo físico.


## Validación de 0.7, 11 de noviembre de 2026

Se repitió el recorrido con el mismo archivo de 21.097.401 bytes: 60 páginas,
34 coincidencias y 120 trazos de prueba borrados, sin modificar el original.
La consulta de anotaciones siguió sin esperar al raster. Esta ejecución es un
control de funcionamiento, no una comparación nueva de velocidad. Los cambios
de scroll de 0.7 se validaron en la interfaz con secuencias de eventos de Qt: los
paquetes continuos sin píxeles no disparan pasos de rueda, el movimiento lateral
se mantiene, la inercia avanza al soltar y un nuevo gesto la detiene.

La última posición se comprobó cerrando antes del temporizador de guardado y
reabriendo en la página 48 de un PDF de 64 páginas, con el mismo zoom y ambos
desplazamientos. La suite completa pasa 21 comprobaciones, también con
AddressSanitizer. Sigue pendiente la validación física del trackpad.


## Optimización del raster, 14 de noviembre de 2026

Comparación de `677b580` (0.7.0) con el render por bandas. Se usó una copia
congelada del mismo PDF de 60 páginas y 21.097.401 bytes, SHA-256
`cab22d094e7d1fa264df2d7f22aaf9b79544abe52d27feb04e57503a81eeafc5`.
Se alternaron tres procesos de cada versión en el mismo Ryzen 5 Pro 7535U,
con Qt 6.12 y MuPDF 1.28.5, sin compilaciones ni pruebas simultáneas.
Cada celda muestra la mediana de las tres ejecuciones.

| Medición | 0.7.0 anterior | Raster por bandas |
|---|---:|---:|
| Abrir hasta el primer raster | 137,9 ms | 93,2 ms |
| Página nueva a escala 1,5, mediana | 174,1 ms | 63,4 ms |
| Página nueva a escala 1,5, p95 | 319,1 ms | 342,5 ms |
| Desplazar una región a escala 5, mediana | 70,6 ms | 69,6 ms |
| Consulta de anotación durante el raster | <0,1 ms | <0,1 ms |
| Pico de memoria residente del proceso | 655,7 MiB | 754,8 MiB |

La mediana por página nueva baja un **63,6 %** y el primer raster un **32,4 %**.
El coste tiene límites: el p95 sube un **7,3 %** y el pico de memoria aumenta
unos **99 MiB** durante este recorrido. El desplazamiento ampliado conserva
su coste anterior; no se presenta como una mejora del scroll físico.
Las ejecuciones conservan las 34 coincidencias y borran los 120 trazos de prueba.
Los cambios permanecen en memoria; el benchmark no guarda el PDF.

Se reparten las listas de dibujo inmutables en hasta cuatro bandas, cada una
con contexto, dispositivo y búfer propios. Dos filas de margen evitan cortes
del suavizado entre bandas. Las regiones pequeñas se dibujan en el mismo hilo.
Los degradados y las imágenes oblicuas conservan el render anterior: MuPDF
puede cambiar su muestreo al dividirlas. Los giros de 90° sí admiten bandas.
El documento editable sigue protegido por su mutex y no se comparte con los
hilos de dibujo. Este uso de listas inmutables y contextos clonados sigue el
[modelo de hilos de MuPDF](https://mupdf.readthedocs.io/en/1.28.5/cookbook/c/multi-threaded.html).

También se ensayaron dos y tres bandas: medianas de 103,5 y 75,4 ms, p95 de
335,0 y 346,0 ms y picos de 741,1 y 740,1 MiB. Se mantienen cuatro porque
ofrecen la mejor mediana; reducir los hilos apenas mejora el coste de los
casos lentos ni el pico de memoria. Estas dos variantes son ensayos de una
sola ejecución, no las cifras comparadas de la tabla.

La suite añade comparaciones píxel a píxel con el render de un único dispositivo,
con transparencias, imágenes, figuras, texto, degradados y giros de ±90° y 13°.
Comprueba además la conservación del fondo al desplazar regiones fraccionarias
y el ciclo deshacer, rehacer, guardar y reabrir. Pasan las 26 comprobaciones
también con AddressSanitizer y detección de fugas, usando `QT_IM_MODULE=compose`
para aislar la prueba del servicio Fcitx del escritorio. Se revisaron las capturas
del editor y de la referencia generadas con contenido de prueba.

Los [resultados y huellas de las fuentes](benchmarks/2026-11-14/results.json)
y los registros de las ocho ejecuciones se guardan en
`docs/benchmarks/2026-11-14/`. Los avisos de reparación del árbol de estructura
proceden del PDF de prueba. MuPDF puede avisar de entradas ICC duplicadas cuando
varias bandas incorporan la misma conversión a la caché al mismo tiempo.

El trackpad se probó después con el usuario; véase [la validación en Wayland](TRACKPAD.md).
Siguen pendientes la tableta física y la latencia completa entrada→pantalla.
Los tiempos de esta comparación corresponden al backend.
