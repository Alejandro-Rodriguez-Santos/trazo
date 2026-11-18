# Cobertura de lectura y edición — Trazo 0.7

Referencia funcional: [Usage de Sioyek](https://sioyek-documentation.readthedocs.io/en/latest/usage.html).
Las acciones de esta tabla están implementadas en el visor y aparecen en `:`.
Los nombres sirven como comandos; los atajos dependen del modo de lectura o dibujo.

| Área | Disponible |
|---|---|
| Archivos | Abrir PDF, explorador integrado, recientes con borrado de la lista, nueva ventana, reutilización de ventana por IPC local. |
| Movimiento | Flechas, j/k/h/l, gg/G, prefijo numérico, Home, pantallas, páginas, índice y capítulos. |
| Zoom | Zoom sobre regiones visibles, ajuste al ancho/alto y ajuste al contenido de texto. |
| Historial | Atrás/adelante, incluidos cambios de documento; historial persistente de comandos y búsquedas con ↑/↓; reapertura en la última página, zoom y desplazamiento. |
| Referencias | Enlaces PDF y vista integrada; inferencia de destinos a partir de referencias textuales. |
| Línea de lectura | Marca visual, avance/retroceso por líneas, desplazamiento visual y línea/recuadro. |
| Búsqueda | `/` hacia delante y `?` hacia atrás desde la posición actual; documento completo, capítulo, rango `<inicio,fin>`, navegación y previsualización de resultados. |
| Marcas | Letras locales y globales; persistencia en los datos de lectura del usuario. |
| Marcadores | Descripciones, listas locales/globales y borrado. `embed_annotations` los incorpora además al índice nativo del PDF. |
| Resaltados | Selección, tipos por letra/color, resaltado automático, listas locales/globales y navegación por tipo. |
| Portales | Origen/destino, vista integrada, salto, borrado y edición de destino. El desplazamiento de la vista integrada actualiza el destino. |
| Menú | Comandos filtrables, atajos, autocompletado y acciones con argumentos. |
| Búsqueda externa | Scholar, Google, DuckDuckGo y otros motores configurables por letra. |
| SyncTeX | Búsqueda inversa y parámetros de búsqueda directa; editor configurable y `--reuse-instance`. |
| Datos | Exportación/importación JSON de datos de lectura; las órdenes ejecutables y los atajos locales quedan fuera de esa importación. |
| Ventanas | Pantalla completa, presentación, dimensiones persistentes y selector de ventanas en Hyprland. |
| Otros | Copia, enlaces desde teclado, colores de lectura, bloqueo horizontal, giro, órdenes en terminal y atajos personalizados. |

## Límites prácticos

- La inferencia de referencias sin enlaces es heurística. La vista la identifica como
  «coincidencia inferida»; un PDF sin destinos puede producir un resultado distinto al
  esperado. Los enlaces internos reales se resuelven a su destino PDF. El encuadre
  de figuras sin límites explícitos se infiere del pie y de los bloques gráficos cercanos.
- SyncTeX requiere el ejecutable `synctex` y el `.synctex` o `.synctex.gz` del documento.
  En esta máquina `synctex` no está instalado. Se ha comprobado el transporte de los
  argumentos entre ventanas, pero falta una prueba con un proyecto LaTeX real.
- El selector de ventanas usa Hyprland; abrir ventanas y reutilizarlas no depende de él.
- Los buscadores externos son servicios ajenos. Otros destinos, incluida una biblioteca
  por la letra `l`, se configuran con `set_search_engine letra URL`.
- La persistencia de lectura usa `reader.json` en los datos de la aplicación. Su JSON
  exportado es el de Trazo; no importa directamente los ficheros SQLite de Sioyek.
- Los colores oscuros/personalizados son un filtro de visualización. No cambian las
  páginas del PDF ni sus plantillas al guardar.

## Edición añadida

| Función | Representación guardada |
|---|---|
| Lápiz y goma blanca | Anotaciones PDF Ink; la goma blanca superpone tinta blanca reversible. |
| Texto directo | FreeText de 2 a 144 pt. Qt dibuja las letras y el cursor durante la edición. MuPDF genera la apariencia guardada. El selector de color también actúa sobre un cuadro seleccionado. |
| Notas adhesivas | Anotaciones PDF Text con Markdown original editable, vista de títulos/negrita al pasar el cursor e icono arrastrable. |
| Subrayado/resaltado | Anotaciones PDF con cuadriláteros de texto reales. |
| Figuras | Rectángulo, círculo y flecha recta como apariencias vectoriales PDF Stamp; selección, movimiento y tamaño. |
| Selección de anotaciones | Lazo y marco rectangular para mover o borrar grupos de trazos, figuras, texto y notas con una sola operación de deshacer. |
| Imágenes pegadas | Sello PDF con la imagen incrustada, movimiento, deshacer y rehacer. |
| Plantillas | Páginas PDF A4 nuevas con contenido blanco, cuadrícula de 5 mm o líneas. |

Las plantillas son contenido real del documento. Se insertan detrás de la página actual
y permiten escribir encima; no son un fondo configurable del visor. La inserción y el
giro tienen deshacer/rehacer, y las referencias de lectura se desplazan al insertar páginas.

## Código reutilizado de Omasnap

[Omasnap](https://github.com/omacom/omasnap), revisión
`008a3d1ecb8c67b6709ff2fbcd6da1290b2944ee` (MIT, Tobi Lütke): geometría calibrada de
flecha estándar y restricciones de extremos. El código de geometría heredado
conserva variantes para compatibilidad interna; el menú ofrece la flecha estándar. La geometría se comparte entre la previsualización y la apariencia PDF.
El icono de Cursor adapta también su trazo de selección. Los avisos de licencia se
conservan en `THIRD_PARTY.md` y `runtime/licenses/Omasnap-MIT.txt`.

Atajos en contexto de dibujo: A flecha recta, R rectángulo, C círculo,
F lápiz, H resaltador, T texto y V Cursor. Mayús restringe las proporciones/ángulos;
Alt centra la figura; 1–8 cambian de color. El modo de lectura conserva los atajos
homónimos de Sioyek. El selector de figuras permite usar estos atajos al abrirlo.
