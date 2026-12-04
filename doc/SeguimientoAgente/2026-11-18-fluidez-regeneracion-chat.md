# Fluidez y regeneración del chat · 18 de noviembre de 2026

El streaming acumula fragmentos durante 50 ms y actualiza una propiedad del último mensaje. Evita sustituir toda la lista y recrear los delegados en cada fragmento. La respuesta completa sustituye el cuerpo final al terminar. El seguimiento del final agrupa las peticiones de ajuste mediante un temporizador y usa la altura ya calculada, sin forzar repetidamente el layout. Subir con rueda, gesto o barra suspende el seguimiento; volver al final lo reactiva.

El icono de regenerar solo está disponible para la última respuesta y mientras no hay generación en curso. Se envía el historial hasta su pregunta original, con los adjuntos guardados, sin añadir otra pregunta. La persistencia reemplaza exclusivamente esa respuesta, valida que sea la última y mantiene el borrador pendiente. La respuesta anterior permanece guardada hasta recibir y guardar correctamente la nueva; los fallos recuperan el contenido anterior.

## Pruebas dirigidas

Compilación de QtTest separada en `/tmp/trazo-stream-build`, con Qt Quick offscreen y backend software. Pasaron `regenerateLastQueryResponse`, `floatingQueryChatFollowsGrowingAnswer` y `floatingQueryChatControls` (5 comprobaciones incluyendo inicio y cierre). La primera verifica persistencia al reabrir, pregunta y adjuntos conservados, borrador intacto y rechazo de reemplazar una respuesta con mensajes posteriores. La segunda verifica crecimiento sin cambiar el número de mensajes, suspensión al subir y reactivación al llegar abajo.

## Límites

No se realizaron llamadas a proveedores ni se modificaron autenticación o configuración de proveedores. El intervalo agrupa actualizaciones de UI, pero el coste de renderizar una respuesta muy larga sigue dependiendo de su contenido. No se mide la fluidez perceptiva de una cuenta real en esta prueba automática. La regeneración de respuestas anteriores está deshabilitada para evitar perder mensajes posteriores.

## Reanudación y contraste · 19 de noviembre de 2026

Se contrastó la nota con las fuentes: faltaban los handlers agrupados y el reemplazo persistente descritos arriba. Se incorporaron realmente `streamingBody`/`streamingIndex` y un búfer de 50 ms: los deltas no sustituyen `conversation.entries`; solo se cambia la lista al iniciar y cerrar el turno. El seguimiento agrupa ajustes cada 16 ms usando `contentHeight`, sin llamar a `forceLayout`. El delegado usa `displayBody` para mostrar ese cuerpo transitorio.

`regenerateResponse(index)` envía el historial hasta la pregunta original y deja sus adjuntos incluidos. No añade otra pregunta; `replaceQueryResponse` valida la última pareja pregunta/respuesta y modifica únicamente su cuerpo mediante la escritura atómica existente. El borrador permanece intacto. Ante fallo de generación o guardado se restaura el modelo previo y se descarta el búfer. En simulación local la regeneración es determinista y conserva la respuesta simulada.

Compilación separada real en `/tmp/trazo-stream-resume-build` con `qmake6` y `make -j4`. Ejecución `QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software ./trazo_tests regenerateLastQueryResponse floatingQueryChatFollowsGrowingAnswer floatingQueryChatControls`: **5 pasadas, 0 fallos** (incluye inicio/cierre). El crecimiento del test modifica `streamingBody` sin sustituir el modelo, mantiene un mensaje y verifica suspensión con rueda hacia arriba y reactivación al volver abajo. La prueba de persistencia reabre el historial y contrasta pregunta, adjuntos, borrador y rechazo de una respuesta con mensajes posteriores. El rollback de un fallo de proveedor se ha contrastado en los handlers, sin simular aquí una conexión real ni medir rendimiento perceptivo. No se regeneró todavía el kit ni se instaló un paquete en esta fase.

## Entrega conjunta 0.7.1-11 · 19 de noviembre de 2026

Se exportó `bin/release` con `pkgrel=11` y la guía de instalación actualizada; el kit raíz, el instalador comprimido y `trazo-0.7.1-11-x86_64.pkg.tar.zst` contienen los cambios finales de presentación del chat, streaming/regeneración y comentarios de resaltados. `makepkg --cleanbuild --force` terminó correctamente en `/tmp/trazo-makepkg-11-final-2nzao5su`: **50 comprobaciones QtTest pasadas, 0 fallos**, y **5 contratos Python pasados** en su `check()` obligatorio. El registro completo permanece en `makepkg.log` de ese directorio.

La primera compilación limpia expuso un clic del test `floatingPdfQuery` sobre el compositor fuera del viewport tras aumentar las tarjetas adjuntas. Se contrastó que el panel mide correctamente su overflow y se corrigió la interacción del test para desplazarlo con rueda convencional y comprobar la visibilidad del botón antes de pulsarlo. También vuelve a la cabecera mediante rueda para crear otra conversación. La prueba dirigida pasó antes de regenerar las fuentes y repetir el `makepkg` limpio final; no se omiten comprobaciones ni se escribe `contentY` desde el test.

Los **104 archivos** del tarball final se compararon byte a byte con las fuentes de trabajo; las cuatro entradas de `SHA256SUMS` y la suma del instalador comprimido dieron OK. `.PKGINFO` confirma versión `0.7.1-11` y arquitectura `x86_64`. No se instaló el paquete, no se probaron cuentas reales ni se midió fluidez perceptiva; `aarch64` permanece sin compilar. Qt emite avisos del JavaScript MathJax empaquetado, sin fallos de las pruebas de Markdown/LaTeX.
