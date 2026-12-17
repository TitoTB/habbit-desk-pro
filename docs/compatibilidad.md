# Compatibilidad de Tab5

El tipo de panel y la revisión del ESP32-P4 no son la misma cosa. Confirmar ambos
antes de construir o instalar un firmware. No seleccionar un perfil solo porque
el dispositivo se anuncie como ESP32-P4.

| Pantalla / táctil | Perfil de producción | Perfil para ESP32-P4 anterior a 3.0 | Estado |
| --- | --- | --- | --- |
| ST7121 | `firmware/tab5-st7121.yaml` | `firmware/tab5-st7121-es.yaml` | Probado en una unidad con silicio 1.3. |
| ILI9881C / GT911 | `firmware/tab5-ili9881c.yaml` | `firmware/tab5-ili9881c-es.yaml` | Probado en una unidad con silicio 1.0; restauración del firmware original verificada. |
| ST7123 | `firmware/tab5-st7123.yaml` | Sin perfil específico verificado en este proyecto | Solo configuración; falta prueba física. |

`-es` significa *engineering sample*, no idioma español. Los perfiles de producción
no deben usarse en silicio antiguo por asumir que el panel es el mismo.

La etiqueta trasera, junto a «5″ IPS-LCD», identifica la pantalla. El instalador
web lee la revisión del ESP32-P4 por USB en modo de descarga. Para comprobarla
manualmente, conecta la Tab5 en ese modo y ejecuta
`python -m esptool --chip esp32p4 --port COMX flash-id` (sustituye `COMX` por su
puerto). El comando informa de la revisión sin escribir en la flash.

Pruebas realizadas con las dos primeras variantes: arranque, interfaz horizontal,
interacción y conexión con Home Assistant. El usuario confirmó el funcionamiento
de la unidad antigua. La prueba de vinculación sin clave manual reutilizó su entrada
existente; no se presenta como una prueba completa en una instancia vacía.

La integración se validó en Home Assistant 2026.12.2. Los perfiles del nuevo firmware
se construyen con ESPHome 2026.10.2. No se ha validado una matriz completa de versiones,
idiomas, alimentación con batería y todas las entidades posibles.

La orientación inicial es horizontal, 1280 × 720. Las unidades usadas en las pruebas
estaban alimentadas por USB. Los datos de batería dependen del hardware disponible.
