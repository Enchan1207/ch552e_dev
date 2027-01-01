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

エコー例をビルド

```sh
cmake --build --preset target --target usb_cdc_echo
```

生成物は`build/target/examples/usb_cdc_echo/usb_cdc_echo.ihx`です。
DFUモードでの書き込みは次のように行います。

```sh
wchisp flash build/target/examples/usb_cdc_echo/usb_cdc_echo.ihx
```

## ディレクトリ構成

`src/`は`usb`・`uart1`・`ch552e`の共通ライブラリ、`include/`はその公開ヘッダです。
`examples/`以下の各ディレクトリに、独立した実行ターゲットと`CMakeLists.txt`を置きます。
各例がmain、USBディスクリプタ、EP構成、CDC処理、診断処理とそれらのRAM配置を持ちます。
共通ライブラリは実装例のヘッダやソースに依存しません。

現在の実装例は`examples/usb_cdc_echo/`です。USBエコーと、SETUP要求のUART1ログを提供します。
SETUP FIFOはこの例のローカル実装であり、SDKの公開機能には含めません。
別の例を追加する際は、そのディレクトリのCMakeで実行ターゲットを定義し、
必要な共通ライブラリをリンクして`examples/CMakeLists.txt`から追加します。

## USB構成

`usb_cdc_echo`ではCDC ACM 1ポート分のディスクリプタを定義しています。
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
UART未接続の仮想ポートとして、DTRのON/OFFに合わせてDCD/DSRを通知します。

UARTとの中継は後続の対応です。現在のUART1は引き続きログ出力に使用し、
EP2 OUTの受信データはEP2 INへそのままエコーバックします。
mainループから`usb_cdc_echo_poll()`を呼び、送信待ちの間は受信データを保持します。
CDCの動作方針と実機確認手順は[CDC ACMの設計](docs/usb-cdc.md)を参照してください。

EP0にはクラス・ベンダー要求用のフックを用意しています。
データなし要求と、1パケット（最大64バイト）のデータIN/OUTに対応します。
アプリ側のCDC処理はこれらのフックを使用します。未対応要求はSTALLを返します。
フックの責務と完了・中断の扱いは[制御転送の設計](docs/usb-control.md)を参照してください。

## ホストテスト

ClangまたはGCC（C11・C++17対応）とCMake、Ninja、GoogleTestを使い、USBレジスタを変数に置き換えて
EP0とCDCの転送処理を検証します。SDCCによる実機向けビルドとは別に実行します。
テストはC++で記述し、製品コードはホスト側でもCとしてコンパイルします。
GoogleTest v1.17.0は構成時にCMakeのFetchContentで取得し、SHA256を検証します。
初回構成にはネットワーク接続が必要です。

```sh
cmake -S tests -B build/host-tests -G Ninja
cmake --build build/host-tests
ctest --test-dir build/host-tests --output-on-failure
```

各テストケースはCTestへ個別に登録されます。たとえばCDCのケースだけを実行するには
`ctest --test-dir build/host-tests -R '^CdcTest\.' --output-on-failure`を使います。
取得済みのGoogleTestソースを使う場合は、構成時に
`-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=/path/to/googletest`を指定できます。

実機のUSBタイミングやホストOSとの接続は、このテストの検証対象に含みません。

## License

This repository is published under [MIT License](./LICENSE).
