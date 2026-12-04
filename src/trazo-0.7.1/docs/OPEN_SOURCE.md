# Licencias y preparación de una publicación libre

Revisión documental: 2026-12-04. Esta guía describe lo observado, no constituye
asesoramiento jurídico ni una certificación exhaustiva de procedencia.

## Licencia actual

Trazo ya declara **AGPL-3.0-or-later** en su README y recetario; el texto completo
está en [LICENSE](../LICENSE). Se mantiene esa elección. El programa enlaza con
MuPDF, cuya distribución libre utiliza AGPLv3; Artifex ofrece también licencias
comerciales, que este proyecto no presupone tener.

No cobrar por una aplicación no elimina las condiciones de sus dependencias.
Publicar sin licencia tampoco la convierte en libre: por defecto no concede
permiso general para copiar, modificar y redistribuir.

Con AGPL se permite usar, modificar, compartir y también vender copias, siempre
que se respeten sus condiciones. Al distribuir binarios hay que facilitar el
código fuente correspondiente y las instrucciones necesarias en los términos
de la licencia, conservar avisos e identificar las modificaciones. La sección 13
contempla ofrecer fuentes a usuarios que interactúan remotamente con versiones
modificadas por red. No exige publicar cambios de uso estrictamente privado.
El programa se ofrece sin garantía; los PDF del usuario no se relicencian al usarlo.

Una licencia permisiva como MIT encajaría mejor con «sin copyleft», pero no elimina
las obligaciones de MuPDF ni permite relicenciar código de terceros. Cambiar esa
situación requeriría estudiar otras dependencias o permisos de sus titulares,
no sustituir simplemente el archivo LICENSE.

## Inventario y procedencia

| Componente | Papel observado | Licencia / actuación |
|---|---|---|
| MuPDF | Motor PDF enlazado | AGPLv3; revisar los avisos de la versión exacta distribuida. No se incluye la biblioteca en el kit Arch. |
| Qt 6 | Core, GUI, QML, Quick, Quick Controls, DBus, Concurrent, Network, SVG | Opciones LGPLv3/GPLv3/comercial según módulo y versión; comprobar los paquetes concretos al distribuir. No suponer que todo Qt tiene una única licencia. |
| Sioyek | Referencia funcional documentada para lectura y comandos | Su repositorio incluye GNU GPLv3. La revisión local identifica inspiración, no acredita una auditoría comparativa completa de código. Si aparece código copiado, registrar origen, versión, avisos y términos GPL aplicables. |
| Omasnap | Geometría de flechas e icono de Cursor adaptados | MIT; atribución y texto conservados. Revisión de origen registrada en COVERAGE.md. |
| Plantillas Omarchy / Omacut / Monologue | Tema e idioma adaptados | MIT; aviso conservado en THIRD_PARTY.md. |
| MathJax 3.2.2 y parser mhchem | Bundle JavaScript y contornos de fuentes para fórmulas | Apache-2.0; licencia local, avisos en el bundle e inputs de reconstrucción incluidos. Verificar los avisos/NOTICE que correspondan a cada release. |
| cmark-gfm | Biblioteca opcional del entorno de desarrollo descrita en los avisos | Licencia y atribuciones completas en runtime/licenses/cmark-gfm-COPYING; no figura como dependencia directa en trazo.pro ni en el PKGBUILD actual. |
| Python / cryptography | Intérprete y dependencia del helper IA | Obtenidos del sistema; conservar sus términos si se redistribuyen, en lugar de asumir que la licencia de Trazo los sustituye. |

Los componentes MIT y Apache mantienen sus licencias y atribuciones aunque formen
parte de una distribución AGPL. Lo mismo vale para las porciones GPL de terceros:
no se debe borrar su procedencia ni presentar todo el código ajeno como original.
Los avisos detallados están en [THIRD_PARTY.md](../THIRD_PARTY.md).

## Antes de hacer público el repositorio

- [ ] Completar la comprobación de procedencia: cualquier fragmento tomado de Sioyek
  u otros proyectos debe tener origen, revisión, licencia y avisos identificados.
- [ ] Revisar el historial con un detector especializado de secretos y verificar que
  no hay PDF privados, tokens, conversaciones o registros personales. Una búsqueda
  de patrones no es una garantía suficiente por sí sola.
- [ ] Revisar permisos sobre capturas e imágenes, incluidos los PDF visibles en ellas;
  sustituir material ajeno sin permiso claro por ejemplos sintéticos redistribuibles.
- [ ] Probar un clon limpio en un Arch x86_64 independiente del equipo de desarrollo,
  con dependencias del sistema, compilación y pruebas completas.
- [ ] Comprobar la tabla de atajos con la interfaz y una tableta real; mantener
  explícitos los límites de SyncTeX, aarch64 y otras distribuciones.
- [ ] Revisar las conexiones IA con la documentación vigente del proveedor y pruebas
  reales autorizadas, sin prometer gratuidad ni acceso universal.
- [ ] Comprobar las licencias y avisos exactos de las bibliotecas y del bundle MathJax;
  registrar fuentes y versiones necesarias para reproducir cada artefacto.
- [ ] Antes de distribuir binarios, verificar la disponibilidad efectiva del código
  correspondiente y los avisos para los destinatarios. Un enlace a un repo privado
  inaccesible para ellos no sirve como descarga de fuentes.
- [ ] Revisar los avisos legales que debe mostrar la interfaz bajo las licencias
  aplicables y la instalación de esos avisos dentro de los paquetes.
- [ ] Preparar una versión etiquetada, fuentes y sumas verificadas; documentar qué
  plataformas se han probado. Decidir la publicación del repo en un paso separado.

Esta lista no hace público el repositorio ni afirma que todo esté resuelto.

## Fuentes consultadas

- [Licencia de Sioyek](https://github.com/ahrm/sioyek/blob/main/LICENSE).
- [Licencia de MuPDF 1.28.5](https://github.com/ArtifexSoftware/mupdf/blob/1.28.5/COPYING)
  y [opciones de Artifex](https://artifex.com/licensing/).
- [Licencias de Qt](https://doc.qt.io/qt-6/licensing.html).
- [GNU AGPLv3](https://www.gnu.org/licenses/agpl-3.0.html).
- [MathJax 3.2.2](https://github.com/mathjax/MathJax-src/tree/3.2.2).
