# Comentarios de resaltados PDF

El menú de texto seleccionado abre un editor que crea el resaltado PDF y su comentario al guardar. Emplea el color elegido en el menú de resaltado. El doble clic izquierdo sobre el texto de un resaltado PDF abre el mismo editor para añadir, cambiar o borrar el comentario. Cancelar cierra el editor y conserva el PDF tal como estaba.

El [backend](../../src/trazo-0.7.1/src/editorfeatures.cpp) escribe el comentario en `/Contents` de la anotación `/Highlight` y conserva la cita en `/TrazoHighlightText` para mostrarla en la lista de resaltados. Al editar por primera vez un resaltado de versiones anteriores de Trazo, se conserva como cita el texto que guardaban en `/Contents`. Los resaltados Sioyek, los trazos a mano y las anotaciones bloqueadas quedan fuera de la edición de comentarios.

## Verificación

Las pruebas `pdfHighlightCommentRoundTrip` y `pdfHighlightCommentDoubleClick` del [conjunto QtTest](../../src/trazo-0.7.1/tests/trazo_tests.cpp) cubren la creación, la edición, la cancelación, el borrado del comentario, el historial y la reapertura. Poppler comprueba de forma independiente el tipo de anotación y su contenido guardado.

## Indicador y Markdown en 0.7.1-4

Trazo coloca un indicador de hasta nueve píxeles lógicos dentro de un cuadrilátero del texto resaltado. Es una indicación del visor. El comentario permanece en el PDF en su Markdown original. Al pasar sobre el indicador se muestra la vista previa con el mismo renderizador que las notas adhesivas. Un doble clic sobre el resaltado abre la lectura y el botón Editar permite cambiar el Markdown.

Las pruebas de comentario cubren resaltados multilínea, giro, zoom, eliminación del comentario, deshacer, rehacer y reapertura. Las de interfaz comprueban el indicador y la lectura y edición del Markdown.

## Revisión 0.7.1-5

El indicador mide 13 píxeles lógicos y se sitúa junto al resaltado con una separación de 3 píxeles. Se prefiere el margen derecho; si falta espacio se usa el izquierdo y, para un resaltado a todo el ancho, la parte superior o inferior. La prueba de zoom comprueba que el indicador queda fuera del texto seleccionado.

Cada tramo de un resaltado con comentario participa en la detección del puntero. Tanto el texto como el indicador abren la tarjeta Markdown al pasar el ratón. Las notas adhesivas también activan esa tarjeta al pasar sobre su icono, incluso si está seleccionada una herramienta de dibujo. La tarjeta se suspende durante la edición.
