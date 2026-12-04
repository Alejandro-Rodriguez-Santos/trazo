# Comentarios sobre resaltados existentes

El clic derecho sobre un resaltado existente abre el diálogo de comentario, con prioridad sobre la selección temporal. Se reutiliza la anotación y su identificador, sin añadir otro resaltado. También permite revisar/editar el comentario ya guardado. El clic central conserva su acción anterior.

La edición admite resaltados de texto del Highlighter, trazos manuscritos del resaltador y subrayados, además de los resaltados creados con Cursor. Se conserva el texto original aparte del comentario; los indicadores y la vista previa incluyen estos modos. Se respetan los indicadores PDF de solo lectura y bloqueo. La operación usa el historial existente para deshacer/rehacer y el contenido PDF para guardar/reabrir.

## Validación

Compilación QtTest en `src/trazo-0.7.1/build/tests-highlight-resume`, independiente de las otras compilaciones. Pruebas dirigidas: `highlighterExistingCommentRoundTrip`, `pdfHighlightCommentRoundTrip`, `pdfSelectionContextMenu`, `pdfHighlightCommentDoubleClick` y `selectionUnderlineRoundTrip`. La nueva prueba crea el resaltado mediante arrastre con Highlighter y comprueba el evento de clic derecho con esa herramienta activa, ausencia de duplicados, conservación del texto, indicadores, deshacer/rehacer y reapertura del PDF.

## Límites

Los trazos manuscritos se localizan por sus límites rectangulares; los resaltados y subrayados de texto usan sus cuadriláteros. Cuando se superponen varios resaltados, se usa el último coincidente, siguiendo el criterio existente de selección de anotaciones. No se ha realizado una comprobación manual con tableta; se valida con eventos Qt en modo offscreen.

## Reanudación · 19 de noviembre de 2026

Se comprobó el código actual: faltaban la prioridad del clic derecho y la edición fuera del modo Cursor, pese a la nota anterior. Se restauraron ambos cambios y los indicadores para los distintos modos. La prueba del menú abre explícitamente el menú al validar sus opciones tras crear un resaltado; el clic derecho sobre este ya tiene prioridad para comentar. No se regeneró el paquete ni el tarball en esta reanudación.

Resultado actual: las cinco pruebas dirigidas anteriores pasaron (Qt 6.12, offscreen; 7 pases contando inicio y cierre, 0 fallos). Registro local: `/tmp/trazo-highlight-test.log`.
