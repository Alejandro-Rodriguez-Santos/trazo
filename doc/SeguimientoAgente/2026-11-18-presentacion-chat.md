# Presentación del chat

Las respuestas muestran Markdown (títulos, énfasis, listas, citas, tablas y bloques de código) mediante QTextDocument, conservando las fórmulas LaTeX rasterizadas localmente. Los delimitadores dentro de código no se interpretan como fórmulas. Se desactiva HTML del modelo, se eliminan imágenes externas y enlaces activos, y solo se insertan imágenes de fórmulas generadas por Trazo.

Los mensajes usan un editor de solo lectura con selección persistente, copiar selección y citar selección mediante menú contextual. La cita se añade al compositor conservando el borrador. El pie permite copiar el mensaje original completo y regenerar la última respuesta mediante iconos con nombre accesible y ayuda. La regeneración usa el contrato compartido del módulo de streaming.

Las capturas adjuntas tienen tarjetas de 240 px de alto frente a los 89 anteriores, mantienen proporción y abren una vista previa casi del tamaño de la ventana al pulsarlas. Esc o el botón de cierre cierran la vista previa.

## Pruebas

Compilación separada con qmake6 en `/tmp/trazo-presentation-build`. Pruebas dirigidas offscreen/software: `queryPresentationMarkdown`, `queryMathRendering` y `queryPresentationSelection`. Cubren Markdown y código junto a fórmulas, escape de HTML, ausencia de recursos externos/enlaces activos, raster LaTeX válido, selección/copiar/citar conservando borrador, copia del original y captura/preview.

## Limitaciones

Markdown depende del subconjunto admitido por Qt RichText; no ejecuta HTML, JavaScript ni carga imágenes del modelo. Las fórmulas son imágenes: copiar una selección visual puede omitir su fuente; «Copiar mensaje» conserva el Markdown/LaTeX original. La selección corresponde a cada mensaje, no atraviesa varias burbujas. No se ha hecho una prueba visual manual ni una llamada a proveedores reales en esta tanda.
