# Recursos y dependencias de terceros

La licencia MIT de este repositorio se aplica al código propio de TitoTB.
No sustituye las licencias de bibliotecas, fuentes, modelos, marcas o imágenes
de terceros. Véase [recursos](docs/recursos.md) para el inventario y los permisos de redistribución registrados.

| Recurso | Procedencia | Licencia / aviso incluido |
| --- | --- | --- |
| ESPHome | [esphome/esphome](https://github.com/esphome/esphome) | Python y otras partes: MIT; runtime C/C++: GPL-3.0. Véase su [licencia completa](https://github.com/esphome/esphome/blob/dev/LICENSE). |
| LVGL | [lvgl/lvgl](https://github.com/lvgl/lvgl) | MIT; dependencia incorporada al compilar con ESPHome. |
| ESP-IDF | [espressif/esp-idf](https://github.com/espressif/esp-idf) | Apache-2.0 y avisos específicos de sus componentes; se obtiene mediante ESPHome. |
| Improv Wi-Fi Serial SDK | [improv-wifi/sdk-serial-js](https://github.com/improv-wifi/sdk-serial-js) | Apache-2.0. El instalador web carga el diálogo de aprovisionamiento por USB de la versión 2.8.1. |
| Material Design Icons | [Pictogrammers](https://github.com/Templarian/MaterialDesign) | `firmware/assets/MDI-LICENSE.txt`. Incluye catálogo, fuente y vectores derivados. |
| Google Material Symbols | [google/material-design-icons](https://github.com/google/material-design-icons) | Apache-2.0; `Material-Symbols-LICENSE.txt` junto a los recursos. |
| Roboto | [Google Fonts](https://github.com/google/fonts/tree/main/ofl/roboto) | `Roboto-OFL.txt`; incluye la variante negrita. |
| Outfit | [Google Fonts](https://github.com/google/fonts/tree/main/ofl/outfit) | `outfit-OFL.txt`; derivados «Habbit Clock/Badge Outfit». |
| Figtree | [Google Fonts](https://github.com/google/fonts/tree/main/ofl/figtree) | `figtree-OFL.txt`; derivados «Habbit Clock/Badge Figtree». |
| Space Grotesk | [Google Fonts](https://github.com/google/fonts/tree/main/ofl/spacegrotesk) | `spacegrotesk-OFL.txt`; derivados «Habbit Clock/Badge SpaceGrotesk». |
| Rajdhani | [Google Fonts](https://github.com/google/fonts/tree/main/ofl/rajdhani) | `rajdhani-OFL.txt`; derivados «Habbit Clock/Badge Rajdhani». |
| Icono de Home Assistant | Simple Icons 14.0.0; origen en `home-assistant/assets` | CC BY-NC-SA 4.0 para el recurso original y sus adaptaciones. Atribución y modificaciones en [Home-Assistant-NOTICE.txt](firmware/assets/Home-Assistant-NOTICE.txt); los derechos de marca se conservan. |
| Modelos microWakeWord | ESPHome / [microWakeWord Library](https://microwakeword.com/library) | Descargados bajo demanda; cada modelo conserva sus propias condiciones. No se incluyen pesos de modelos en este repositorio. |

Antes de distribuir binarios se deben conservar los avisos de las dependencias
efectivamente enlazadas y acompañarlos del código fuente correspondiente y las
instrucciones de construcción que exija su licencia. El firmware compilado con
el runtime de ESPHome no debe anunciarse como un binario exclusivamente MIT.

La autorización de TitoTB para redistribuir las imágenes propias o generadas con IA
junto con el proyecto queda registrada en [ARTWORK-LICENSE.md](ARTWORK-LICENSE.md).
No convierte en MIT los elementos de Home Assistant presentes en una composición.
El proyecto comunitario se distribuye gratuitamente; no se atribuye certificación
ni autorización comercial de la Open Home Foundation.
