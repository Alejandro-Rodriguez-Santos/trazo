![Trazo: texto sobre una página PDF cuadriculada](docs/editor.png)

# Trazo

Editor nativo para Linux con lectura por teclado y anotaciones dentro del PDF.
**Ctrl+S guarda el propio documento abierto**, con sus trazos, texto, notas y páginas
nuevas. C++17, Qt Quick y MuPDF; licencia AGPL-3.0-or-later.

Este es el manual detallado del programa. Para una referencia breve, consulta la
[cheatsheet de atajos y comandos](docs/CHEATSHEET.md); para las condiciones de uso
y los pasos previos a una publicación libre, consulta [licencias y publicación](docs/OPEN_SOURCE.md).

## Uso

Abre **Trazo** desde el lanzador, arrastra un PDF o ejecuta `trazo open documento.pdf`.
Pulsa `:` para buscar acciones. ↑/↓ recuperan órdenes anteriores, también después
de cerrar la aplicación; un prefijo filtra el historial. Ctrl+N/P recorre las acciones
y Tab completa. `/` y `?` comparten el historial de términos buscados.
El primer botón de la barra inferior es **Cursor**:
arrastra para seleccionar palabras completas y copia con Ctrl+C. Funciona también con «Solo lápiz»
activado, pues ese ajuste limita el dibujo con ratón, no la selección.

- **Cursor:** selecciona texto del PDF o anotaciones. Un cuadro de texto seleccionado
  se mueve arrastrándolo y se redimensiona desde su esquina. Para cambiar el color de
  las letras, selecciona el cuadro y elige un color en el círculo de la barra. Doble clic o Intro lo edita;
  Supr borra la anotación elegida. Un doble clic en texto del PDF selecciona la palabra.
- **Texto:** pulsa en la página y escribe directamente. Mientras escribes, el editor dibuja las letras, el cursor y la selección juntos. El cuadro comienza ajustado al texto y crece o se encoge al escribir;
  arrastrar la esquina fija un ancho manual para los párrafos. El control junto al
  cuadro ajusta el tamaño entre 2 y 144 pt y abre su paleta de texto. Tras cambiar
  el tamaño con + o − o elegir un color, puedes seguir escribiendo en la misma
  posición. Los cuadros nuevos usan el último tamaño y color elegidos.
  Esc, Ctrl+Intro o pulsar fuera confirma; Ctrl+Esc cancela la edición.
  [Ejemplo del cuadro ajustado](docs/cuadro-texto.png).
- **Nota adhesiva:** el icono de hoja doblada coloca un comentario PDF. Su contenido se
  muestra títulos Markdown (#, ## y ###) y negrita (**texto**). Pasar el cursor
  sobre un icono muestra su contenido, también en las referencias. Al pulsar se
  abre la edición. Las notas nuevas permiten escribir desde el primer momento.
  Con Cursor, arrastra el icono para moverla.
- **Lápiz y resaltador:** el círculo de color muestra la tinta elegida y despliega sus
  colores y grosor. Cada herramienta de dibujo recupera sus últimos ajustes, también al
  volver a abrir Trazo. La tinta inicial es negra. El extremo borrador y el botón lateral de la tableta borran trazos.
- **Resaltados:** el botón con forma de subrayador permite elegir el modo. El resaltador de texto sigue las
  letras del PDF al arrastrar. El resaltado Sioyek usa una selección y una letra
  (`h` + `a`–`z`). El rotulador a mano sigue el trazo libre. `gh` muestra los
  fragmentos de texto y el tipo de cada resaltado.
- **Menú de selección.** En modo Cursor, selecciona palabras del PDF y pulsa el botón derecho sobre ellas. Pasa el puntero sobre el tipo de resaltado para elegir PDF o Sioyek, o sobre el círculo de color de la misma fila para cambiar de tinta. Un clic sobre el tipo aplica el último ajuste.
- **Comentarios de resaltado.** La opción Comentario asocia una nota al texto resaltado en el PDF. Un pequeño indicador junto al resaltado señala los comentarios escritos. Al pasar el puntero sobre cualquier línea resaltada o sobre el icono, puedes leerlos con el formato Markdown básico de las notas adhesivas y abrirlos con doble clic para editarlos.
- **Consulta sobre el PDF.** Pulsa **?** para seleccionar texto, arrastrar un rectángulo de una esquina a la opuesta o adjuntar la página completa. En el chat, «Añadir otra área» permite reunir fórmulas de distintas páginas antes de enviar una misma pregunta. Puedes escribirla o partir de una sugerencia en español.
- **Conversaciones.** Cierra el panel para seguir leyendo. La siguiente selección se incorpora al chat activo. «Nuevo chat» inicia otra conversación y el historial permite volver a las anteriores. Arrastra la esquina del panel para cambiar su tamaño. Las conversaciones y los fragmentos adjuntos se conservan localmente.
- **Modelos.** La simulación local no consume API. Las conexiones opcionales OpenAI/Gemini permiten elegir modelos externos y enviarles el historial y los fragmentos adjuntos. Son experimentales: las pruebas existentes usan un servidor simulado, no cuentas reales. Trazo no garantiza cuotas gratuitas ni verifica los ajustes externos de facturación. Las credenciales se protegen con permisos de archivo, no con cifrado en reposo.
- **Goma:** el desplegable permite elegir entre borrar anotaciones y pintar blanco.
  La goma blanca cubre contenido existente, conservando la posibilidad de deshacerlo;
  el contenido cubierto sigue presente debajo de la tinta.
- **Figuras:** el triángulo despliega rectángulo, círculo y flecha recta estándar.
  Mayús restringe el rectángulo a un cuadrado y la flecha a pasos de 45°. Alt centra
  la figura. Las figuras guardadas son vectores.
- **Seleccionar anotaciones:** el botón de marco punteado abre la selección rectangular
  y el lazo libre. Rodea trazos, figuras, texto o notas y arrastra el grupo para
  moverlo. Supr lo
  elimina y Ctrl+Z deshace la operación completa. Los atajos iniciales son
  Ctrl+Alt+R y Ctrl+Alt+L, configurables mediante `bind`.
  [Ejemplo de selección mixta](docs/seleccion-anotaciones.png).
- **Pegar una imagen.** Copia una imagen y pulsa Ctrl+V sobre el documento. Se coloca
  en la parte visible de la página. Puedes moverla con el cursor, deshacer el pegado y
  guardarla dentro del PDF con Ctrl+S.
- **Añadir hoja:** `+` inserta una página A4 detrás de la actual: blanca, cuadriculada
  de 5 mm o rayada. La plantilla forma parte del PDF y permanece fija al guardar.

La rueda y el trackpad desplazan con todas las herramientas en ambos ejes. Los
gestos precisos del trackpad se acumulan y se aplican antes del siguiente fotograma,
con sensibilidad inicial 3×, y continúan con inercia breve al levantar los dedos. Un nuevo
gesto o clic la detiene. Los paquetes redondeados a cero píxeles conservan la
clasificación de gesto continuo. Un final de gesto duplicado no cancela la inercia.
`set_scroll_speed` ajusta el avance y la inercia, también en las referencias;
`set_scroll_speed 1` conserva la distancia del paquete original y `3` es el valor
inicial. El
pellizco tiene una ganancia de 0,3 y mantiene fijo el punto donde empezó el gesto.
Ctrl+rueda también cambia el zoom alrededor del puntero. Al reducir el zoom, la página queda centrada.
Trazo reutiliza el fondo al desplazar una página ampliada o al borrar sus anotaciones.
Cada pasada de la goma se deshace con una sola pulsación de Ctrl+Z. La rueda de ratón
se interpola entre fotogramas. La textura del PDF se mueve independientemente del
trazo. El raster usa contextos de MuPDF separados y hasta cuatro bandas de dibujo para
mantener disponible la edición y acelerar la carga de páginas. Las regiones pequeñas,
los degradados y las imágenes oblicuas conservan el recorrido de un único hilo.

## Lectura tipo Sioyek

| Entrada | Acción |
|---|---|
| : | Buscar comandos; ↑/↓, Intro, Tab y Esc controlan el menú |
| :42 | Ir a la página 42 |
| o / O | Abrir / recientes |
| j/k/h/l o flechas | Desplazamiento continuo |
| Espacio / Mayús+Espacio | Bajar / subir una pantalla |
| gg / G / 12gg / Home | Inicio / final / página 12 / introducir página |
| Alt+T / gc / gC | Índice / capítulo siguiente / anterior |
| + / − / F9 / F10 | Ampliar / reducir / ajustar ancho / ajustar texto |
| / / ? | Buscar hacia delante / hacia atrás desde la posición actual |
| n / N / g/ | Siguiente en la dirección elegida / anterior / buscar en el capítulo |
| Ctrl+Mayús+H | Resaltar la selección de texto con el color del cursor |
| Backspace / Mayús+Backspace | Historial atrás / adelante |
| m + letra / ` + letra | Guardar / recuperar marca |
| b / gb / gB | Añadir marcador / marcadores locales / globales |
| h + letra / gh / gH | Resaltar selección / resaltados locales / globales |
| Alt+P / P / F12 | Portal: origen y destino / editar destino / panel auxiliar |
| Botón derecho / central | Vista previa integrada de referencia / salto a referencia |
| F7 / F8 / F5 / F11 | Desplazamiento visual / oscuro / presentación / pantalla completa |
| Ctrl+U / Ctrl+C | Subrayar / copiar selección |
| Ctrl+S / Ctrl+Mayús+S | Guardar PDF / guardar como |
| Ctrl+Z / Ctrl+Mayús+Z | Deshacer / rehacer |
| Tab | Mostrar / ocultar barra de herramientas |

Sobre el documento, pulsa `t` para Texto, `p` para Lápiz, `c` para Cursor y
`C` (Mayús+C) para abrir la paleta de colores. Mayús+I elige Círculo.
El selector de figuras admite también los atajos de flecha y rectángulo (A y R).
En dibujo siguen disponibles F, H, T y V.

Al buscar, el visor marca todas las coincidencias y empieza por la siguiente o la
anterior a la posición de lectura. La búsqueda continúa por el documento y vuelve
al inicio o al final al agotar esa dirección.
`search_results` abre la lista de coincidencias. `toggle_search_highlights` cambia
su visibilidad y Esc limpia la búsqueda. Los marcadores muestran su descripción y,
si había una selección al crearlos, también el fragmento seleccionado.

Las referencias se abren como una superficie de PDF centrada dentro del lector.
Se puede recorrer el documento con el trackpad, arrastrar y ampliar con pellizco,
Ctrl+rueda o +/−. El encuadre inicial centra la figura. Esc cierra la vista. La línea de lectura se activa con
`visual_mark_under_cursor` o F7 y se limpia con Esc o al pulsar en otro lugar.

Ejemplos de comandos: `goto_page 12`, `set_zoom 200`, `search <20,30>energía`,
`set_mark a`, `add_bookmark Repasar demostración`, `add_page_grid`, `whiteout`,
`set_text_size 3`, `select_ink_lasso`, `select_ink_rectangle`,
`bind Ctrl+Alt+S select_ink_lasso`, `bind Ctrl+J next_page` y `embed_annotations`.
Este último incorpora los marcadores de lectura al índice nativo del PDF y guarda.

Consulta [la cobertura funcional y sus límites](docs/COVERAGE.md) para las vistas de
referencia, los portales, SyncTeX y las demás acciones de la documentación de Sioyek.

## Datos y guardado

Las anotaciones se guardan como objetos PDF estándar. La aplicación valida el PDF
generado y lo sustituye mediante `QSaveFile`; si otro programa ha cambiado el archivo,
pide usar Guardar como. El documento se mantiene en memoria para no truncar su entrada.
Al cerrar o abrir otro PDF con cambios, permite guardar, descartar o cancelar.

El historial de deshacer dura la sesión. Los datos de lectura entre documentos —recientes,
marcas, portales, posición de lectura, zoom, historial de comandos y preferencias—
se guardan en los datos del usuario de la aplicación,
sin crear archivos de proyecto junto a los PDF. La lectura se recupera al reabrir el
documento, incluso si se cierra antes del guardado automático de la posición.
Las órdenes ejecutables y los atajos
locales no se importan desde los JSON de datos de lectura.

## Compilar, ejecutar e instalar

Para otro Arch Linux u Omarchy, usa el kit generado por `bin/release`: contiene
las fuentes y un instalador que compila e instala un paquete de pacman en destino.
Consulta [los pasos de instalación y actualización](docs/INSTALL.md).


Requiere Qt 6 (base, declarative, Quick Controls, DBus, network, concurrent), MuPDF,
compilador C++17, qmake6 y make. En Arch/Omarchy: `qt6-base qt6-declarative qt6-wayland
libmupdf base-devel`, más un portal de escritorio para elegir archivos.

```sh
bin/build
bin/run open documento.pdf
bin/test
bin/install-user
```

`bin/install-user` instala en el usuario actual con entrada en el lanzador. La entrega
incluye las bibliotecas de MuPDF y cmark necesarias para esta máquina en `runtime/`.
`bin/install` genera e instala un paquete Arch con las bibliotecas del sistema,
con la elevación de permisos que solicite pacman. `bin/package` solo lo genera.
El kit de transferencia excluye las bibliotecas privadas del directorio `runtime/`.
La prueba de reutilizar ventanas necesita permiso para crear sockets locales.

```sh
trazo --version
trazo check documento.pdf --json
trazo render documento.pdf primera-pagina.png --json
trazo --new-window documento.pdf
trazo --reuse-instance documento.pdf
trazo --reuse-instance documento.pdf --forward-search-file fuente.tex --forward-search-line 42
```

Los modos `check`, `render` y `demo` funcionan sin pantalla. `trazo skill install`
instala la skill local incluida para que otros agentes puedan comprobar y renderizar PDF.

## Validación y alcance

La suite comprueba reapertura con Poppler, guardados sucesivos y undo/redo, selección
real, texto directo, notas, plantillas, figuras vectoriales, goma blanca, giro, índices,
enlaces, historial, marcas, portales, atajos, sockets locales y un PDF de 120 páginas.
Se han añadido eventos de rueda, trackpad y tableta simulada, incluida escritura al 300 %
selección conjunta de figuras y trazos, conservación de sus apariencias al mover y
redimensionar, reapertura en la página 48 con zoom y desplazamiento, y un raster al 400 % que supera el antiguo límite de resolución.

La suite compara también el raster con el de un único dispositivo, píxel a píxel,
incluidos transparencias, degradados e imágenes giradas.

Las mediciones comparadas con el PDF de Warhammer están en [el benchmark](docs/BENCHMARK.md):
la mediana por página baja de 174,1 a 63,4 ms. El p95 y el consumo de memoria
son mayores; la comparación detalla esos límites.
El trackpad ELAN se probó en Wayland con el usuario; la corrección y la calibración
están en [la validación del trackpad](docs/TRACKPAD.md). Queda por probar la
tableta física y medir la latencia completa entrada→presentación en el equipo.
El trazo tiene grosor fijo; todavía no varía con la presión. SyncTeX necesita su herramienta
externa y los ficheros auxiliares LaTeX. La resolución de referencias sin enlaces es
heurística. El programa trabaja con una ventana por instancia y muestra las referencias en un panel integrado.

## Licencia y procedencia

AGPL-3.0-or-later, por el uso de MuPDF. Geometría e icono de Cursor adaptados de Omasnap
bajo MIT; avisos completos en [THIRD_PARTY.md](THIRD_PARTY.md).
Los componentes de tema e idioma siguen las plantillas de aplicaciones de Omarchy.

Gracias a [Sioyek](https://github.com/ahrm/sioyek), de ahrm y sus colaboradores,
por la referencia funcional de lectura por teclado, comandos, marcas, portales
y referencias. Su repositorio publica GNU GPLv3; estos créditos reconocen la
inspiración documentada, sin afirmar que Trazo sea un fork ni certificar que no
exista ningún fragmento heredado. La revisión de procedencia pendiente y el
inventario de dependencias figuran en [licencias y publicación](docs/OPEN_SOURCE.md).

Gracias también a MuPDF, Qt, Omasnap, las plantillas de Omarchy y MathJax.
Las atribuciones no implican afiliación ni respaldo. AGPL permite usar, modificar
y redistribuir, incluso comercialmente, conservando sus condiciones y ofreciendo
el código correspondiente cuando proceda; no equivale a dominio público.
