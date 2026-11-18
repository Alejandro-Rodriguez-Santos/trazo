# Menú del texto seleccionado

El diseño del 18/11/2026 pide abrir el menú con el botón derecho sobre las palabras seleccionadas en modo cursor. Un clic sobre el último tipo de resaltado debe aplicarlo. Pasar el puntero sobre esa fila debe desplegar los tipos y colores disponibles. Se requiere memoria entre usos y comentarios editables sobre los resaltados de texto del PDF. La misma entrega añade atajos para texto, lápiz, cursor y colores y un selector junto al tamaño del texto.

La prueba de interacción Qt abre el menú con una selección real, copia el texto, pasa sobre el último resaltado, cambia el modo y el color y vuelve a aplicarlos. La memoria se comprueba con otro backend. El mismo ensayo comprueba que se mantiene el comportamiento del botón derecho fuera del texto seleccionado. El comentario de la selección crea un resaltado PDF aunque el último tipo usado fuese Sioyek. Véase la [verificación del comentario con Poppler](2026-11-18-comentarios-resaltados.md).

Los atajos de herramienta son `t`, `p`, `c` y `Mayús+C`. El índice pasa a Alt+T, el portal a Alt+P, la búsqueda en el capítulo a g/ y el círculo a Mayús+I. La [guía de teclado](../../src/trazo-0.7.1/README.md) recoge los cambios.

La compilación limpia del [paquete 0.7.1-3](../../trazo-0.7.1-3-x86_64.pkg.tar.zst) pasó las 36 pruebas de QtTest en modo offscreen. Se verificaron las sumas del instalador y el ejecutable empaquetado creó y validó un PDF de dos páginas.
