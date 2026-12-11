"""Capture bounded USB boot logs without leaving the serial port open."""
import argparse
from pathlib import Path
import time

import serial
from esptool.reset import HardReset


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="COM27")
    parser.add_argument("--seconds", type=float, default=15)
    parser.add_argument("--output", type=Path, default=Path("build/boot-latest.log"))
    args = parser.parse_args()
    if not 1 <= args.seconds <= 30:
        parser.error("--seconds must be between 1 and 30")

    def open_port():
        port = serial.Serial(port=None, baudrate=115200, timeout=0.2)
        port.port = args.port
        port.dtr = False
        port.rts = False
        port.open()
        return port

    args.output.parent.mkdir(parents=True, exist_ok=True)
    port = open_port()
    try:
        HardReset(port, uses_usb=True).reset()
        deadline = time.monotonic() + args.seconds
        count = 0
        with args.output.open("wb") as output:
            while time.monotonic() < deadline:
                try:
                    data = port.read(4096)
                except (serial.SerialException, OSError):
                    port.close()
                    time.sleep(0.3)
                    try:
                        port = open_port()
                    except (serial.SerialException, OSError):
                        continue
                    continue
                output.write(data)
                output.flush()
                count += len(data)
        print(f"Captura USB guardada: {count} bytes en {args.output}")
    finally:
        port.close()


if __name__ == "__main__":
    main()
