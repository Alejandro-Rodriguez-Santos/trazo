# Edición de cuadros de texto

Abierto el 18/11/2026. Al seleccionar una anotación FreeText, la paleta debe cambiar el color de sus letras. Durante la escritura, el texto, la selección y el cursor deben compartir las métricas de Qt. El ajuste del tamaño con el ratón debe devolver el foco al texto.

El código relevante está en el [editor superpuesto](../../src/trazo-0.7.1/src/PlacedTextEditor.qml), la [paleta](../../src/trazo-0.7.1/src/Main.qml), la [edición de anotaciones](../../src/trazo-0.7.1/src/editorfeatures.cpp) y el [render de página](../../src/trazo-0.7.1/src/backend.cpp).

## Verificación

En un cuadro seleccionado, el cambio de color conserva el texto, el rectángulo, el tamaño y el nombre del recurso de fuente. Durante la edición de un cuadro existente, el render omite esa anotación y el editor de Qt presenta el texto sobre la página. Los cuadros nuevos ajustan su altura al contenido. Los botones + y − devuelven el foco al punto de inserción y Esc confirma también las últimas teclas pendientes.

Las [pruebas de regresión](../../src/trazo-0.7.1/tests/trazo_tests.cpp) comprueban el cambio por paleta y por comando, deshacer, rehacer, cancelar y guardar/reabrir un PDF con fuente distinta de la predeterminada. La interacción QtTest incluye pulsar +, escribir un espacio entre dos palabras y pulsar −. La captura del ensayo de dos líneas permite comprobar que la cuadrícula de la página sigue visible detrás del texto.

## Controles flotantes de texto

La barra del cuadro agrupa el tamaño y seis colores. El tamaño admite valores de 2 a 144 pt. Cambiar el tamaño con los botones o elegir una muestra actualiza el cuadro y devuelve el foco a su punto de inserción. Estos ajustes se guardan como preferencias de Texto. El selector de muestras propio está disponible durante la edición de FreeText. La orden `set_color` admite valores hexadecimales adicionales.

La prueba `realQmlInteraction` hace clic sobre el botón y una muestra del selector, comprueba el color usado por el cuadro y su registro en las preferencias, confirma la posición del cursor y sigue escribiendo con las letras de los atajos. La prueba se realiza con Qt Quick offscreen.

La ampliación del 18/11/2026 añade la paleta de color a la barra flotante del tamaño. La prueba de interacción ejercita la selección del color durante la escritura, la recuperación del foco y la memoria del ajuste. Véase el [seguimiento de la entrega](2026-11-18-menu-seleccion.md).
