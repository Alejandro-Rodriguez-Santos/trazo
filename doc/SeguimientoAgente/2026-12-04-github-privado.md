# Publicación privada en GitHub

## Cambios

- Preparación del repositorio local para publicarlo como `Alejandro-Rodriguez-Santos/trazo`, privado, conservando el historial de `main` y los cambios actuales del proyecto.
- Exclusión de cachés Python y del archivo de distribución del instalador. Se mantienen las exclusiones de paquetes Arch y directorios de compilación, y el tarball de fuentes ya versionado.

## Comprobaciones y limitaciones

- Revisión de patrones habituales de credenciales y claves privadas en los archivos candidatos, el historial alcanzable desde `main` y los tarballs de fuentes: sin coincidencias. Esta revisión no garantiza la ausencia de todo tipo de secreto.
- No se modifica la aplicación ni se ejecutan pruebas funcionales; el cambio se limita a preparar su publicación.
- Solo se publica `main`, no las referencias internas de checkpoints de herramientas.
