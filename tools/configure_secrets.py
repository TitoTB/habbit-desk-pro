"""Create local ESPHome credentials without passing passwords on the command line."""
import base64
from pathlib import Path
import secrets
import yaml


def main():
    path = Path(__file__).resolve().parents[1] / "firmware" / "secrets.yaml"
    existing = yaml.safe_load(path.read_text(encoding="utf-8")) if path.exists() else {}
    if not isinstance(existing, dict):
        raise SystemExit("El archivo de secretos debe ser un mapa YAML")
    key = existing.get("api_encryption_key", "")
    try:
        decoded = base64.b64decode(key, validate=True)
        if len(decoded) != 32 or decoded == bytes(32):
            key = ""
    except (ValueError, TypeError):
        key = ""
    def password(name):
        value = existing.get(name, "")
        return value if isinstance(value, str) and len(value) >= 12 and not value.startswith("CHANGE_ME") else secrets.token_urlsafe(24)
    data = {
        "setup_ap_ssid": existing.get("setup_ap_ssid", "Habbit-Tab5-Setup"),
        "api_encryption_key": key or base64.b64encode(secrets.token_bytes(32)).decode(),
        "fallback_password": password("fallback_password"),
        "ota_password": password("ota_password"),
    }
    path.write_text(yaml.safe_dump(data, allow_unicode=True), encoding="utf-8")
    print(f"Credenciales guardadas en {path}. No se han mostrado las claves.")
    print("La Wi-Fi se configura desde el punto de acceso Habbit-Tab5-Setup al arrancar.")
    from build_setup_assets import generate_setup_assets
    generate_setup_assets()


if __name__ == "__main__":
    main()
