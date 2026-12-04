# Seguimiento del final del chat

El ListView de mensajes conserva un estado explícito de seguimiento. Al recibir nuevas entradas o cambiar la altura de una respuesta, espera a que Qt actualice el layout y sitúa el final visible solo si ese estado sigue activo. Esto cubre respuestas incrementales aunque no cambie el número de mensajes y reajustes de ancho/alto del panel.

La rueda, el trackpad, el arrastre y la barra permiten abandonar el final. Subir durante la generación suspende el seguimiento; volver manualmente abajo lo reactiva. Abrir una conversación sitúa su final. Enviar desde una posición anterior respeta la lectura y no fuerza el salto.

## Pruebas

`bin/test floatingQueryChatFollowsGrowingAnswer floatingQueryChatControls` pasó las dos pruebas funcionales (cuatro con inicialización y limpieza) en Qt Quick offscreen. La prueba nueva comprueba desbordamiento, crecimiento sin cambiar el número de entradas, rueda hacia arriba, crecimiento con seguimiento suspendido, regreso al final y una entrada posterior. La prueba de controles existente sigue pasando.

La primera ejecución detectó que un WheelHandler meramente observador impedía el movimiento en esta composición; se sustituyó por desplazamiento explícito limitado al rango del ListView, con deltas de píxel y ángulo.

## Límites

La prueba simula actualizaciones incrementales del modelo; la conexión real del proveedor pertenece al trabajo de IA. No se generaron tarball ni paquete en esta tarea. Los gestos físicos de pantalla táctil no se han probado en hardware; se conserva el movimiento nativo de Flickable y se observa su estado para seguir o suspender el final.
