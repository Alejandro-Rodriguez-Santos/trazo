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

## Botones, movimiento y distribución en 0.7.1-8

El chat aumenta los botones a un mínimo de 40 píxeles de altura, con más espacio interior. Las sugerencias ajustan su altura al texto para evitar cortar las preguntas largas. La cabecera permite arrastrar el panel desde el título; Historial, Nuevo chat y Cerrar conservan áreas independientes. La posición queda limitada al área visible del lector y vuelve a ajustarse al reducir la ventana principal. El tirador de la esquina superior izquierda conserva la esquina opuesta durante el cambio de tamaño, también después de mover el panel.

El tamaño mínimo del panel pasa a 320 × 360 píxeles. Con menos de 360 píxeles de ancho interior, la cabecera coloca las acciones en una segunda fila, las sugerencias se muestran en una columna y el campo de pregunta ocupa una fila completa, con Añadir y Enviar debajo. Si la altura no permite mostrar todo, el panel ofrece desplazamiento vertical. Los mensajes y adjuntos mantienen sus propias listas desplazables.

La prueba `floatingQueryChatControls` amplía el recorrido existente para verificar el arrastre real de la cabecera sin cambiar el tamaño, los botones de historial después del arrastre, la adaptación a 320 × 360, el orden de sugerencias y compositor sin solapamiento, el desplazamiento vertical mediante rueda, el envío desde el panel reducido y los límites de posición al reducir la ventana principal. `floatingPdfQuery` conserva la comprobación de que usar la rueda dentro del chat no desplaza el PDF. También se verifica que la rueda sobre un historial largo desplaza sus mensajes después de volver a ampliar el panel.

La posición y el tamaño elegidos se conservan al cerrar y volver a abrir el panel durante la ejecución; no se persisten entre reinicios. La validación de interacción se realiza con Qt Quick offscreen. Las integraciones de IA siguen aplazadas: el usuario eligió iniciar sesión con su ChatGPT Plus para OpenAI y una clave propia de Google AI Studio en un proyecto gratuito sin facturación para Gemini. Esta entrega no añade autenticación, claves ni tráfico a proveedores.

El kit 0.7.1-8 se regeneró con `bin/release` y se compiló con `makepkg --cleanbuild --force` en `/tmp/trazo-chat-final/trazo-0.7.1-arch`, fuera de las fuentes de trabajo. Pasaron las 42 pruebas de QtTest, sin fallos ni avisos QML; los tres avisos de `safeSaving` son los errores provocados por esa prueba. Se contrastaron los 93 archivos del tarball con las fuentes de trabajo y se verificó `SHA256SUMS`. El ejecutable extraído del paquete, sin instalarlo en el sistema, informó la versión 0.7.1 y creó, validó y renderizó un PDF de dos páginas.

## LaTeX y nombres del historial en 0.7.1-9

Las respuestas aceptan `$…$` y `\(…\)` en línea, y `$$…$$` y `\[…\]` en bloque. [El renderizador](../../src/trazo-0.7.1/src/querymath.cpp) utiliza MathJax 3.2.2 incluido en recursos, con un único QJSEngine por Backend, creado al encontrar la primera fórmula. QtSvg convierte sus trazados en PNG de doble resolución para el texto enriquecido de Qt Quick. Las imágenes se reducen al ancho disponible y las respuestas tienen una caché limitada a 8 MiB. No se necesitan WebEngine, Node.js, TeX ni red al compilar o ejecutar Trazo; QtSvg ya estaba entre las dependencias del paquete. Se incluyen licencia, entrada y versiones fijadas para regenerar el bundle.

El texto ajeno a fórmulas se escapa como HTML, las preguntas del usuario siguen siendo texto plano y los fragmentos entre acentos graves se conservan sin interpretar. Las fórmulas incompletas, incorrectas o con comandos no admitidos permanecen como texto. Se excluyen las extensiones HTML, carga automática y `require` de TeX. No se implementa un compilador LaTeX completo: se admite el subconjunto matemático de MathJax y se limitan el tamaño y las expansiones. Las fórmulas se muestran como imágenes, por lo que no permiten seleccionar símbolos individualmente. La alineación en línea usa el centro de la imagen. Al cargar el bundle, QJSEngine emite avisos internos `qt.qml.usedbeforedeclared` por referencias de JavaScript válidas; las pruebas confirman que no impiden el renderizado.

Cada entrada del historial ofrece «Renombrar», con diálogo editable, Enter para guardar y Cancelar. El nombre admite entre 1 y 160 caracteres tras recortar espacios exteriores. Se guarda con el mecanismo atómico existente sin cambiar el chat activo y se conserva después de nuevos mensajes y de reconstruir el Backend.

El pase dirigido de `queryMathRendering`, `renameQueryHistory`, `persistentQueryHistory` y `floatingQueryChatControls` pasó: 6 resultados correctos contando inicio y cierre. Comprueba los cuatro delimitadores, fracciones, raíces, sumas y matrices; decodifica los PNG, verifica sus píxeles y su visualización por Qt Quick; prueba texto escapado, fórmulas inválidas y código sin interpretar. El recorrido de historial pulsa Renombrar, edita, acepta con Enter, recupera el nombre desde otra instancia y abre la conversación renombrada. La persistencia comprueba también nombres vacíos, demasiado largos e identificadores inexistentes.

El kit se regeneró con `bin/release` y `makepkg --cleanbuild --force` terminó en `/tmp/trazo-chat-latex-release/trazo-0.7.1-arch`, fuera del checkout. Pasaron las 44 comprobaciones de QtTest. Los 100 archivos del tarball coinciden byte a byte con las fuentes de trabajo y `SHA256SUMS` pasó. El paquete generado es `trazo-0.7.1-9-x86_64.pkg.tar.zst` (SHA-256 `b45e7fdff8bbfe5b32a9608eee51b41712b2dae84c48d899683d6135c7c2fbe3`). Su ejecutable extraído informó `0.7.1`; no se instaló el paquete.
