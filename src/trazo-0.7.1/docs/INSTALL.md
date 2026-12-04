# Instalar Trazo en otro Arch Linux u Omarchy

El kit `trazo-0.7.1-arch-installer.tar.gz` contiene el código de Trazo 0.7.1,
un `PKGBUILD`, el instalador y sus sumas SHA-256. Se compila en el ordenador
de destino y se instala como un paquete normal de pacman. Requiere Internet
para las dependencias que falten. No necesita Omarchy, AUR ni copiar las
bibliotecas de otro equipo.

## Pasos en el ordenador de destino

1. Copia el kit a ese ordenador y abre una terminal en su carpeta.
2. Actualiza Arch e instala las herramientas de compilación:

   ```sh
   sudo pacman -Syu --needed base-devel
   ```

3. Extrae el kit y ejecuta el instalador como usuario normal:

   ```sh
   tar -xzf trazo-0.7.1-arch-installer.tar.gz
   cd trazo-0.7.1-arch
   ./instalar.sh
   ```

El instalador comprueba los archivos con SHA-256. `makepkg` instala las
dependencias necesarias, compila, ejecuta las pruebas y pide los permisos de
pacman para instalar el paquete. El resultado `trazo-0.7.1-11-<arquitectura>.pkg.tar.zst`
queda en esta carpeta. Trazo aparece en el lanzador y entre las aplicaciones
para abrir PDF. No se cambia el lector predeterminado.

Comprueba la instalación:

```sh
trazo --version
trazo open /ruta/al/documento.pdf
```

Para una comprobación sin interfaz, crea un PDF de ejemplo y valídalo:

```sh
trazo demo /tmp/trazo-ejemplo.pdf
trazo check /tmp/trazo-ejemplo.pdf --json
trazo render /tmp/trazo-ejemplo.pdf /tmp/trazo-ejemplo.png --json
```

## Requisitos y selector de archivos

El recetario requiere Qt 6.9 o posterior, MuPDF 1.28.5 o posterior y un escritorio
con soporte gráfico de Qt. Las bibliotecas se obtienen de los repositorios
configurados de Arch. Se admite `x86_64` y se incluye el recetario para `aarch64`;
la validación de esta entrega se realiza en `x86_64`.

Para Ctrl+O y Guardar como, el escritorio necesita un backend de
`xdg-desktop-portal` que ofrezca selector de archivos. Omarchy normalmente ya lo
incluye. En un Arch con gestor de ventanas sin uno, puedes usar:

```sh
sudo pacman -S --needed xdg-desktop-portal-gtk
```

En Plasma o GNOME usa el backend de ese escritorio (`xdg-desktop-portal-kde`
o `xdg-desktop-portal-gnome`). La sesión debe tener su D-Bus de usuario y su
servicio de portal funcionando. Abrir PDF por argumento o arrastrarlos no
requiere el selector de archivos.

En Omarchy se sigue su tema e idioma. En otro escritorio se usa el tema de
reserva y el idioma del sistema; se incluyen español e inglés de origen.
No se modifican archivos de configuración del escritorio al instalar.

## Trackpad en el nuevo equipo

Empieza con la configuración de ese equipo y ajusta en Trazo con `:`:

```text
set_scroll_speed 1
set_scroll_speed 2
set_scroll_speed 3
```

El valor inicial es 3. No copies automáticamente la regla de Hyprland de este
portátil: compensaba un factor global de scroll de 0.1 y puede resultar demasiado
rápida en otro trackpad. El paquete contiene las correcciones de inercia y
pellizco; la calibración local se hace en el destino.

## Actualizar o desinstalar

Para actualizar, utiliza el siguiente kit y repite `./instalar.sh`. El instalador
recompila aunque exista un paquete anterior en la carpeta, para volver a enlazar
con las bibliotecas del sistema de destino.
Para eliminar el paquete:

```sh
sudo pacman -Rns trazo
```

Los PDF y los datos personales de Trazo permanecen en las carpetas del usuario.
El kit distribuye el programa y su código; no copia PDF, recientes, marcas,
portales ni posiciones de lectura personales a la máquina nueva.

Si vienes de `bin/install-user`, esa copia de usuario puede tener prioridad sobre
`/usr/bin/trazo` y sobre la entrada de lanzador del paquete. Comprueba `type -a trazo`.
Retira el enlace `~/.local/bin/trazo` y la entrada `~/.local/share/applications/trazo.desktop`
solo si corresponden a aquella instalación manual. Conserva los datos de
`~/.local/share/trazo/`; no borres esa carpeta para migrar.

## Regenerar el kit desde el proyecto

En el ordenador de desarrollo se necesita Python 3 para exportar el kit:

```sh
bin/release
```

Los archivos de transferencia aparecen en `dist/`. `VERSION` define la versión
del programa y del recetario. `pkgbuild/PKGBUILD.in` es la plantilla; la exportación
genera el recetario con el checksum real y actualiza también `pkgbuild/PKGBUILD`.
No se usan checksums `SKIP` en la entrega.

Para crear un paquete directamente desde el proyecto, con las dependencias
del sistema disponibles:

```sh
bin/package --syncdeps
```

Para crearlo e instalarlo:

```sh
bin/install
```

El empaquetado fuerza `TRAZO_MUPDF=system`, de modo que la existencia de un
`runtime/` de desarrollo no cambia sus dependencias. Tras un cambio de ABI de
MuPDF en Arch, vuelve a ejecutar el instalador para recompilar el paquete.
El paquete se instala en `/usr`; no contiene rutas del ordenador de desarrollo
ni configura una variable `LD_LIBRARY_PATH` para ejecutarse.

Las respuestas del chat renderizan fórmulas delimitadas por `$…$`, `\(…\)`,
`$$…$$` y `\[…\]` con MathJax incluido localmente. No necesitan TeX, Node.js
ni conexión. El historial permite renombrar conversaciones y conserva el nombre
al reiniciar.

Las conexiones IA opcionales requieren Python y python-cryptography, incluidos como dependencias. Consulta [conexiones IA](https://developers.openai.com/siwc/token-sharing-open-source/sign-in) para el acceso mediante ChatGPT; antes de enviar, desactiva el uso de créditos en sus ajustes. Gemini requiere un proyecto gratuito sin facturación; Trazo no puede verificar ese estado desde la clave.
