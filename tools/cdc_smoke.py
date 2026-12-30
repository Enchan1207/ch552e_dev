#!/usr/bin/env python3
"""UART未接続のCDCポートをOS経由で開閉・設定する手動スモークテスト。"""

import argparse
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="例: /dev/cu.usbmodemXXXX または /dev/ttyACM0")
    parser.add_argument("--timeout", type=float, default=3.0, help="DCD/DSR通知の待ち時間（秒）")
    args = parser.parse_args()
    if args.timeout <= 0:
        parser.error("--timeoutには正の値を指定してください")

    try:
        import serial
    except ImportError:
        parser.error("pyserialが必要です。uv run --with pyserial tools/cdc_smoke.py PORTで実行してください")

    try:
        for attempt in range(2):
            with serial.Serial(args.port, baudrate=115200, timeout=1, write_timeout=1) as port:
                for rate in (9600, 115200):
                    port.baudrate = rate
                for dtr, rts in ((False, False), (True, False), (False, True), (True, True)):
                    port.dtr = dtr
                    port.rts = rts

                deadline = time.monotonic() + args.timeout
                while not (port.cd and port.dsr):
                    if time.monotonic() >= deadline:
                        raise RuntimeError("DCD/DSRのassertを確認できませんでした")
                    time.sleep(0.05)
                print(f"open/settings/DTR/RTS/DCD/DSR: OK ({attempt + 1}/2)")
            print("close: OK")
    except (serial.SerialException, OSError, RuntimeError) as error:
        parser.exit(1, f"CDC smoke test failed: {error}\n")


if __name__ == "__main__":
    main()
