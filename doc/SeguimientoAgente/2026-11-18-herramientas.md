# Preferencias de dibujo

Abierto el 18/11/2026. Se requiere que alternar entre lápiz y resaltador conserve el color y el grosor de ambos. La configuración se integra en el estado de lectura ya existente para recuperarla también en otra sesión.

El flujo parte de la [barra y los comandos](../../src/trazo-0.7.1/src/Main.qml) y guarda las preferencias en [ReaderController.qml](../../src/trazo-0.7.1/src/ReaderController.qml). La restauración de una herramienta debe actualizar la barra sin aplicar el color a un objeto seleccionado.

## Verificación

La prueba `drawingToolStylesSurviveSwitchesAndRestart` del [conjunto QtTest](../../src/trazo-0.7.1/tests/trazo_tests.cpp) ejercita el selector, el atajo de color y los comandos, alterna varias herramientas y abre una segunda instancia del backend. La goma blanca recuerda el grosor. La goma de trazos usa un radio fijo. El tamaño elegido para un cuadro de texto se recupera al crear otro.

## Atajos del documento

`t` activa Texto, `p` activa Lápiz, `c` activa Cursor y `C` abre la paleta de tinta. El índice pasa a Alt+T, la creación de portales a Alt+P, la búsqueda en el capítulo a `g/` y Círculo a Mayús+I. `P` sigue editando el destino del portal. Las teclas siguen funcionando como letras dentro del editor y como sufijos después de un prefijo válido. Las asignaciones definidas con `bind` pueden sustituir el atajo de una tecla.

La prueba `drawingToolStylesSurviveSwitchesAndRestart` en Qt Quick offscreen comprueba las cuatro teclas, el círculo, una asignación personalizada de `c`, `gC`, `g/` y la marca nombrada con `m` seguida de `p`. La prueba usa las teclas que recibe Qt. La captura de combinaciones Alt por el gestor de ventanas depende de la configuración del escritorio.
