# Cambios

## 1.1.1

- Add file-based theme imports, per-device selection, previews, and persistent on-device themes. Theme packs are distributed separately.
- Allow mascot and font customization to be previewed before applying a design.
- Add a reusable firmware compatibility dialog with OTA or USB update options.
- Extend theme styling to secondary pages, widgets, active devices, and the screensaver.
- Keep the generic red Home Assistant connection screen across all themes.
- Reduce Homie to 80% and show the theme background at 50% in the screensaver when album artwork is absent.
- Load only the selected built-in mascot from Home Assistant and provide public OTA firmware for all supported Tab5 profiles.

## Próxima versión

- Añade actualizaciones de firmware por Wi‑Fi desde Home Assistant, con confirmación y conservación del diseño guardado.
- Las Tab5 con firmware anterior necesitan una actualización inicial por USB con **Borrar dispositivo** desmarcado.
- Mejora el aviso cuando la Tab5 necesita actualizar su firmware para mostrar una mascota.
- Descarga solo las dos poses de la mascota seleccionada desde Home Assistant.

## 1.0.2

- Deja **Aguacatec** y **Homie** como las dos mascotas disponibles. Los diseños guardados que usaban Tortuga pasan a mostrar Aguacatec al volver a aplicarlos.

## 1.0.1

- Añade Tortuga y Homie al desplegable **Home → Reloj y mascota**, con dos poses por mascota en la previsualización y en la Tab5.
- Para aplicar las nuevas mascotas en una Tab5 ya instalada, actualiza primero su firmware desde el instalador USB.

## 1.0.0

- Si una Tab5 reconocida no termina de registrar sus diagnósticos, el configurador intenta revalidar una sola vez su entrada ESPHome con la dirección y el puerto guardados.
- Si ESPHome requiere intervención, el panel explica cómo completar manualmente la revalidación.

## 0.1.37

- El instalador abre el asistente de Wi-Fi por USB en una vista separada después de flashear. El navegador vuelve a solicitar el puerto de la Tab5.
- Los avisos distinguen entre un fallo al cargar el asistente y un fallo al abrir el puerto USB.

## 0.1.36

- La Tab5 pública genera su propio QR y abre una red temporal protegida para configurar el Wi-Fi desde el móvil.
- El instalador conserva la configuración por USB y permite retomarla con el firmware ya instalado.

## 0.1.35

- El fondo del panel cubre toda la altura disponible y la tarjeta «Añade tu Tab5» queda centrada bajo la cabecera.
- Iconos más grandes en la guía de vinculación, con el logotipo a color de ESPHome.
- Iconos y números más grandes en el instalador USB, texto «Activa el modo instalación» y enlace a Aguacatec en el pie.

## 0.1.34

- Alta en línea de la primera Tab5, con instrucciones para vincularla por ESPHome.
- Selector con foto para identificar el modelo y enlace al instalador externo.
- Instalador con pasos diferenciados para USB, firmware y Wi-Fi.

## 0.1.33

- Detección por USB de la revisión del ESP32-P4 antes de elegir el firmware.
- Un solo selector de pantalla, con una foto de ayuda junto a él.
- Instrucciones de modo descarga y confirmación del perfil detectado antes de flashear.

## 0.1.32

- Asistente de primera instalación por USB desde el panel de Habbit Desk PRO.
- Selector para Tab5 ST7121 y Tab5 ILI9881C/GT911 con una foto para identificar el modelo.
- Configuración inicial de Wi-Fi por USB y aprovisionamiento de la clave API en Home Assistant.

## Preparación de pruebas desde repositorio

- Preparación del repositorio comunitario y sus comprobaciones de contenido.
- Permiso de redistribución de imágenes registrado; atribución y condiciones del logo de Home Assistant separadas de MIT.
- Vinculación ESPHome con clave aprovisionada por Home Assistant.
- Prueba funcional con Tab5 ILI9881C/GT911 y restauración del firmware anterior.
- Favoritos con posiciones fijas alineadas a la derecha y menú de dispositivos 3×3.
- Corrección de centrado de iconos MDI en la previsualización de luces e interruptores.
- Licencias de las fuentes incluidas también en el paquete de previsualización.
