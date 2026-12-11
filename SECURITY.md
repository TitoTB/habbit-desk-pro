# Seguridad y privacidad

No adjuntes `secrets.yaml`, claves ESPHome, tokens de Home Assistant, copias de
`.storage`, volcados de flash ni registros sin revisar a un issue público.
Los volcados completos pueden contener credenciales y configuración personal.

La comunicación con la Tab5 usa la API cifrada de ESPHome. El firmware público
no lleva una clave API compartida: Home Assistant aprovisiona una propia al
vincular una pantalla. La ventana inicial de vinculación dura 15 minutos.

El repositorio incluye un control local del contenido exportable. No es una
auditoría exhaustiva de seguridad ni sustituye una revisión de los cambios.

Antes de publicar, el mantenedor debe activar la notificación privada de
vulnerabilidades en GitHub. Hasta que exista ese canal, no publiques detalles
sensibles ni secretos en issues; solicita primero un medio privado de contacto.
