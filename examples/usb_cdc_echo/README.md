# USB CDC エコーバックテスト

## Overview

USB CDC ACMの仮想シリアルポートで、受信したバイナリデータをそのまま返すサンプル

UART1には起動メッセージとUSB SETUPの診断ログが `9600bps / 8N1` で出力されます。

## ビルドと実行

```sh
cmake --preset target
cmake --build --preset target --target usb_cdc_echo
wchisp flash build/target/examples/usb_cdc_echo/usb_cdc_echo.ihx
```

通常起動後、PCに現れるCDCポートを開き、送信したデータがそのまま返ることを確認します。

CDC設定の初期値は `115200bps / 8N1` となっています。設定変更は保持・読み戻しのみで、エコー速度には影響しません。
