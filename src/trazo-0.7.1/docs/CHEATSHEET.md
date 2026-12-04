# Trazo · cheatsheet

Atajos predeterminados. El foco, la herramienta y las asignaciones de `bind`
pueden cambiar su efecto. Las secuencias se pulsan en orden; `Mayús` equivale a
`Shift`. Usa `:` para descubrir las acciones disponibles en tu versión.

## Lectura y búsqueda

| Teclas | Acción |
|---|---|
| `:` / `:42` | Abrir comandos / ir a la página 42 |
| `Tab`, `Intro`, `Esc` en el menú | Completar, ejecutar, cerrar |
| Flechas arriba/abajo en el menú | Recuperar historial de comandos |
| `o` / `O` | Abrir documento / recientes |
| `Ctrl+O` | Explorador integrado de PDF |
| `j` / `k` / `h` / `l`, flechas | Desplazamiento continuo |
| `Espacio` / `Mayús+Espacio` | Bajar / subir una pantalla |
| `gg` / `G` / `12gg` / `Home` | Inicio / final / página 12 / introducir página |
| `Alt+T` / `gc` / `gC` | Índice / capítulo siguiente / anterior |
| `+` / `−` / `F9` / `F10` | Ampliar / reducir / ajustar ancho / ajustar texto |
| `/` / `?` | Buscar hacia delante / hacia atrás |
| `n` / `N` / `g/` | Siguiente / anterior respecto a la dirección elegida / buscar en capítulo |
| `Backspace` / `Mayús+Backspace` | Historial de posiciones atrás / adelante |
| `m` seguido de letra | Guardar marca |
| Acento grave seguido de letra | Recuperar marca |
| `b` / `gb` / `gB` | Añadir marcador / marcadores locales / globales |
| `h` seguido de letra / `gh` / `gH` | Resaltado por tipo / resaltados locales / globales |
| `Alt+P` / `P` / `F12` | Portal: origen y destino / editar destino / panel auxiliar |
| Botón derecho / central sobre una referencia | Vista previa / salto |
| `F7` / `F8` / `F5` / `F11` | Desplazamiento visual / oscuro / presentación / pantalla completa |
| `Tab` sobre el documento | Mostrar / ocultar herramientas |

`h` también es desplazamiento horizontal: su uso como prefijo de resaltado depende
de la selección y del contexto. `?` de búsqueda es una tecla; el botón flotante **?**
de la interfaz abre la consulta sobre el PDF.

## Edición

| Teclas o gesto | Acción |
|---|---|
| `c` / `t` / `p` sobre el documento | Cursor / Texto / Lápiz |
| `Mayús+C` | Paleta de colores |
| `Ctrl+C` / `Ctrl+V` | Copiar selección / pegar imagen |
| `Ctrl+U` / `Ctrl+Mayús+H` | Subrayar / resaltar texto seleccionado |
| Botón derecho sobre texto seleccionado | Menú de resaltado y comentario |
| Doble clic o `Intro` sobre un cuadro de texto | Editar el cuadro |
| `Esc`, `Ctrl+Intro` o clic fuera al editar texto | Confirmar |
| `Ctrl+Esc` al editar texto | Cancelar la edición |
| `Supr` sobre una anotación seleccionada | Eliminar |
| `Ctrl+Alt+R` / `Ctrl+Alt+L` | Selección rectangular / lazo |
| `Ctrl+Z` / `Ctrl+Mayús+Z` | Deshacer / rehacer |
| `Ctrl+S` / `Ctrl+Mayús+S` | Guardar el PDF abierto / guardar como |
| `Mayús` al dibujar figuras / `Alt` | Restringir proporciones o ángulos / centrar |
| `Ctrl+rueda` / pellizco | Zoom alrededor del puntero / del gesto |

En contexto de dibujo están disponibles `A` (flecha), `R` (rectángulo),
`C` (círculo), `F` (lápiz), `H` (resaltador), `T` (texto), `V` (Cursor)
y `1`–`8` para colores. No confundas esos atajos con los del modo de lectura.
La goma blanca **no censura de forma segura**: el contenido sigue debajo.

## Comandos de la paleta

Pulsa `:` e introduce una orden, sin los acentos de código:

| Comando | Efecto |
|---|---|
| `goto_page 12` | Ir a la página 12 |
| `set_zoom 200` | Zoom al 200 % |
| `search <20,30>energía` | Buscar en un rango de páginas |
| `search_results` | Listar coincidencias |
| `toggle_search_highlights` | Mostrar / ocultar coincidencias |
| `set_mark a` | Guardar marca a |
| `add_bookmark Repasar demostración` | Crear marcador con descripción |
| `add_page_grid` | Insertar una hoja cuadriculada |
| `select_ink_lasso` / `select_ink_rectangle` | Seleccionar anotaciones |
| `whiteout` | Elegir goma blanca, no redacción segura |
| `set_scroll_speed 1` | Ajustar sensibilidad; valor inicial 3 |
| `bind Ctrl+J next_page` | Asignar un atajo persistente |
| `embed_annotations` | Incorporar marcadores al índice del PDF y guardar |

## Terminal

```sh
trazo --version
trazo open documento.pdf
trazo --new-window documento.pdf
trazo --reuse-instance documento.pdf
trazo check documento.pdf --json
trazo render documento.pdf primera-pagina.png --json
trazo demo ejemplo.pdf
trazo --reuse-instance documento.pdf --forward-search-file fuente.tex --forward-search-line 42
```

`check`, `render` y `demo` funcionan sin pantalla. SyncTeX necesita sus archivos
auxiliares y el ejecutable externo. El [manual](../README.md) explica el guardado,
los modos de selección y los límites de cada herramienta.
