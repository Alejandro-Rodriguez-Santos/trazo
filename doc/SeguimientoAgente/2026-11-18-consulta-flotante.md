# Consulta flotante sobre una selección

El 18/11/2026 se revisó la propuesta a partir de la descripción del usuario. El punto de entrada pasa del menú contextual a un botón flotante «?». El usuario elige primero si desea rodear una región a mano alzada o seleccionar texto con el cursor. Ambas rutas desembocan en el mismo chat con preguntas sugeridas.

El [TODO](../AGENTS/TODO.md) recoge el flujo, las decisiones pendientes y los criterios de prueba. El cambio de esta revisión es documental. La integración con proveedores está pendiente y el primer prototipo se validará de forma local con respuestas simuladas.

## Implementación en 0.7.1-6

La [ventana principal](../../src/trazo-0.7.1/src/Main.qml) ofrece los dos modos desde el botón «?». La herramienta activa queda guardada mientras el [lienzo](../../src/trazo-0.7.1/src/pdfcanvas.cpp) recoge el gesto. Esc cancela la selección. El gesto de texto usa las palabras y los cuadriláteros de MuPDF. Para una región, el [backend de lectura](../../src/trazo-0.7.1/src/readerfeatures.cpp) rasteriza el área que contiene el contorno y aplica una máscara de transparencia con la misma transformación de coordenadas. El lado mayor de la miniatura queda limitado a 1200 píxeles.

El [chat flotante](../../src/trazo-0.7.1/src/FloatingQueryChat.qml) conserva una copia del fragmento durante la conversación. Las sugerencias rellenan el campo de pregunta. Al pulsar Enviar se añade una respuesta local de demostración que confirma la recepción del contexto. La conversación reside en memoria y se descarta al cerrar o cambiar de documento. El lector sigue permitiendo desplazarse por el PDF.

El prototipo no realiza OCR, inferencia ni llamadas de red. Queda pendiente decidir si integrar un proveedor con visión y bajo qué condiciones se permitiría enviar contenido.

Las pruebas de QtTest `queryContourPreview`, `queryCanvasTextSelection` y `floatingPdfQuery` cubren la máscara y los píxeles del recorte, una fórmula, cuadriláteros de una selección multilínea, zoom, desplazamiento, cancelación, conversación con preguntas sucesivas y cambio de documento. El ajuste del texto a palabras conserva la semántica del Cursor de Trazo.
La compilación limpia del paquete 0.7.1-6 pasó las 39 pruebas de QtTest.

## Revisión 0.7.1-7

Se sustituye el lazo por un rectángulo definido por las esquinas de inicio y fin del arrastre. La opción de página completa toma toda la página actual independientemente del zoom. El contexto de una pregunta puede incluir varias selecciones, incluso de páginas distintas. Cerrar el panel para leer y hacer otra selección continúa la conversación. El historial y Nuevo chat permiten cambiar de conversación de forma explícita.

La interfaz separa el historial de mensajes de los adjuntos pendientes de envío. Las preguntas sugeridas se presentan en español con independencia del idioma del escritorio. El selector de modelo debe ofrecer instrucciones utilizables aunque todavía no se haya configurado ningún perfil. La conexión a una IA real sigue pendiente.

El historial global conserva el chat activo, el borrador y las páginas de procedencia de cada adjunto, también al cambiar de documento. El [almacenamiento local](../../src/trazo-0.7.1/src/queryhistory.cpp) escribe el historial de forma atómica y guarda los PNG aparte, identificados por su contenido para reutilizar recortes idénticos. Los perfiles identifican proveedor y modelo y permiten cambiar la opción elegida. El prototipo no guarda claves ni hace peticiones a proveedores.

La prueba de interfaz verifica el arrastre de la esquina superior izquierda, el alta de dos perfiles, el cambio de modelo, Nuevo chat y la recuperación de una conversación anterior. Las pruebas de selección comparan los píxeles del recorte rectangular y de la miniatura recuperada, adjuntan una segunda área de otra página y comprueban que cancelar el gesto conserva el borrador.
La compilación limpia del paquete 0.7.1-7 pasó las 42 pruebas de QtTest.
