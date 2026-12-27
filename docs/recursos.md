# Recursos de la distribución

Los avisos de fuentes e iconos se conservan junto a los recursos. Véase también
[THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md).

## Incluidos y con aviso

Roboto, Outfit, Figtree, Space Grotesk y Rajdhani proceden de Google Fonts y llevan
sus avisos OFL. Los subconjuntos de reloj y badges tienen nombres internos derivados.
El paquete de la integración conserva también los avisos de las fuentes que copia.
Material Design Icons y Material Symbols conservan sus avisos Apache-2.0.

El catálogo MDI y sus datos comprimidos se consideran un recurso derivado: el
archivo generado no elimina las condiciones de los originales.

## Imágenes autorizadas por TitoTB

TitoTB confirmó el 11 de diciembre de 2026 la autoría o generación con IA y autorizó
redistribuir estas imágenes junto con el proyecto. El alcance se registra en
[ARTWORK-LICENSE.md](../ARTWORK-LICENSE.md): mascota activa y en reposo, fondo,
ilustración de impresora, icono propio y aportación propia a la imagen de vinculación.
Las versiones recortadas o reducidas ya preparadas para la interfaz conservan ese permiso.
No se ha aplicado MIT automáticamente a las imágenes.

La fotografía de identificación del panel ST7121, que aparece en el asistente USB,
fue aportada por TitoTB para ilustrar dónde se lee el modelo en la Tab5.

## Mascotas

El configurador usa `desk-active.png` y `desk-idle.png` para Aguacatec, y
`preview/homie-active.png` y `preview/homie-idle.png` para Homie. Las rutas
son relativas a `custom_components/habbit_desk_pro/frontend/`.

`python tools/build_mascot_assets.py` empaqueta las dos poses de cada mascota
en `custom_components/habbit_desk_pro/mascots/`. Home Assistant distribuye
solo el paquete seleccionado en el diseño. La Tab5 lo mantiene en PSRAM y
lo vuelve a descargar al conectarse a Home Assistant tras reiniciar.

## Logo de Home Assistant

El trazado del SVG local coincide con Simple Icons 14.0.0. Su catálogo remite a
`home-assistant/assets`, cuyo aviso es CC BY-NC-SA 4.0. Se conserva esa atribución,
el enlace a la licencia y la lista de modificaciones para el SVG, la máscara de
sin conexión, el mosaico y la composición de vinculación. Véase el
[aviso completo](../firmware/assets/Home-Assistant-NOTICE.txt).

El permiso de las ilustraciones propias no incluye las marcas ajenas. El logo no
se presenta como marca de Habbit Desk PRO ni como certificación. El icono de la
integración, revisado a 256 × 256 RGBA, contiene la mascota y el fondo propios.
Las condiciones de la fundación exigen permiso escrito para promoción comercial;
la licencia MIT del código no concede ese permiso a derivados comerciales.

Fuentes consultadas el 11/12/2026: [origen del recurso](https://github.com/home-assistant/assets),
[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/),
[marca](https://contributors.home-assistant.io/brand/name-and-logo/) y
[aviso de Simple Icons](https://github.com/simple-icons/simple-icons/blob/develop/DISCLAIMER.md).

## Excluidos del candidato público

- QR Wi-Fi generado a partir de secretos locales.
- Pack meteorológico descargado durante pruebas y perfiles privados que lo usan.
- Antiguo fondo descargado de Amazon y patrones anteriores sin uso en el firmware.
- Fotografía/imagen antigua del aspirador, sustituida por el icono MDI.
- Credenciales, copias completas de flash, compilaciones, registros y diseños personales.

Los perfiles públicos del clima usan los símbolos incluidos, sin depender del pack privado.
No se redistribuyen modelos de voz: solo se descargan los elegidos por el usuario.
