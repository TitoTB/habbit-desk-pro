# Auditoría de preparación pública

Fecha de revisión: 11 de diciembre de 2026. Destino previsto: `TitoTB/habbit-desk-pro`.
El usuario autorizó crear el repositorio público y subir el candidato para probarlo
como repositorio personalizado. Esta fase no solicita inclusión en el catálogo ni
genera una release estable o flashea equipos.

## Preparado

- Licencia MIT del código propio, con avisos separados para dependencias y recursos.
- Autorización de imágenes registrada y aviso CC BY-NC-SA 4.0 del logo y derivados, con condiciones de marca separadas.
- Manifiesto con mantenedor, documentación e incidencias; versión conservada en 0.1.31.
- README y guías de instalación/desarrollo reescritos para una persona sin la instalación del autor.
- Compatibilidad limitada a lo ensayado: ST7121 e ILI9881C/GT911; ST7123 pendiente.
- Avisos OFL incorporados también al paquete de la previsualización.
- Exclusiones de Git y exportación mediante lista explícita de archivos.
- Comprobación de contenido sin mostrar secretos y copia local con inventario SHA-256.
- Workflows de pruebas y validadores, formularios de incidencias y responsables del código.

## Impide anunciar la primera publicación

1. Probar desde una instancia limpia: instalación de integración, primer alta ESPHome sin
   entrada previa, personalización, Assist, actualización y desinstalación.
2. Preparar instalador y firmware públicos sin incorporar claves o QR de una instalación
   privada. Definir las credenciales de configuración y OTA de los binarios distribuibles.
3. Cerrar la estrategia de actualización de firmware preservando configuración y cifrado.
4. Elegir y generar la primera versión pública, con cambios de caché y etiqueta coordinados.
5. Configurar el canal privado de vulnerabilidades del repositorio.

## Alcance y límites

La revisión de contenido no es una auditoría exhaustiva de seguridad ni garantiza los derechos
de todos los recursos. Las pruebas unitarias no equivalen a probar la integración en todas las
versiones de Home Assistant. Se declara como mínimo la versión de referencia verificada,
2026.12.2, hasta comprobar versiones anteriores.

El configurador actual está dentro de la integración; no hay un complemento independiente
empaquetado. Los modelos de activación seleccionados ya se transfieren en tiempo de ejecución,
por lo que esa función no requiere por sí sola un servicio de compilación.

Los informes e inventarios generados se guardan en `build/`, excluido del repositorio. La copia
pública revisable se prepara localmente allí. No se exportan los documentos históricos ni las
copias de las Tab5. No se ha modificado la instalación de Home Assistant. La subida a GitHub y sus
validadores se verifican por separado; una preparación local no los da por superados.

Referencias: [publicar integración](https://contributors.home-assistant.io/marketplace/guides/integrations/),
[validación](https://contributors.home-assistant.io/marketplace/reference/validation/),
[licencia de ESPHome](https://github.com/esphome/esphome/blob/dev/LICENSE).

## Resultado de las comprobaciones locales

La copia exportada pasó las pruebas portables: 109 pruebas Python (una omitida
por permisos de enlaces simbólicos en Windows) y 16 archivos de pruebas JavaScript,
además de la comprobación de sintaxis de los módulos del frontend. Las mismas pruebas
pueden ejecutarse desde el candidato sin las carpetas privadas originales.

Con secretos nuevos generados exclusivamente en una copia de validación se validaron
los cinco perfiles públicos ESPHome. No se recompiló el firmware completo ni se flasheó.
El borrador final se vuelve a exportar limpio: no contiene esos secretos ni el QR generado.

El control de contenido y referencias locales pasa. La instalación limpia
de Home Assistant sigue pendiente. Los validadores remotos se resolvieron después,
como registra la sección de publicación. El permiso de las imágenes propias y la revisión de condiciones
del logo se cerraron después, sin modificar imágenes, firmware ni interfaz instalada.

## Publicación del repositorio para pruebas

El repositorio público [TitoTB/habbit-desk-pro](https://github.com/TitoTB/habbit-desk-pro)
está creado y el candidato auditado está subido a `main`. Las pruebas, Hassfest y HACS
pasaron en [GitHub Actions](https://github.com/TitoTB/habbit-desk-pro/actions/runs/48871859960)
para el commit `636c9f76c01721298f8fbd7567f5142665fcd5d2`.

La instalación puede probarse desde el enlace del README como repositorio personalizado.
No se ha solicitado inclusión en el catálogo ni creado una release estable. La publicación
no modifica Home Assistant ni flashea ninguna pantalla. La prueba completa desde Marketplace
sigue pendiente; superar sus validadores no equivale a completar esa instalación.
