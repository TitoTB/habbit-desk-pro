# Habbit Desk PRO

![Habbit Desk PRO en una M5Stack Tab5 con carcasa de madera](docs/habbit-desk-pro.png)

Una interfaz personalizable para M5Stack Tab5, conectada a Home Assistant mediante ESPHome.
El configurador aparece en la barra lateral y permite editar el diseño con previsualización,
sin programar ni reflashear por cada cambio.

**Estado: versión de pruebas comunitarias.** Instalación mediante repositorio personalizado
para validar el recorrido desde GitHub. El instalador USB para Tab5 ST7121 e
ILI9881C/GT911 detecta automáticamente la revisión del chip. La integración se distribuye como repositorio
personalizado de Marketplace.

[Instalar desde Marketplace](https://my.home-assistant.io/redirect/marketplace_repository/?owner=TitoTB&repository=habbit-desk-pro&category=integration)

## Qué puedes configurar

- Cabecera con clima, fecha, micrófono, sonido, alimentación y acceso a ajustes.
- Reloj, mascota y badges de sensores con histórico, reglas y avisos críticos.
- Widgets de calendario, multimedia, objetivos, nivel, impresora 3D y robot aspirador.
- Dispositivos, cuatro favoritos y grupos de hasta dos entidades en una página de detalle.
- Brillo, volumen, salvapantallas, apagado por inactividad y Assist.
- Palabras de activación predefinidas o de microWakeWord Library, cargando solo las seleccionadas.

La integración y el firmware son dos piezas: instalar la integración no instala el firmware
en la Tab5. No se requiere MQTT. El configurador se distribuye dentro de la integración;
no hay actualmente una aplicación o complemento independiente empaquetado.

## Compatibilidad e instalación

Se han probado ST7121 e ILI9881C con GT911. ST7123 tiene un perfil de código, pero no se
anuncia como verificado físicamente. La revisión de pantalla y la de silicio son diferentes.
Consulta [compatibilidad](docs/compatibilidad.md) antes de elegir un firmware.

La referencia de Home Assistant verificada es **2026.12.2**; para construir el firmware
se usa **ESPHome 2026.10.2**. La instalación actual para desarrollo se explica en
[instalación](docs/instalacion.md). El objetivo del instalador público será:

1. Instalar la integración desde Marketplace.
2. Abrir **Instalar una Tab5 por USB** en el configurador y elegir el modelo.
3. Configurar el Wi-Fi escaneando el QR de la Tab5 o desde el instalador por USB.
4. Vincular con ESPHome; Home Assistant aprovisiona la clave de cifrado automáticamente.
5. Abrir Habbit Desk PRO y personalizar el dispositivo seleccionado.

Este recorrido completo todavía debe repetirse en una instancia limpia antes de la beta.

## Desarrollo y publicación

- [Desarrollo y pruebas](docs/desarrollo.md)
- [Auditoría y pendientes de publicación](docs/auditoria-publicacion.md)
- [Recursos y atribuciones](docs/recursos.md)
- [Contribuir](CONTRIBUTING.md) y [seguridad](SECURITY.md)
- [Cambios sin publicar](CHANGELOG.md)

El código propio está bajo [MIT](LICENSE). Las bibliotecas y recursos de terceros conservan
sus licencias; véanse los [avisos de terceros](THIRD_PARTY_NOTICES.md). Habbit Desk PRO es
un proyecto comunitario independiente y no una integración oficial de Home Assistant o M5Stack.
