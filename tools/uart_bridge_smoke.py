#!/usr/bin/env python3
"""CDCとUARTアダプタを接続し、9600・8N1で双方向同時転送を確認する。"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import time


def exchange(port, outgoing, expected, timeout):
    deadline = time.monotonic() + timeout
    if port.write(outgoing) != len(outgoing):
        raise RuntimeError(f"{port.port}: 書き込みが完了しませんでした")
    received = bytearray()
    while len(received) < len(expected):
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise RuntimeError(f"{port.port}: 受信タイムアウト ({len(received)}/{len(expected)} bytes)")
        port.timeout = remaining
        received.extend(port.read(len(expected) - len(received)))
    if received != expected:
        raise RuntimeError(f"{port.port}: データが一致しません")
    port.timeout = 0.2
    if port.read(1):
        raise RuntimeError(f"{port.port}: 余分な受信データがあります")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cdc_port", help="CH552EのCDCポート")
    parser.add_argument("uart_port", help="TXD1/RXD1にクロス接続したUARTアダプタのポート")
    parser.add_argument("--bytes", type=int, default=1024, help="片方向あたりの送信バイト数")
    parser.add_argument("--timeout", type=float, default=5, help="1回の送受信の制限時間（秒）")
    args = parser.parse_args()
    if args.bytes <= 0 or args.timeout <= 0:
        parser.error("バイト数と制限時間には正の値を指定してください")
    if args.cdc_port == args.uart_port:
        parser.error("CDCとUARTには異なるポートを指定してください")
    try:
        import serial
    except ImportError:
        parser.error("pyserialが必要です。uv run --with pyserial tools/uart_bridge_smoke.py CDC UARTで実行してください")
    try:
        for attempt in range(2):
            with serial.Serial(args.cdc_port, baudrate=9600, timeout=1, write_timeout=args.timeout) as cdc, \
                    serial.Serial(args.uart_port, baudrate=9600, timeout=1, write_timeout=args.timeout) as uart:
                # ポートopenの設定処理を待つ。初期ログ等の余分なデータは消さず検出する。
                time.sleep(0.2)
                to_uart = bytes(((i * 73) + (i >> 8) + attempt) & 0xFF for i in range(args.bytes))
                to_cdc = bytes(value ^ 0xA5 for value in to_uart)
                with ThreadPoolExecutor(max_workers=2) as pool:
                    results = [pool.submit(exchange, cdc, to_uart, to_cdc, args.timeout),
                               pool.submit(exchange, uart, to_cdc, to_uart, args.timeout)]
                    for result in results:
                        result.result()
                print(f"full duplex: {args.bytes} bytes/direction, verified ({attempt + 1}/2)")
            print("close/reopen: OK")
    except (serial.SerialException, OSError, RuntimeError) as error:
        parser.exit(1, f"UART bridge smoke test failed: {error}\n")


if __name__ == "__main__":
    main()
