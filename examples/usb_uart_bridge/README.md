# USB–UART ブリッジ

## Overview

USB CDC ACMの仮想シリアルポートとUART1を双方向に中継するサンプル

## ビルドと実行

```sh
cmake --preset target
cmake --build --preset target --target usb_uart_bridge
wchisp flash build/target/examples/usb_uart_bridge/usb_uart_bridge.ihx
```

UARTアダプタのTXをCH552EのRXD1へ、RXをTXD1へ接続し、GNDを共通にします。

通常起動後、PC側のCDCポートとUARTアダプタをともに `9600bps / 8N1`、フロー制御なしで開きます。
双方からデータを送信し、反対側で同じ内容を受信できることを確認します。

UARTの通信設定は `9600bps / 8N1` 固定となっています。CDC側の設定を変更しても、UARTの通信設定には反映されません。
