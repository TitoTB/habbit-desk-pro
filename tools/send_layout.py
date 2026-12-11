"""Send a layout through the encrypted native API; does not flash or control HA."""
import argparse
import asyncio
import json
from pathlib import Path

import yaml


def payload_from_file(path: Path) -> str:
    data = json.loads(path.read_text(encoding="utf-8"))
    payload = json.dumps(data, ensure_ascii=False, separators=(",", ":"))
    if not isinstance(data, dict) or data.get("version") != 1:
        raise ValueError("Se requiere un objeto con version: 1")
    if not isinstance(data.get("blocks"), list) or not 0 <= len(data["blocks"]) <= 8:
        raise ValueError("Se requieren entre 0 y 8 bloques")
    if len(payload.encode("utf-8")) >= 4096:
        raise ValueError("El JSON supera 4095 bytes")
    return payload


async def send(args, payload):
    if not args.host:
        raise ValueError("Indica --host con la IP local de la Tab5")
    from aioesphomeapi import APIClient
    secrets = yaml.safe_load(args.secrets.read_text(encoding="utf-8"))
    key = secrets.get("api_encryption_key")
    if not key or key.startswith("REPLACE"):
        raise ValueError("Falta una clave API valida en el archivo de secretos")
    client = APIClient(args.host, 6053, noise_psk=key, client_info="Habbit layout test")
    try:
        await client.connect(login=True)
        _, services = await client.list_entities_services()
        service = next((s for s in services if s.name == "apply_layout"), None)
        if service is None:
            raise RuntimeError("La Tab5 no ofrece apply_layout; comprueba el firmware instalado")
        await client.execute_service(service, {"layout": payload})
        await asyncio.sleep(1)
        print("Diseno enviado. Confirma 'Aplicado y guardado' y la revision en las entidades de diagnostico de HA.")
    finally:
        await client.disconnect()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("layout", type=Path)
    parser.add_argument("--host", help="IP local o nombre mDNS de la Tab5")
    parser.add_argument("--secrets", type=Path, default=Path("firmware/secrets.yaml"))
    parser.add_argument("--check", action="store_true", help="Solo comprobar JSON; no conectar")
    args = parser.parse_args()
    try:
        payload = payload_from_file(args.layout)
        if args.check:
            print(f"JSON listo para enviar: {len(payload.encode('utf-8'))} bytes. La geometria se valida en la Tab5.")
        else:
            asyncio.run(send(args, payload))
    except (OSError, ValueError, RuntimeError) as error:
        parser.exit(1, f"Error: {error}\n")


if __name__ == "__main__":
    main()
