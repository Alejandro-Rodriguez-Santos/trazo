# Tareas de Trazo

- [x] Recolorear un cuadro seleccionado, deshacer, guardar y reabrir. [Pruebas de texto](../SeguimientoAgente/2026-11-18-cuadros-de-texto.md)
- [x] Recuperar el color y grosor de las herramientas al alternarlas y al reiniciar. [Pruebas de preferencias](../SeguimientoAgente/2026-11-18-herramientas.md)
- [x] Alinear el cursor y seguir escribiendo tras pulsar los botones de tamaño. [Pruebas del editor](../SeguimientoAgente/2026-11-18-cuadros-de-texto.md)
- [x] Pegar imágenes, guardar y medir su coste al desplazar la vista. [Pruebas y mediciones](../SeguimientoAgente/2026-11-18-pegar-imagenes.md)
- [x] Regenerar el [kit de fuentes](../../trazo-0.7.1.tar.gz) y el [paquete de Arch](../../trazo-0.7.1-2-x86_64.pkg.tar.zst). La compilación limpia mediante makepkg pasó las 33 comprobaciones de QtTest. El ejecutable extraído creó, validó y renderizó un PDF de dos páginas. Se verificaron las [sumas del instalador](../../SHA256SUMS).
- [x] Validar y empaquetar el menú contextual, los comentarios, los atajos y la barra de texto. [Seguimiento](../SeguimientoAgente/2026-11-18-menu-seleccion.md)

- [x] Verificar indicador de comentario, Markdown y controles de resaltado. El paquete 0.7.1-4 pasó las 36 pruebas en compilación limpia. [Comentarios](../SeguimientoAgente/2026-11-18-comentarios-resaltados.md) y [menú e iconos](../SeguimientoAgente/2026-11-18-menu-seleccion.md).

- [x] Colocar el indicador fuera del resaltado y abrir la vista previa al pasar sobre texto o nota adhesiva. Las 36 pruebas de la compilación limpia de 0.7.1-5 pasaron. [Seguimiento](../SeguimientoAgente/2026-11-18-comentarios-resaltados.md)

## Consulta sobre el PDF · prototipo local

- [x] **Entrada.** Situar un botón flotante «?» sobre el lector. Al pulsarlo aparecen exactamente dos opciones, «Seleccionar región» y «Seleccionar texto». La selección comienza después de elegir el modo.
- [x] **Seleccionar región.** Mantener pulsado el botón izquierdo, rodear a mano alzada el párrafo, imagen, gráfico o fórmula y soltar para cerrar el contorno. Transformar el trazo a coordenadas de página, rasterizar el área delimitadora con `previewRegion` y enmascarar el exterior del contorno. Mostrar una miniatura de la imagen resultante. Una futura IA con visión podrá interpretar tanto el contenido visual como el texto que aparezca en él. El OCR local no es un requisito.
- [x] **Seleccionar texto.** Reutilizar la interacción del modo Cursor. Al terminar el arrastre, recoger las palabras seleccionadas con `Backend::selectedText()` y conservar la página y los cuadriláteros. Mostrar la cita tal como se consultará. Esc cancela cualquiera de las dos selecciones.
- [x] **Chat flotante.** Al completar la selección, abrir una ventana superpuesta al PDF con la cita o miniatura, número de página, conversación, campo de pregunta y acción de enviar. Mantener el fragmento como contexto para las preguntas sucesivas aunque el lector se desplace. La selección es temporal. Los frames quedan fuera del alcance.
- [x] **Preguntas sugeridas.** Ofrecer «Explícame esto paso a paso», «¿Por qué es importante?», «¿Con qué otros conceptos se relaciona?» y «Dame un ejemplo». Pulsar una sugerencia rellena la pregunta para revisarla y editarla antes de enviarla.
- [x] **Primera validación sin conexión.** Probar ambos recorridos con respuestas simuladas locales, sin cuentas, claves, tráfico de red ni llamadas de pago. Comprobar una frase, un párrafo multilínea, una imagen y una fórmula a distintos niveles de zoom, el recorte exacto, la cancelación y dos preguntas seguidas sobre el mismo fragmento. La elección y conexión de un proveedor quedan para una decisión posterior.

[Seguimiento del diseño](../SeguimientoAgente/2026-11-18-consulta-flotante.md)

- [ ] Decidir en una entrega futura si se conecta un proveedor con visión y cómo se gestiona el consentimiento y el coste.
