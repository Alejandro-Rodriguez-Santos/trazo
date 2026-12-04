# Tareas de Trazo

- [x] Preparar README principal, inicio rápido, cheatsheet, agradecimientos y revisión documental de licencias, sin publicar el repositorio. [Seguimiento y límites](../SeguimientoAgente/2026-12-04-documentacion-open-source.md).

- [x] Recolorear un cuadro seleccionado, deshacer, guardar y reabrir. [Pruebas de texto](../SeguimientoAgente/2026-11-18-cuadros-de-texto.md)
- [x] Recuperar el color y grosor de las herramientas al alternarlas y al reiniciar. [Pruebas de preferencias](../SeguimientoAgente/2026-11-18-herramientas.md)
- [x] Alinear el cursor y seguir escribiendo tras pulsar los botones de tamaño. [Pruebas del editor](../SeguimientoAgente/2026-11-18-cuadros-de-texto.md)
- [x] Pegar imágenes, guardar y medir su coste al desplazar la vista. [Pruebas y mediciones](../SeguimientoAgente/2026-11-18-pegar-imagenes.md)
- [x] Regenerar el [kit de fuentes](../../trazo-0.7.1.tar.gz) y el [paquete de Arch](../../trazo-0.7.1-2-x86_64.pkg.tar.zst). La compilación limpia mediante makepkg pasó las 33 comprobaciones de QtTest. El ejecutable extraído creó, validó y renderizó un PDF de dos páginas. Se verificaron las [sumas del instalador](../../SHA256SUMS).
- [x] Validar y empaquetar el menú contextual, los comentarios, los atajos y la barra de texto. [Seguimiento](../SeguimientoAgente/2026-11-18-menu-seleccion.md)

- [x] Verificar indicador de comentario, Markdown y controles de resaltado. El paquete 0.7.1-4 pasó las 36 pruebas en compilación limpia. [Comentarios](../SeguimientoAgente/2026-11-18-comentarios-resaltados.md) y [menú e iconos](../SeguimientoAgente/2026-11-18-menu-seleccion.md).

- [x] Colocar el indicador fuera del resaltado y abrir la vista previa al pasar sobre texto o nota adhesiva. Las 36 pruebas de la compilación limpia de 0.7.1-5 pasaron. [Seguimiento](../SeguimientoAgente/2026-11-18-comentarios-resaltados.md)

## Consulta sobre el PDF · prototipo local

- [x] **Entrada.** Situar un botón flotante «?» sobre el lector. La primera versión ofrecía región y texto. La ampliación añade página completa y acceso al chat. La selección comienza después de elegir el modo.
- [x] **Seleccionar región (versión inicial 0.7.1-6).** Captura de una zona del PDF como imagen. El gesto original a mano alzada se sustituye en la ampliación por un arrastre rectangular.
- [x] **Seleccionar texto.** Reutilizar la interacción del modo Cursor. Al terminar el arrastre, recoger las palabras seleccionadas con `Backend::selectedText()` y conservar la página y los cuadriláteros. Mostrar la cita tal como se consultará. Esc cancela cualquiera de las dos selecciones.
- [x] **Chat flotante.** Al completar la selección, abrir una ventana superpuesta al PDF con la cita o miniatura, número de página, conversación, campo de pregunta y acción de enviar. Mantener el fragmento como contexto para las preguntas sucesivas aunque el lector se desplace. La selección es temporal. Los frames quedan fuera del alcance.
- [x] **Preguntas sugeridas.** Ofrecer «Explícame esto paso a paso», «¿Por qué es importante?», «¿Con qué otros conceptos se relaciona?» y «Dame un ejemplo». Pulsar una sugerencia rellena la pregunta para revisarla y editarla antes de enviarla.
- [x] **Primera validación sin conexión.** Probar ambos recorridos con respuestas simuladas locales, sin cuentas, claves, tráfico de red ni llamadas de pago. Comprobar una frase, un párrafo multilínea, una imagen y una fórmula a distintos niveles de zoom, el recorte exacto, la cancelación y dos preguntas seguidas sobre el mismo fragmento. La elección y conexión de un proveedor quedan para una decisión posterior.

[Seguimiento del diseño](../SeguimientoAgente/2026-11-18-consulta-flotante.md)

- [x] **OpenAI · conexión implementada.** OAuth oficial en el navegador del sistema, cuentas/modelos, texto/capturas, historial y streaming; detención al límite sin fallback. Validada con servidor simulado, sin probar una cuenta real. Hay que desactivar el uso de créditos en ChatGPT: Trazo exige confirmación, pero no puede verificar ese ajuste. [Pruebas y límites reales](../SeguimientoAgente/2026-11-18-conexion-ia.md).
- [x] **Gemini · conexión implementada.** Clave propia de AI Studio, catálogo, texto/capturas, historial y streaming; detención de envíos al agotar cuota. Validada con servidor simulado. Se exige confirmar proyecto gratuito sin facturación; la clave no permite verificar ni impedir cambios externos de billing. [Pruebas y límites reales](../SeguimientoAgente/2026-11-18-conexion-ia.md).

## Ampliación del asistente

- [x] Validar la captura rectangular y la página completa, adjuntar varias áreas, redimensionar el panel, elegir el modelo, mostrar sugerencias en español y recuperar conversaciones anteriores.

## Mejoras pendientes del chat flotante

- [x] Renderizar LaTeX en las respuestas del chat, tanto fórmulas en línea como ecuaciones en bloque. [Pruebas y seguimiento](../SeguimientoAgente/2026-11-18-consulta-flotante.md)
- [x] Dar más cuerpo a los botones del chat aumentando ligeramente su altura y su espacio interior. [Pruebas y seguimiento](../SeguimientoAgente/2026-11-18-consulta-flotante.md)
- [x] Permitir renombrar conversaciones desde el historial y conservar el nuevo nombre al volver a abrir Trazo. [Pruebas y seguimiento](../SeguimientoAgente/2026-11-18-consulta-flotante.md)
- [x] Permitir mover el chat arrastrando su cabecera y adaptar la distribución del panel al espacio disponible al redimensionarlo. [Pruebas y seguimiento](../SeguimientoAgente/2026-11-18-consulta-flotante.md)

- [x] Seguir el final al enviar, recibir y crecer una respuesta; suspender al subir manualmente y reactivar al volver abajo. [Pruebas del scroll](../SeguimientoAgente/2026-11-18-scroll-chat.md)

- [x] Agrupar streaming y seguimiento del final para reducir recreaciones; regenerar solo la última respuesta conservando pregunta, adjuntos y borrador. [Pruebas y límites](../SeguimientoAgente/2026-11-18-fluidez-regeneracion-chat.md).

- [x] Añadir y editar comentarios con clic derecho sobre resaltados ya creados por Highlighter, conservar texto y comentario al guardar/reabrir y deshacer/rehacer sin duplicados. [Pruebas y límites](../SeguimientoAgente/2026-11-18-comentar-resaltado.md)
- [x] Presentar respuestas como Markdown con LaTeX, seleccionar/copiar texto y mensajes, citar una selección, ofrecer acciones al pie y ampliar las capturas con vista previa. [Pruebas y límites](../SeguimientoAgente/2026-11-18-presentacion-chat.md)

- [x] Empaquetar la entrega conjunta **0.7.1-11** con presentación del chat, fluidez/regeneración y comentarios de resaltados: makepkg limpio separado con **50 QtTest y 5 contratos Python pasados**, fuentes y sumas contrastadas, sin instalar. [Evidencia final](../SeguimientoAgente/2026-11-18-fluidez-regeneracion-chat.md).

- [x] Ajustar proporción y ancho de capturas y evitar regenerar Markdown/LaTeX a cada píxel durante el redimensionado. [Pruebas y límites](../SeguimientoAgente/2026-11-19-redimensionado-capturas.md).
