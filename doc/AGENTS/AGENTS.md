# Trabajo en el kit de Trazo

Este directorio contiene el kit de instalación de Arch. El proyecto Qt y MuPDF se edita en `src/trazo-0.7.1/`. La instalación limpia extrae el tarball de fuentes. Después de modificar el programa, regenera ese archivo, la receta y las sumas con `bin/release` del proyecto y contrasta el paquete con esas fuentes. Ejecuta makepkg en un directorio separado para proteger las fuentes de trabajo durante una compilación limpia.

Los requisitos de este incremento proceden del encargo del 18 de noviembre de 2026. La [lista de tareas](TODO.md) enlaza la evidencia de cada cambio. La [guía de instalación](../../INSTALAR.md) describe el kit. Las pruebas de interacción usan QtTest con Qt Quick en modo offscreen y las pruebas de persistencia se realizan sobre PDF temporales.

El historial Git es local y empieza con Trazo 0.7.1-3 en la rama main. Se versionan el código, el seguimiento, el instalador y su tarball de fuentes verificado. Los binarios de Arch y directorios de compilación se regeneran localmente. La consulta flotante permite simulación local y conexiones opcionales OpenAI/Gemini. Los requisitos de uso sin gasto adicional, las comprobaciones manuales de créditos/facturación y las limitaciones se documentan en [conexiones IA](../SeguimientoAgente/2026-11-18-conexion-ia.md).
