# Conexiones IA · 18 de noviembre de 2026

Implementadas conexiones opcionales desde «Conexiones IA» del chat. La simulación local sigue disponible y los perfiles locales anteriores se conservan como simulaciones. Los modelos reales se descubren en el catálogo de cada cuenta y se identifican como OpenAI o Gemini. Conectar no envía el PDF: Enviar transmite el historial de esa conversación y sus citas/capturas PNG al proveedor seleccionado. Las preguntas sucesivas conservan el contexto. La respuesta llega incrementalmente, respetando el seguimiento de desplazamiento del chat. Solo se guarda el turno tras la finalización confirmada; al fallar o cancelar se conserva el borrador para reintentarlo manualmente.

## OpenAI

Se siguió la documentación oficial OpenAI Docs consultada el día del cambio:

- [Registro y OAuth OSS](https://developers.openai.com/siwc/token-sharing-open-source/sign-in): registro dinámico de Trazo, host UUID persistente, navegador del sistema en auth.openai.com, callback exclusivamente 127.0.0.1, state, nonce y PKCE S256. No hay formulario de contraseña embebido ni credenciales de otros clientes.
- [Modelos e inferencia](https://developers.openai.com/siwc/token-sharing-open-source/models-and-inference) y [limitaciones](https://developers.openai.com/siwc/token-sharing-open-source/preview-limitations): catálogo por cuenta y Responses API pública con store=false y stream=true; historial completo por petición y entrada de texto/imágenes. No se usan endpoints privados de ChatGPT.
- [Sesiones](https://developers.openai.com/siwc/token-sharing-open-source/profiles-and-sessions): validación de firma JWT RS256 con JWKS oficiales, issuer/audiencia/expiración/nonce/identidad; cuentas y client_id separados, renovación serializada y revocación al desconectar. Se conserva el registro sin tokens para reautorización.
- [Uso y créditos](https://developers.openai.com/siwc/ui-ux-guidelines): enlace a https://chatgpt.com/settings/usage, indicador del plan y aviso de primera conexión. OAuth puede no estar disponible para una cuenta; los errores no activan API de pago.

**Garantía real de gasto:** Trazo nunca solicita claves de OpenAI, compra créditos ni cambia de mecanismo de pago. Sin embargo, el proveedor puede consumir créditos si el usuario permitió usarlos para Trazo. La documentación no ofrece aquí una opción de petición «solo plan, nunca créditos» ni una consulta verificable de ese ajuste. Por eso se exige confirmar en cada ejecución y al cambiar de cuenta que se deshabilitó el uso de créditos en los ajustes de ChatGPT. Esta confirmación es declaración del usuario, no comprobación automática ni garantía independiente del proveedor. Plus comparte sus límites con otras aplicaciones.

## Gemini

Clave propia guardada desde un campo de contraseña, catálogo de modelos y streamGenerateContent oficial, con historial y PNG inlineData. La clave se envía en cabecera x-goog-api-key, nunca en URL. Fuentes: [API de generación](https://ai.google.dev/api/generate-content), [catálogo](https://ai.google.dev/api/models) y [facturación](https://ai.google.dev/gemini-api/docs/billing).

Antes de configurar y enviar hay que confirmar en cada ejecución que el proyecto está en nivel gratuito y **sin facturación vinculada**, comprobándolo en https://aistudio.google.com/projects. Una clave no da a Trazo acceso para verificar el estado de Cloud Billing; un cambio externo posterior puede producir costes y no puede detectarse ni impedirse desde esta integración. El catálogo no implica que todo modelo tenga cuota gratuita disponible para esa cuenta. La cuota se aplica en Google; al rechazarla se detienen los envíos.

## Seguridad y límites

El helper Python está embebido como recurso, se ejecuta aislado mediante QProcess y no acepta URLs de proveedor configurables. Usa HTTPS oficial sin seguir redirecciones. Las credenciales se escriben atómicamente en el subdirectorio privado ai del estado de Trazo (directorio 0700, archivo 0600). No se guardan claves/tokens en perfiles, conversación, QML persistente ni logs. El campo Gemini se vacía al guardar o cerrar el panel. Las credenciales están protegidas por permisos de usuario, no cifradas en reposo. Se requiere python y python-cryptography, declarados como dependencias del paquete. Un bloqueo de archivo impide renovaciones simultáneas entre procesos.

HTTP 429, cuota agotada y errores subscription_sharing_usage_limit_exceeded/subscription_sharing_usage_unavailable posteriores al inicio del stream bloquean nuevos envíos del proveedor, incluso al reiniciar, hasta que se revisen los límites y se reanude expresamente. No hay reintentos de inferencia, cambio de proveedor/modelo automático ni compra de créditos. Cancelar mata el helper y descarta el turno parcial. El inicio OAuth caduca en tres minutos. Al desconectar se borran los tokens locales; si no se confirmó la revocación remota, se avisa para revocar en ChatGPT.

## Validación

- Cinco pruebas de contrato en tests/queryai_test.py con un servidor HTTP exclusivamente local: OAuth completo, PKCE, catálogo, JWT con nonce/audiencia/firma/expiración inválidos, renovación, revocación, permisos, texto/PNG/historial y SSE de ambos proveedores; interrupción incompleta y límites HTTP o posteriores a un delta; ausencia de nuevas peticiones tras bloqueo y de tokens en eventos/errores.
- QtTest queryAiPrivateProcessAndConsent valida el proceso real embebido, permisos, configuración QML, bloqueo del envío sin confirmar los ajustes y que una clave de muestra no llega a credenciales ni al historial al cerrar.
- Las pruebas dirigidas floatingQueryChatControls y floatingQueryChatFollowsGrowingAnswer comprueban controles anteriores y seguimiento incremental del scroll.
- No se usaron credenciales ni cuentas reales, ni se consumieron cuotas. La disponibilidad real del OAuth, la elegibilidad, los ajustes de créditos y la facturación Gemini deben comprobarse en la cuenta del usuario. No se declara validación real de esas cuentas.

Se regenera el kit 0.7.1-10 y se compila con makepkg en un directorio separado, sin instalar. La compilación limpia terminó correctamente: 46 comprobaciones de QtTest y las 5 pruebas Python pasaron. Se generó trazo-0.7.1-10-x86_64.pkg.tar.zst sin instalar. Las sumas del kit se comprobaron con sha256sum --check SHA256SUMS.
