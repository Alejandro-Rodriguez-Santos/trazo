# Documentación y preparación open source

## Cambios

- README en la raíz con descripción, inicio rápido desde Git y desde el kit, atajos,
  pruebas, privacidad, limitaciones, agradecimientos y licencia.
- Aviso de licencia en la raíz, remitiendo al texto AGPL completo ya existente.
  Se mantiene AGPL-3.0-or-later; no se cambia a MIT ni se hace público el repositorio.
- Cheatsheet y guía de licencias/publicación en docs del programa, incluidas en la
  plantilla del paquete. Corrección del texto antiguo de simulación como único modo
  de IA y de la revisión del paquete indicada en las guías de instalación.
- Distinción explícita entre inspiración funcional de Sioyek y adaptaciones MIT
  documentadas de Omasnap y plantillas Omarchy; inventario de dependencias y pendientes.

## Validación y límites

- Consultados LICENSE de Sioyek, COPYING de MuPDF 1.28.5 y documentación oficial
  de licencias Qt; contrastados scripts, dependencias y registros de procedencia locales.
- Enlaces locales de README, manual y guías nuevas: destinos existentes.
- Kit regenerado con bin/release en /tmp/opencode/trazo-docs-release; las 106
  entradas del tarball coinciden byte a byte con sus fuentes y contienen las guías
  nuevas. Se actualizan el tarball raíz, la receta y SHA256SUMS.
- sha256sum --check SHA256SUMS: cuatro archivos correctos. git diff --check y
  bash -n de las recetas: sin errores.
- No se recompila ni ejecuta QtTest: no cambian fuentes de la aplicación. La nueva
  receta instala las dos guías, pero su instalación en un paquete queda pendiente
  de una compilación limpia futura. No se actualizan los paquetes binarios previos.
- No se cambia el comportamiento de la aplicación ni se instala nada. No se afirma
  una auditoría jurídica o comparativa exhaustiva del código, ni validación de cuentas IA.
- Quedan pendientes clon/compilación en otro equipo, permisos de capturas, revisión
  especializada de secretos y verificación completa de avisos de cada artefacto público.
