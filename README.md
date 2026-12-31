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

EP0で`SET_LINE_CODING`、`GET_LINE_CODING`、`SET_CONTROL_LINE_STATE`に対応し、
EP1 INで`SERIAL_STATE`を通知します。Line Codingの初期値は115200・8N1です。
設定はUSB上で保持・読み戻しを行い、DTR/RTSもStatus完了後に確定します。
UART未接続の仮想ポートとして、構成完了時はDCD/DSRをともにassertします。

UARTとの中継は後続の対応です。現在のUART1は引き続きログ出力に使用し、
EP2のデータはアプリ側で処理しません。今回の実装範囲はポート開閉・設定・通知までです。
CDCの動作方針と実機確認手順は[CDC ACMの設計](docs/usb-cdc.md)を参照してください。

EP0にはクラス・ベンダー要求用のフックを用意しています。
データなし要求と、1パケット（最大64バイト）のデータIN/OUTに対応します。
アプリ側のCDC処理はこれらのフックを使用します。未対応要求はSTALLを返します。
フックの責務と完了・中断の扱いは[制御転送の設計](docs/usb-control.md)を参照してください。

## ホストテスト

ClangまたはGCCとCMake、Ninjaを使い、USBレジスタを変数に置き換えて
EP0とCDCの転送処理を検証します。SDCCによる実機向けビルドとは別に実行します。

```sh
cmake -S tests -B build/host-tests -G Ninja
cmake --build build/host-tests
ctest --test-dir build/host-tests --output-on-failure
```

実機のUSBタイミングやホストOSとの接続は、このテストの検証対象に含みません。

## License

This repository is published under [MIT License](./LICENSE).
