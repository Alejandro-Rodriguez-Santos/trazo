# Trazo

**Lee con el teclado. Anota sobre el PDF. Guarda en el propio documento.**

![Editor de Trazo](src/trazo-0.7.1/docs/editor.png)

Trazo es un lector y editor de PDF para Linux, escrito en C++17 y Qt Quick,
con MuPDF como motor de PDF. Combina una lectura inspirada en
[Sioyek](https://github.com/ahrm/sioyek) con herramientas de escritura,
selección y anotación.

> **En desarrollo.** La ruta de instalación documentada es Arch Linux/Omarchy;
> la validación existente es en x86_64. Conserva copias de tus PDF importantes:
> `Ctrl+S` modifica el documento abierto. El proyecto aún se está preparando
> para su publicación; no presupongas que hay paquetes públicos descargables.

[Inicio rápido](#inicio-rápido) · [Atajos y comandos](#atajos-y-comandos) ·
[Manual](src/trazo-0.7.1/README.md) · [Licencia](#licencia) ·
[Preparación de la publicación](src/trazo-0.7.1/docs/OPEN_SOURCE.md)

## De dónde nace Trazo

Trazo nace de la admiración por el excelente trabajo original de
**[Sioyek](https://github.com/ahrm/sioyek)**, de ahrm y sus colaboradores.
Su extraordinaria rapidez y su forma de leer y navegar documentos con el teclado
fueron el impulso para este proyecto.

La idea es llevar esa experiencia hacia una versión «hipervitaminada» en funciones
para estudiar y trabajar sobre el PDF: subrayado, resaltado, escritura a mano,
texto, notas y otras herramientas de edición, sin renunciar a una lectura ágil.
**El objetivo es mantener la increíble velocidad de Sioyek e intentar mejorarla
donde sea posible**, no acumular funciones a costa de la fluidez.

Es una aspiración de diseño, no una afirmación de que Trazo ya iguale o supere
su rendimiento: todavía no hay una comparación directa reproducible con Sioyek.
Trazo no se presenta como un fork ni como sustituto oficial; reconoce a Sioyek
como su inspiración principal y recomienda conocer el proyecto original.

## Qué puedes hacer

- Leer por teclado: búsqueda, índice, marcas, marcadores, historial y portales.
- Escribir a mano, resaltar, añadir texto, notas y figuras vectoriales.
- Seleccionar y mover anotaciones con un marco o lazo; pegar imágenes.
- Insertar páginas blancas, rayadas o cuadriculadas dentro del PDF.
- Guardar las anotaciones en el propio PDF, con deshacer/rehacer durante la sesión.
- Consultar fragmentos en un chat con Markdown y fórmulas renderizadas localmente.
  La simulación local no requiere cuenta; las conexiones IA externas son opcionales.

## Inicio rápido

### Compilar y probar sin instalar

En Arch, actualiza el sistema e instala las dependencias:

```sh
sudo pacman -Syu --needed base-devel git pkgconf qt6-base qt6-declarative qt6-svg qt6-wayland libmupdf python python-cryptography ttf-dejavu xdg-desktop-portal poppler-qt6
git clone https://github.com/Alejandro-Rodriguez-Santos/trazo.git
cd trazo/src/trazo-0.7.1
TRAZO_MUPDF=system bin/build
TRAZO_MUPDF=system bin/run open /ruta/a/una-copia.pdf
```

Mientras el repositorio sea privado, clonar requiere una cuenta autorizada.
Qt debe ser 6.9 o posterior y MuPDF 1.28.5 o posterior. Los scripts se ejecutan
como usuario normal; solo pacman necesita permisos de administrador.
`TRAZO_MUPDF=system` evita depender de bibliotecas privadas de desarrollo.
No necesitas Node.js para compilar ni ejecutar: el bundle de MathJax está incluido.

Para el selector de archivos necesitas un backend de `xdg-desktop-portal`
apropiado para tu escritorio. En un gestor de ventanas independiente puedes usar
`xdg-desktop-portal-gtk`; en Plasma o GNOME, el backend de ese escritorio.
Abrir por argumento o arrastrar un PDF no requiere ese selector.

### Instalar como paquete de Arch

Desde la raíz del repositorio:

```sh
./instalar.sh
trazo --version
trazo open /ruta/a/una-copia.pdf
```

El instalador verifica las sumas del kit, compila el tarball de fuentes versionado,
ejecuta las pruebas e instala mediante pacman. No instala directamente los archivos
sueltos de `src/`: si los has modificado, regenera primero el kit siguiendo
[la guía de instalación](INSTALAR.md#regenerar-el-kit-desde-el-proyecto).

Para quitar el paquete:

```sh
sudo pacman -Rns trazo
```

Los PDF y los datos del usuario no se eliminan al desinstalar. Otras distribuciones
pueden compilar con dependencias equivalentes, pero aún no hay una receta validada
para ellas. El recetario contempla aarch64, sin validación equivalente a x86_64.

## Primeros pasos

1. Abre una **copia** de un PDF desde el lanzador, por argumento o arrastrándola.
2. Pulsa `:` y busca una acción; `Tab` completa y `Esc` cierra el menú.
3. Usa Cursor para seleccionar texto, o elige Texto, Lápiz o Resaltador en la barra.
4. Guarda con `Ctrl+S`, o usa `Ctrl+Mayús+S` para guardar otra copia.

## Atajos y comandos

Los atajos dependen del foco y del modo. No se ejecutan igual mientras escribes
en un cuadro de texto o en el chat. Las secuencias como `gg` se pulsan en orden.

| Teclas, en lectura | Acción |
|---|---|
| `:` | Buscar y ejecutar comandos |
| `j` / `k` / `h` / `l`, flechas | Desplazarse |
| `gg` / `G` / `12gg` | Inicio / final / página 12 |
| `Espacio` / `Mayús+Espacio` | Bajar / subir una pantalla |
| `/` / `?`, `n` / `N` | Buscar hacia delante / atrás; siguiente / anterior |
| `+` / `−`, `F9` / `F10` | Zoom; ajustar ancho / ancho del texto |
| `Alt+T` | Abrir el índice |
| `m` seguido de una letra | Guardar una marca |
| `b` / `gb` | Añadir / listar marcadores |
| `Ctrl+C` / `Ctrl+V` | Copiar selección / pegar imagen |
| `Ctrl+S` / `Ctrl+Mayús+S` | Guardar / guardar como |
| `Ctrl+Z` / `Ctrl+Mayús+Z` | Deshacer / rehacer |
| `Tab` | Mostrar / ocultar herramientas |
| `F8` / `F11` | Modo oscuro / pantalla completa |

Ejemplos para introducir después de pulsar `:`:

```text
goto_page 12
set_zoom 200
add_bookmark Repasar demostración
add_page_grid
set_scroll_speed 1
bind Ctrl+J next_page
```

Consulta la **[cheatsheet completa](src/trazo-0.7.1/docs/CHEATSHEET.md)** para
edición, búsqueda, portales y comandos de terminal.

## Datos, privacidad e IA opcional

El lector y las herramientas de anotación funcionan sin cuenta. Los datos de lectura
y las conversaciones se guardan en los datos de usuario de Trazo, no en el repositorio.
Las fórmulas del chat se renderizan sin red con MathJax.

Si configuras un proveedor externo, al enviar se transmiten al proveedor el historial
de esa conversación y sus citas/capturas adjuntas. Las credenciales locales se
protegen con permisos de archivo, **no con cifrado en reposo**. No compartas la carpeta
de estado ni incluyas claves, tokens o conversaciones privadas en informes de errores.

Las conexiones OpenAI/Gemini son experimentales: las pruebas existentes usan un
servidor simulado, no acreditan el funcionamiento con cuentas reales. Trazo no puede
garantizar cuotas gratuitas ni verificar los ajustes externos de facturación.
Consulta [los límites y las comprobaciones de las conexiones IA](doc/SeguimientoAgente/2026-11-18-conexion-ia.md).

## Pruebas y desarrollo

Desde `src/trazo-0.7.1/`:

```sh
TRAZO_MUPDF=system bin/test
python3 tests/queryai_test.py
```

QtTest usa un entorno offscreen; las pruebas Python del proveedor usan un servidor
local. Para los casos de reutilización de ventana se necesitan sockets locales.
Estas pruebas no sustituyen comprobar una tableta física, otras distribuciones ni
cuentas reales. Consulta [cobertura y límites](src/trazo-0.7.1/docs/COVERAGE.md),
[trackpad](src/trazo-0.7.1/docs/TRACKPAD.md) y [mediciones](src/trazo-0.7.1/docs/BENCHMARK.md).

Para proponer mejoras, describe el problema, los pasos para reproducirlo, la versión
y el escritorio. Usa PDF sintéticos o con permiso de redistribución, nunca documentos
privados. Se agradecen correcciones pequeñas con sus pruebas; no incorpores código
de terceros sin identificar su origen y licencia.

## Agradecimientos e inspiraciones

- **[Sioyek](https://github.com/ahrm/sioyek), de ahrm y sus colaboradores:** referencia
  principal inspiración de Trazo y un excelente trabajo original cuyo mérito
  queremos reconocer expresamente. Su rapidez y diseño de lectura motivaron este
  proyecto. Es también la referencia funcional para los comandos, las marcas, los
  resaltados por letra, los portales y la consulta de referencias. Su documentación
  guía la [tabla de cobertura](src/trazo-0.7.1/docs/COVERAGE.md).
  Sioyek publica su licencia GNU GPLv3. Estos créditos reconocen la inspiración;
  no afirman que Trazo sea un fork ni una implementación compatible con todos sus datos.
- **[MuPDF](https://github.com/ArtifexSoftware/mupdf), de Artifex y colaboradores:**
  motor de lectura, renderizado y escritura de PDF, bajo AGPLv3 o licencia comercial.
- **[Omasnap](https://github.com/omacom/omasnap), de Tobi Lütke:** geometría de flechas
  e icono de Cursor adaptados bajo MIT; se conservan los avisos originales.
- **[Omarchy](https://github.com/omacom/omarchy), Omacut y Monologue:** plantillas de
  integración de tema e idioma adaptadas bajo MIT, atribuidas a David Heinemeier Hansson.
- **[Qt](https://www.qt.io/)** y **[MathJax](https://www.mathjax.org/):** interfaz nativa
  y renderizado local de fórmulas; sus licencias y avisos se detallan por separado.

Las atribuciones no implican afiliación ni respaldo de esos proyectos.
Consulta [los avisos de terceros](src/trazo-0.7.1/THIRD_PARTY.md) para distinguir
dependencias, código adaptado e inspiración.

## Licencia

Trazo mantiene **AGPL-3.0-or-later**, la licencia ya declarada por el proyecto y
coherente con el uso de MuPDF bajo su opción libre. Puedes usarlo, estudiarlo,
modificarlo y redistribuirlo, incluso comercialmente, respetando sus condiciones.
No se ofrece garantía.

Al distribuir versiones derivadas debes conservar los avisos y facilitar el código
fuente correspondiente bajo los términos aplicables. La AGPL también contempla
ofrecer las fuentes de versiones modificadas a quienes interactúan remotamente con
ellas por red. No obliga a publicar todo cambio estrictamente privado.

Esto **no es dominio público ni una licencia «sin condiciones»**. No se puede
relicenciar el conjunto como MIT ignorando MuPDF o el código ajeno. Tus PDF y
anotaciones no pasan a ser AGPL por abrirlos o guardarlos con Trazo.

[Texto completo de la licencia](src/trazo-0.7.1/LICENSE) ·
[Guía de licencias y preparación de la publicación](src/trazo-0.7.1/docs/OPEN_SOURCE.md)
