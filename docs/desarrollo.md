# Desarrollo

## Estructura

- `custom_components/habbit_desk_pro/`: integración y configurador completo.
- `firmware/components/`: runtime, portal, voz, carátulas y conversión RGB565.
- `firmware/packages/` y perfiles `tab5-*.yaml`: hardware y configuración ESPHome.
- `firmware/assets/`: fuentes e imágenes necesarias para construir el firmware.
- `examples/`: diseños de ejemplo con entidades ficticias.
- `tests/`: pruebas de lógica, recursos y fuentes; no sustituyen ensayos con hardware.
- `tools/`: generadores y utilidades de desarrollo.

Los secretos, registros, descargas, volcados y compilaciones quedan fuera del contenido público.
Los documentos de trabajo históricos se conservan localmente y no forman parte de la exportación.

## Pruebas portables

Python 3.14 y Node.js 22 son las versiones elegidas para las comprobaciones del candidato.

```sh
python -m pip install -r requirements-test.txt
python tools/run_tests.py
python tools/audit_public_repository.py --report build/public-audit.json
```

Las pruebas Python usan dobles de Home Assistant en varias áreas; no constituyen una prueba
completa de carga dentro de Home Assistant. Las pruebas nativas C++ adicionales de `tools/test_*.py`
pueden necesitar el compilador o caché indicados en cada script y no forman parte de este comando.
Los generadores de subconjuntos de fuentes necesitan los originales descritos en sus scripts;
los subconjuntos ya están incluidos para compilar sin regenerarlos.

## Preparar una copia local revisable

```sh
python tools/audit_public_repository.py --check-local-secrets --report build/public-audit.json --export build/public-candidate
```

La herramienta compara también con los secretos locales sin mostrarlos. Rechaza archivos
sensibles, enlaces simbólicos, datos personales conocidos y archivos visibles para Git que
queden fuera de la política. La salida debe ser una carpeta nueva: nunca borra ni sobrescribe
una exportación anterior. No crea repositorios, commits, remotos, tags ni releases.

`python tools/audit_public_repository.py --require-ready` devuelve un error mientras
quede algún punto pendiente en `publication.json`. No marcar esos puntos como completos
sin evidencia. Una copia local para revisión puede prepararse aunque sigan pendientes.

Que este control pase no significa que se hayan resuelto los permisos de las imágenes ni que
el Marketplace haya validado el proyecto. El informe de publicación registra esos pendientes.

## Validación de publicación

Los workflows preparados ejecutan las pruebas locales, Hassfest y el validador HACS. No hay
workflow de publicación, subida de binarios ni flasheo. Hasta que exista el repositorio remoto,
los validadores de catálogo que consultan GitHub no se pueden dar por ejecutados.

El número del manifiesto se mantiene durante esta preparación. La primera release requerirá
actualizar de forma coordinada manifiesto, referencias de caché, notas y etiqueta.

## Diagnóstico

Las utilidades `send_layout.py` y `capture_device_logs.py` que leen `api_encryption_key` son
herramientas heredadas para perfiles locales con clave fija. No descubren la clave nueva que
Home Assistant aprovisiona en una Tab5. La personalización normal se realiza desde el panel,
sin conocer esa clave. No publicar volcados ni el almacenamiento de Home Assistant para depurar.
