# Tareas de Trazo

- [x] Recolorear un cuadro seleccionado, deshacer, guardar y reabrir. [Pruebas de texto](../SeguimientoAgente/2026-11-18-cuadros-de-texto.md)
- [x] Recuperar el color y grosor de las herramientas al alternarlas y al reiniciar. [Pruebas de preferencias](../SeguimientoAgente/2026-11-18-herramientas.md)
- [x] Alinear el cursor y seguir escribiendo tras pulsar los botones de tamaño. [Pruebas del editor](../SeguimientoAgente/2026-11-18-cuadros-de-texto.md)
- [x] Pegar imágenes, guardar y medir su coste al desplazar la vista. [Pruebas y mediciones](../SeguimientoAgente/2026-11-18-pegar-imagenes.md)
- [x] Regenerar el [kit de fuentes](../../trazo-0.7.1.tar.gz) y el [paquete de Arch](../../trazo-0.7.1-2-x86_64.pkg.tar.zst). La compilación limpia mediante makepkg pasó las 33 comprobaciones de QtTest. El ejecutable extraído creó, validó y renderizó un PDF de dos páginas. Se verificaron las [sumas del instalador](../../SHA256SUMS).
- [x] Validar y empaquetar el menú contextual, los comentarios, los atajos y la barra de texto. [Seguimiento](../SeguimientoAgente/2026-11-18-menu-seleccion.md)

- [x] Verificar indicador de comentario, Markdown y controles de resaltado. El paquete 0.7.1-4 pasó las 36 pruebas en compilación limpia. [Comentarios](../SeguimientoAgente/2026-11-18-comentarios-resaltados.md) y [menú e iconos](../SeguimientoAgente/2026-11-18-menu-seleccion.md).

- [x] Colocar el indicador fuera del resaltado y abrir la vista previa al pasar sobre texto o nota adhesiva. Las 36 pruebas de la compilación limpia de 0.7.1-5 pasaron. [Seguimiento](../SeguimientoAgente/2026-11-18-comentarios-resaltados.md)

## Pendiente de diseño e implementación futura

- [ ] Consultar a una IA sobre una selección. Propuesta para una primera versión:
  1. Añadir «Preguntar sobre la selección» al menú contextual. Al abrir el panel, tomar una copia del texto de `Backend::selectedText()`, la página y los cuadriláteros seleccionados. Mantener esa referencia aunque el usuario desplace la vista.
  2. Mostrar el fragmento y un campo para la pregunta, con «Explícamelo» como punto de partida. Para fórmulas cuya extracción pierda fracciones o exponentes, ofrecer una vista previa del recorte de la página usando `previewRegion`. Adjuntar esa imagen solo por elección del usuario y con un proveedor que admita imágenes. Si el PDF es un escaneo sin texto, una futura selección rectangular podría reutilizar el mismo flujo.
  3. Empezar con un único proveedor configurable tras una interfaz pequeña en C++ con Qt Network. Separar destino local o remoto, modelo y credenciales de los datos del documento. Mostrar el destino y el contenido que se enviará antes de que el usuario pulse Enviar. Enviar únicamente la pregunta, el fragmento y el recorte elegido. Mantener las claves en el almacén de secretos del sistema.
  4. Mostrar la respuesta en un panel de solo lectura con Markdown básico, referencia a la página y opción de cancelar. La petición debe ser asíncrona y poder fallar o reintentarse sin bloquear la lectura ni modificar el PDF. Tratar el fragmento como material citado y la respuesta como texto para mostrar.
  5. Validar con un proveedor simulado una frase, un párrafo multilínea y una fórmula. Comprobar la carga útil enviada, la cancelación, un fallo de red y el cambio de documento mientras llega una respuesta. Decisiones pendientes antes de implementar: proveedor inicial y soporte de imágenes.
