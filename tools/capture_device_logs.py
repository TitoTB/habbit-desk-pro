"""Capture bounded encrypted-API logs without restarting or starting the microphone."""
import argparse
import asyncio
import time
from pathlib import Path
import yaml
from aioesphomeapi import APIClient, LogLevel

async def capture(args):
    secret = yaml.safe_load(Path("firmware/secrets.yaml").read_text(encoding="utf-8"))
    client = APIClient(args.host, 6053, noise_psk=secret["api_encryption_key"], client_info="Habbit diagnostics")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    unsubscribe = None
    count = 0
    try:
        await client.connect(login=True)
        with args.output.open("w", encoding="utf-8") as output:
            started=time.monotonic()
            def on_log(entry):
                nonlocal count
                message = entry.message.decode("utf-8", errors="replace")
                prefix=f"[+{time.monotonic()-started:.3f}s] " if args.timestamps else ""
                output.write(prefix + message + "\n")
                output.flush()
                count += 1
            unsubscribe = client.subscribe_logs(on_log, log_level=LogLevel.LOG_LEVEL_DEBUG, dump_config=args.dump_config)
            print("Registro de diagnóstico activo; no inicia escucha ni reinicia la Tab5.", flush=True)
            await asyncio.sleep(args.seconds)
    finally:
        if unsubscribe is not None:
            unsubscribe()
        await client.disconnect()
    print(f"Registro finalizado: {count} mensajes en {args.output}")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="habbit-desk-pro.local")
    parser.add_argument("--seconds", type=int, default=60)
    parser.add_argument("--dump-config", action="store_true", help="Request a diagnostic configuration dump without restarting")
    parser.add_argument("--timestamps", action="store_true", help="Prefix logs with host receipt time relative to capture start; not physical touch time")
    parser.add_argument("--output", type=Path, default=Path("build/device-diagnostics.log"))
    args = parser.parse_args()
    if not 1 <= args.seconds <= 300:
        parser.error("--seconds must be between 1 and 300")
    asyncio.run(capture(args))
