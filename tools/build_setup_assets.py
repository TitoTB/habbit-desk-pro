"""Generate the device's private Wi-Fi QR asset without printing credentials."""
from pathlib import Path
import qrcode
from PIL import Image
import yaml


def generate_setup_assets():
    root = Path(__file__).resolve().parents[1]
    secrets = yaml.safe_load((root / "firmware" / "secrets.yaml").read_text(encoding="utf-8"))
    ssid = secrets["setup_ap_ssid"]
    password = secrets["fallback_password"]
    def escape(value):
        return "".join("\\" + char if char in '\\;,:"' else char for char in value)
    payload = f"WIFI:T:WPA;S:{escape(ssid)};P:{escape(password)};;"
    qr = qrcode.QRCode(error_correction=qrcode.constants.ERROR_CORRECT_M, border=4, box_size=1)
    qr.add_data(payload)
    qr.make(fit=True)
    modules = qr.modules_count + 8
    scale = 360 // modules
    if scale < 4:
        raise ValueError("Las credenciales exceden el tamaño del QR de configuración")
    qr.box_size = scale
    code = qr.make_image(fill_color="black", back_color="white").convert("RGB")
    canvas = Image.new("RGB", (360, 360), "white")
    canvas.paste(code, ((360 - code.width) // 2, (360 - code.height) // 2))
    output = root / "firmware" / "assets" / "setup-wifi.png"
    canvas.save(output)
    print("QR Wi-Fi privado generado; credenciales omitidas y archivo excluido de Git.")


if __name__ == "__main__":
    generate_setup_assets()
