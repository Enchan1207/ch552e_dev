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

現段階ではディスクリプタの構成とEP0での取得に対応しています。
ACMの`bmCapabilities=0x02`で宣言しているLine Coding・Control Line Stateの要求と
`SERIAL_STATE`通知、EP1/EP2の初期化・転送処理、UARTとの中継は後続で実装します。
シリアルポートとしての利用にはこれらの実装が必要です。現在のUART1は引き続きログ出力に使用します。

## License

This repository is published under [MIT License](./LICENSE).
