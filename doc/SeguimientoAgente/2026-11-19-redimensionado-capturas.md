# Redimensionado y capturas del chat · 19-11-2026

El ancho de cada TextArea participaba directamente en renderQueryResponse. Cada píxel creaba una clave nueva (ancho y cuerpo), volviendo a procesar Markdown y a renderizar MathJax y PNG de las fórmulas en el hilo de interfaz.

Durante el gesto se conserva únicamente el ancho de renderizado rico. El panel, las tarjetas y el ajuste nativo de líneas siguen adaptándose; al soltar se actualizan las fórmulas al ancho final. Los deltas de streaming se acumulan durante el gesto y se publican al soltar.

Las tarjetas usan el ancho disponible de sus listas y calculan su altura a partir de la proporción original, con límite de 240 px para páginas verticales. Las listas toman el alto real de las tarjetas. Los mensajes aprovechan el ancho disponible. Se conserva PreserveAspectFit y la vista previa ampliada.

## Verificación

La prueba dirigida `queryPresentationSelection` pasó: panorámica 1200×280 con ancho >350 px, proporción de altura correcta (tolerancia 0,01), menos de 65 px de metadatos y vista previa abierta. Un gesto real de ocho pasos con una fórmula ancha mantuvo el ancho de renderizado y cero cambios del HTML durante el arrastre; el ancho nativo creció más de 30 px y al soltar se actualizó el HTML. `queryPresentationMarkdown` también pasó.

El kit 0.7.1-12 se regeneró con `bin/release`. Se contrastaron los 104 archivos del tarball con las fuentes de trabajo y se verificaron las cuatro sumas de SHA256SUMS. La compilación limpia separada con `makepkg --cleanbuild --force --noconfirm` terminó con código 0: 50 QtTest y 5 pruebas Python pasaron. El paquete `trazo-0.7.1-12-x86_64.pkg.tar.zst` quedó en la raíz, sin instalar. Se inspeccionaron sus 31 entradas, todas root/root y con el ejecutable presente.

El entorno fakeroot emitió `payload not recognized!` al comprimir documentación, pero makepkg terminó correctamente y la inspección del archivo y sus propietarios pasó.

## Límites

No se ha medido la frecuencia de cuadros de una sesión gráfica real. Durante un arrastre las fórmulas conservan temporalmente su escala anterior, mientras el texto sí se ajusta. El streaming pendiente se muestra al soltar. Las páginas verticales conservan un máximo de 240 px de miniatura; la vista previa permite verlas ampliadas.
