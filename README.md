# CH552Eを使ってみる

## Overview

CH552Eの色々なペリフェラルで遊ぶ

## Requirements

- [SDCC](https://sdcc.sourceforge.net/)
- CMake 3.21以降
- Ninja
- プログラマ (ローカルでは [wchisp](https://github.com/ch32-rs/wchisp) を利用)

## Usage

構成

```sh
cmake --preset target
```

ビルド

```sh
cmake --build --preset target 
```

## USB構成

CDC ACM 1ポート分のディスクリプタを定義しています。
Configuration全体は75バイトで、IADにより制御用Interface 0とデータ用Interface 1を関連付けます。

| Endpoint | 用途 | 最大パケット長 |
| --- | --- | --- |
| EP0 | 制御転送 | 64バイト |
| `0x81` | Interrupt IN（通知、16ms間隔） | 16バイト |
| `0x02` | Bulk OUT（ホストからのデータ） | 64バイト |
| `0x82` | Bulk IN（ホストへのデータ） | 64バイト |

ディスクリプタの取得およびEP1/EP2の初期化・転送処理に対応しています。
EP1/EP2はConfiguration 1の確定後に有効となり、バスリセットまたはConfiguration 0で無効になります。

メインループから `usb_ep1_try_write` / `usb_ep2_try_write` でINパケットを登録し、
`usb_ep2_try_read` でOUTパケットを読み取れます。いずれも非ブロッキングで、
OUTは最後のバイトを消費するまで次の受信をNAKします。

ACMの`bmCapabilities=0x02`で宣言しているLine Coding・Control Line Stateの要求と
`SERIAL_STATE`通知、UARTとの中継は後続で実装します。
現在のUART1は引き続きログ出力に使用します。

### xRAM配置（既定値）

| 領域 | アドレス | サイズ |
| --- | --- | ---: |
| EP0 DMA | 0x0000–0x003F | 64 B |
| EP1 IN DMA | 0x0040–0x007F | 64 B |
| EP2 OUT DMA | 0x0080–0x00BF | 64 B |
| EP2 IN DMA | 0x00C0–0x00FF | 64 B |
| UART1 RX | 0x0100–0x011F | 32 B |
| UART1 TX | 0x0120–0x013F | 32 B |
| SETUPログ FIFO | 0x0140–0x0181 | 66 B |

UART1やSETUPログFIFOのバッファサイズを変更する場合は、配置が重複しないようにしてください。

### 転送処理のホストテスト

GCCを使用してSFRを模擬し、EP1/EP2の状態遷移を確認できます。
実機でのUSB転送・タイミング検証とは異なります。

```sh
gcc -std=gnu11 -O2 -D__INTELLISENSE__ -Iinclude -Wall -Wextra -Werror \
  tests/usb_data_endpoints_test.c -o /tmp/usb_data_endpoints_test
/tmp/usb_data_endpoints_test
```

## License

This repository is published under [MIT License](./LICENSE).
