# CH552Eを使ってみる

## Overview

CH552Eの色々なペリフェラルで遊ぶ

実装例は[examples](./examples/)ディレクトリに配置しています。

## Requirements

- [SDCC](https://sdcc.sourceforge.net/)
- CMake 3.21以降
- Ninja
- プログラマ (ローカルでは [wchisp](https://github.com/ch32-rs/wchisp) を利用)

## SDKとして利用する

FetchContentまたは`add_subdirectory()`で取り込み、必要なターゲットをリンクできます。

| ターゲット | 内容 |
| --- | --- |
| `ch552e::core` | レジスタ定義などの公開ヘッダー、メモリ操作 |
| `ch552e::usb` | USBデバイス共通処理。coreへの依存を含む |
| `ch552e::uart1` | UART1ドライバ。coreへの依存を含む |

利用先の`CMakeLists.txt`の例です。`GIT_TAG`には利用するコミットのSHAを指定してください。

```cmake
cmake_minimum_required(VERSION 3.21)
project(my_firmware LANGUAGES C)

include(FetchContent)
set(CH552E_F_SYS 6000000UL CACHE STRING "CH552 system clock frequency")
FetchContent_Declare(ch552e_sdk
    GIT_REPOSITORY https://github.com/Enchan1207/ch552e_dev.git
    GIT_TAG <commit-sha>
)
FetchContent_MakeAvailable(ch552e_sdk)

add_executable(app main.c usb_descriptors.c usb_endpoints.c usb_requests.c)
target_link_libraries(app PRIVATE ch552e::usb ch552e::uart1)
```

### ツールチェーンとビルド設定

SDKは利用先で選択したSDCCツールチェーンを使います。利用先の最初の`project()`より前に、
`CMAKE_TOOLCHAIN_FILE`を指定してください。

例:

```sh
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=/path/to/toolchain.cmake
cmake --build build
```

**NOTE**: このリポジトリの `cmake/ch552e_toolchain.cmake` はFetchContentでの取り込み時に適用されません。
利用先のtoolchainでは、SDCCのmcs51ターゲット、メモリモデル、コード領域・xRAMサイズなどを設定し、アプリとSDKで揃えてください。

パラメータ`CH552E_F_SYS`のデフォルト値は`6000000UL`で、SDKと利用先へCのコンパイル定義`F_SYS`として伝わります。
実際のクロック設定はアプリ側で行い、この値と一致させてください。

UARTのボーレートを変更するには、利用先の`CMakeLists.txt`で、
`FetchContent_MakeAvailable(ch552e_sdk)`の後に次を追加してください。

```cmake
# 115200bpsを設定する場合
target_compile_definitions(ch552e_uart1 PUBLIC
    UART1_BAUD_RATE=115200
)
```

UARTのバッファサイズや配置を変更する場合も、同じ方法で対応するマクロを指定してください。

## License

This repository is published under [MIT License](./LICENSE).
