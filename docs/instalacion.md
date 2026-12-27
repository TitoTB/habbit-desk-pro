# Instalación y prueba desde GitHub

La primera distribución se prueba como repositorio personalizado. Instalar la
integración no modifica ni flashea automáticamente las Tab5 existentes.

## Desde Marketplace

1. Abrir [Habbit Desk PRO en Marketplace](https://my.home-assistant.io/redirect/marketplace_repository/?owner=TitoTB&repository=habbit-desk-pro&category=integration).
2. Aceptar añadir `TitoTB/habbit-desk-pro` como repositorio personalizado de tipo **Integración**.
3. Descargar e instalar la versión disponible de la rama principal.
4. Si Home Assistant solicita reiniciar, hacerlo antes de continuar. Es necesario al
   sustituir una integración que ya estaba cargada.
5. Añadir **Habbit Desk PRO** desde Configuración → Dispositivos y servicios si no estaba
   configurada. El configurador aparecerá en el panel lateral.

En HACS anterior al Marketplace, se puede añadir manualmente la URL del repositorio
como integración personalizada. No es necesario que el proyecto figure en el catálogo.
Si ya hay una copia instalada manualmente con el mismo dominio, conservar una copia de
seguridad de Home Assistant antes de sustituirla y no borrar el diseño ni la entrada ESPHome.

## Instalación manual para desarrollo

1. Copiar `custom_components/habbit_desk_pro/` en el directorio `custom_components/`
   de la configuración de Home Assistant. Conservar todo su contenido, incluida la
   carpeta `frontend/preview/` con fuentes y avisos de licencia.
2. Reiniciar Home Assistant si se ha sustituido una copia que ya estaba cargada.
3. Añadir la integración **Habbit Desk PRO** desde Dispositivos y servicios.
4. El configurador se añade a la barra lateral. Hasta vincular una Tab5 compatible,
   el panel no representa una pantalla ficticia como si fuera un dispositivo real.

La versión de referencia validada es Home Assistant 2026.12.2. No se ha comprobado
la instalación en todas las versiones anteriores ni en todos los tipos de instalación.

## Primera instalación por USB

En el panel lateral de **Habbit Desk PRO**, pulsa **Instalar firmware**.
En la parte trasera de la Tab5, junto a «5″ IPS-LCD», puedes comprobar si tu pantalla
usa ST7121 o ILI9881C/GT911. La foto junto al selector muestra dónde está
la etiqueta. El instalador lee por USB la revisión del ESP32-P4.

El botón **Abrir instalador USB** abre la página HTTPS del proyecto con tu selección
en una pestaña independiente, tanto si Home Assistant usa HTTP como si usa HTTPS.
En Chrome o Edge de escritorio, mantén pulsado el botón de encendido unos dos segundos
y suéltalo al parpadear el LED verde. Pulsa **Detectar Tab5 por USB**, selecciona
su puerto y comprueba el modelo y la revisión que muestra el instalador antes de
continuar. Después del flasheo, deja que la Tab5 arranque normalmente.

- **Desde el móvil.** Escanea el QR de la pantalla y únete a la red temporal de la Tab5.
  Elige la red de casa en el portal. Si el móvil no abre el portal, visita `http://192.168.4.1`
  mientras sigues conectado a esa red temporal.
- **Por USB.** Pulsa **Configurar Wi-Fi por USB** y selecciona de nuevo el puerto de la Tab5. Si cerraste el instalador,
  vuelve a abrirlo y pulsa **Ya instalé el firmware**. También puedes abrir ese paso
  desde **Añadir mi Tab5** en el panel. Enciende la Tab5 normalmente para configurar la red.

El firmware público genera la contraseña de su red temporal al arrancar. La red se
cierra cuando la Tab5 se conecta a tu Wi-Fi o caduca el plazo de configuración de
15 minutos. Si caduca, reinicia la Tab5 para volver a abrirlo. Cuando esté conectada,
añádela desde **Configuración → Dispositivos y servicios** como dispositivo descubierto por ESPHome.

Si una Tab5 conectada y reconocida aún no tiene los diagnósticos del diseño registrados,
Habbit Desk PRO intenta revalidar su entrada ESPHome una sola vez. Si sigue pendiente,
abre **Configuración → Dispositivos y servicios → ESPHome**, localiza la Tab5 y elige
**⋮ → Reconfigurar**. Confirma la dirección y el puerto que ya aparecen y vuelve a abrir
el configurador.

El firmware inicial por USB usa un nombre de red distinto por unidad y permite a
Home Assistant aprovisionar la clave API en el primer emparejamiento.

### Actualizaciones por Wi‑Fi

Las versiones con la entidad **Firmware Habbit Desk PRO** consultan el manifiesto HTTPS
de su variante de Tab5. Si hay una actualización, aparece en **Configuración → Sistema →
Actualizaciones** de Home Assistant. Confirma la instalación y espera a que la Tab5
se reinicie. El firmware se escribe en la otra partición de aplicación y la pantalla
conserva el diseño y los ajustes guardados. Aplicar un diseño no instala firmware.

Si tu Tab5 usa una versión anterior a esta función, actualízala una vez desde el
instalador USB con **Borrar dispositivo** desmarcado. Así se conservan el diseño y los
ajustes. Las próximas versiones compatibles se podrán instalar por Wi‑Fi.

El [instalador USB público](https://titotb.github.io/habbit-desk-pro/) también se
puede abrir directamente desde el ordenador conectado a la Tab5.
Para pruebas locales, compila un sitio estático con
`python tools/build_usb_installer.py build/usb-site` y ábrelo desde localhost tras
servirlo con `python -m http.server 8765 --bind 127.0.0.1 --directory build/usb-site`.
Usa `--profile st7121-es` o `--profile ili9881c-es` para compilar solo esa variante
en una prueba. La canalización «USB installer» genera el sitio y permite publicar
en GitHub Pages mediante su ejecución manual.

## Compilación local con portal Wi-Fi

Consulta primero [compatibilidad](compatibilidad.md). Los comandos siguientes solo
validan el perfil; no escriben nada en una Tab5.

```sh
python -m venv .venv
# Activar el entorno virtual según el sistema operativo.
python -m pip install -r requirements.txt
python tools/configure_secrets.py
python tools/validate_tab5_profile.py firmware/tab5-ili9881c-es.yaml --panel ili9881c --engineering-sample
```

El generador crea secretos nuevos y un QR Wi-Fi local. **No se distribuyen** el archivo
`firmware/secrets.yaml` ni el QR generado. No regenerar los secretos de una unidad en uso.
Para otros paneles o revisiones se elige el perfil de la tabla de compatibilidad.

Compilar, después de revisar el perfil:

```sh
python -m esphome compile firmware/tab5-ili9881c-es.yaml
```

La primera instalación se hace por USB mediante ESPHome. Antes de sobrescribir un equipo
en uso, conservar su configuración y, si se quiere poder volver atrás, una copia completa
de la flash. Los puertos USB y las IP pertenecen a cada instalación; no hay valores locales
preseleccionados en esta guía. Windows puede requerir el ajuste de `tools/fix_windows_ldgen.py`
para comandos de enlace largos; no se aplica a una compilación Linux normal.

## Wi-Fi y Home Assistant

1. Configurar el Wi-Fi con el QR de la Tab5 o usar la opción por USB del instalador web
   si se instaló un perfil local con portal.
2. Añadir la pantalla descubierta por ESPHome, o indicar su IP en **ESPHome → Añadir dispositivo**.
3. El firmware sin clave API compilada permite que Home Assistant aprovisione una propia.
   Se guarda en la Tab5 y se conserva tras reiniciar. La ventana inicial es de 15 minutos;
   si caduca antes de completar la configuración, reiniciar la pantalla permite repetirla.
4. Autorizar en las opciones ESPHome las acciones de Home Assistant necesarias para controlar
   entidades y recuperar información adicional.
5. Abrir el configurador Habbit Desk PRO, elegir la pantalla y configurar sus entidades.

Si la misma unidad conserva una entrada del firmware anterior, el aviso de reautenticación
puede mostrar el formulario antiguo. En la prueba se utilizó Añadir dispositivo con la misma
IP: Home Assistant validó la MAC y actualizó la entrada existente sin borrarla ni copiar claves.
Esto no sustituye la prueba pendiente de un alta completamente nueva en una instancia limpia.

## Assist

Elegir en el configurador una canalización de voz disponible en Home Assistant. Sus motores
STT/TTS deben funcionar por sí mismos. Los modelos de activación se descargan y cargan de forma
selectiva; comprobar las condiciones de cada modelo antes de utilizarlo o redistribuirlo.
