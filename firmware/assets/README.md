# Recursos del firmware

El inventario público y las atribuciones se mantienen en
[docs/recursos.md](../../docs/recursos.md) y
[THIRD_PARTY_NOTICES.md](../../THIRD_PARTY_NOTICES.md).

Los TTF, SVG e imágenes referenciados por `packages/common.yaml` se incluyen localmente.
Los perfiles públicos usan los símbolos meteorológicos incluidos; los packs de pruebas
privados no se distribuyen. No son necesarias las imágenes antiguas excluidas por la política.

`setup-wifi.png` es un QR privado generado por `tools/configure_secrets.py`; no se publica.
Los subconjuntos de fuentes ya están incluidos y conservan sus avisos OFL.
Los recursos con permiso pendiente permanecen únicamente en el candidato local para revisión.
