# Comentarios de resaltados PDF

El menú de texto seleccionado abre un editor que crea el resaltado PDF y su comentario al guardar. Emplea el color elegido en el menú de resaltado. El doble clic izquierdo sobre el texto de un resaltado PDF abre el mismo editor para añadir, cambiar o borrar el comentario. Cancelar cierra el editor y conserva el PDF tal como estaba.

El [backend](../../src/trazo-0.7.1/src/editorfeatures.cpp) escribe el comentario en `/Contents` de la anotación `/Highlight` y conserva la cita en `/TrazoHighlightText` para mostrarla en la lista de resaltados. Al editar por primera vez un resaltado de versiones anteriores de Trazo, se conserva como cita el texto que guardaban en `/Contents`. Los resaltados Sioyek, los trazos a mano y las anotaciones bloqueadas quedan fuera de la edición de comentarios.

## Verificación

Las pruebas `pdfHighlightCommentRoundTrip` y `pdfHighlightCommentDoubleClick` del [conjunto QtTest](../../src/trazo-0.7.1/tests/trazo_tests.cpp) cubren la creación, la edición, la cancelación, el borrado del comentario, el historial y la reapertura. Poppler comprueba de forma independiente el tipo de anotación y su contenido guardado.
