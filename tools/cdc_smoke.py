#!/usr/bin/env python3
"""UART未接続のCDCポートをOS経由で開閉・設定する手動スモークテスト。"""

import argparse
import statistics
import threading
import time


def check_echo(port, timeout, attempt):
    for size in (1, 63, 64, 65, 128, 1024):
        payload = bytes((i + size + attempt) & 0xFF for i in range(size))
        if port.write(payload) != size:
            raise RuntimeError(f"echo {size} bytes: 書き込みが完了しませんでした")
        received = bytearray()
        deadline = time.monotonic() + timeout
        while len(received) < size:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise RuntimeError(f"echo {size} bytes: 受信タイムアウト ({len(received)} bytes)")
            port.timeout = remaining
            received.extend(port.read(size - len(received)))
        if received != payload:
            raise RuntimeError(f"echo {size} bytes: 送受信データが一致しません")
        print(f"echo {size} bytes: OK")
    port.timeout = 0.2
    if port.read(1):
        raise RuntimeError("echo: 余分な受信データがあります")


def measure_echo(port, payload, chunk_size, timeout):
    """送受信を並行して行い、OSのバッファ容量による相互待ちを避ける。"""
    errors = []

    def write_data():
        try:
            for offset in range(0, len(payload), chunk_size):
                chunk = payload[offset:offset + chunk_size]
                if port.write(chunk) != len(chunk):
                    raise RuntimeError("benchmark: 書き込みが完了しませんでした")
        except Exception as error:
            errors.append(error)

    port.timeout = 0.1
    port.write_timeout = timeout
    received = 0
    start = time.perf_counter()
    writer = threading.Thread(target=write_data)
    writer.start()
    try:
        while received < len(payload):
            if errors:
                raise RuntimeError(f"benchmark: {errors[0]}")
            if time.perf_counter() - start >= timeout:
                raise RuntimeError(f"benchmark: 受信タイムアウト ({received}/{len(payload)} bytes)")
            data = port.read(min(4096, len(payload) - received))
            if data != payload[received:received + len(data)]:
                raise RuntimeError(f"benchmark: データ不一致 (offset {received})")
            received += len(data)
        elapsed = time.perf_counter() - start
    finally:
        writer.join(timeout)
        if writer.is_alive():
            # 対応OSでは進行中のwriteを中断し、closeとの競合を避ける。
            port.cancel_write()
            writer.join()
    if errors:
        raise RuntimeError(f"benchmark: {errors[0]}")
    port.timeout = 0.2
    if port.read(1):
        raise RuntimeError("benchmark: 余分な受信データがあります")
    return elapsed


def benchmark(port_name, total_bytes, repeats, timeout, baudrate):
    import serial

    payload = bytes(((i * 73) + (i >> 8)) & 0xFF for i in range(total_bytes))
    with serial.Serial(port_name, baudrate=baudrate, timeout=0.1, write_timeout=timeout) as port:
        # open直後の設定処理とウォームアップは計測に含めない。
        check_echo(port, timeout, 0)
        print(f"benchmark: baudrate setting={baudrate}, {total_bytes} bytes/run, {repeats} runs/chunk")
        print("rate = 検証済みエコーデータ量 / 往復所要時間（送受信合算はこの2倍）")
        for chunk_size in (64, 1024, 16384):
            rates = []
            for attempt in range(repeats):
                elapsed = measure_echo(port, payload, chunk_size, timeout)
                rate = total_bytes / elapsed
                rates.append(rate)
                print(f"chunk={chunk_size:5d} run={attempt + 1}: {elapsed:.3f} s, "
                      f"{rate / 1024:.2f} KiB/s, verified")
            print(f"chunk={chunk_size:5d} median={statistics.median(rates) / 1024:.2f} KiB/s "
                  f"range={min(rates) / 1024:.2f}–{max(rates) / 1024:.2f} KiB/s")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="例: /dev/cu.usbmodemXXXX または /dev/ttyACM0")
    parser.add_argument("--timeout", type=float, default=3.0, help="通知・各エコー受信の待ち時間（秒）")
    parser.add_argument("--echo", action="store_true", help="バイナリデータのエコーも確認する")
    parser.add_argument("--benchmark", action="store_true", help="連続エコーの実効速度も測定する")
    parser.add_argument("--bytes", type=int, default=65536, help="速度測定1回あたりのバイト数")
    parser.add_argument("--repeats", type=int, default=3, help="速度測定の繰り返し回数")
    parser.add_argument("--benchmark-timeout", type=float, default=15, help="速度測定1回の制限時間（秒）")
    parser.add_argument("--baudrate", type=int, default=115200, help="速度測定時のCDCボーレート設定値")
    args = parser.parse_args()
    if args.timeout <= 0:
        parser.error("--timeoutには正の値を指定してください")
    if min(args.bytes, args.repeats, args.benchmark_timeout, args.baudrate) <= 0:
        parser.error("測定バイト数・回数・制限時間・ボーレートには正の値を指定してください")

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
                if args.echo:
                    check_echo(port, args.timeout, attempt)
            print("close: OK")
        if args.benchmark:
            benchmark(args.port, args.bytes, args.repeats, args.benchmark_timeout, args.baudrate)
    except (serial.SerialException, OSError, RuntimeError) as error:
        parser.exit(1, f"CDC smoke test failed: {error}\n")


if __name__ == "__main__":
    main()
