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

現段階ではディスクリプタの構成とEP0での取得、EP1/EP2の初期化・転送APIに対応しています。
ACMの`bmCapabilities=0x02`で宣言しているLine Coding・Control Line Stateの要求と
`SERIAL_STATE`通知、UARTとの中継は後続で実装します。
シリアルポートとしての利用にはこれらの実装が必要です。現在のUART1は引き続きログ出力に使用します。

EP0にはクラス・ベンダー要求用のフックを用意しています。
データなし要求と、1パケット（最大64バイト）のデータIN/OUTに対応します。
現在のアプリ実装は未対応要求としてSTALLを返します。
フックの責務と完了・中断の扱いは[制御転送の設計](docs/usb-control.md)を参照してください。

## ホストテスト

ClangまたはGCCとCMake、Ninjaを使い、USBレジスタを変数に置き換えて
EP0の転送処理を検証します。SDCCによる実機向けビルドとは別に実行します。

```sh
cmake -S tests -B build/host-tests -G Ninja
cmake --build build/host-tests
ctest --test-dir build/host-tests --output-on-failure
```

実機のUSBタイミングやホストOSとの接続は、このテストの検証対象に含みません。

## License

This repository is published under [MIT License](./LICENSE).
