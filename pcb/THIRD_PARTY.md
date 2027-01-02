# 外部ライブラリ

## USB-Cシンボル

- ライブラリID: `devboard:USB_C_Receptacle_Neltron_5077CR-16SMC2`
- 元シンボル: `Connector:USB_C_Receptacle_USB2.0_16P`（インストール済みKiCad 9.0.4の標準ライブラリ）
- 作者: KiCad library team / KiCad community
- 出典: <https://gitlab.com/kicad/libraries/kicad-symbols>
- ライセンス: [CC-BY-SA-4.0（KiCadライブラリの例外付き）](https://www.kicad.org/libraries/license/)。このコピーにも同じ条件を適用します。
- 変更: シンボル名、Value、Footprint、Datasheet、Description、フットプリントフィルターを5077CR向けに変更しています。ピン番号・ピン名・図形は変更していません。

配置時は上記ライブラリIDを選択してください。5077CRのフットプリントが設定済みです。
16接点およびシールドの全ピン番号がフットプリントと一致することを確認しています。

## USB_C_Receptacle_Neltron_5077CR-16SMC2

- 対象部品: `Neltron 5077CR-16-SMC2-BK-TR`
- ライブラリID: `devboard:USB_C_Receptacle_Neltron_5077CR-16SMC2`
- 作者: asukiaaa
- 出典: <https://github.com/asukiaaa/asukiaaa-kicad-footprints.pretty/blob/dfbf3b7bd81028c4ec11940d20d3449897818238/USB_C_Receptacle_Neltron_5077CR-16SMC2.kicad_mod>
- 取得コミット: `dfbf3b7bd81028c4ec11940d20d3449897818238`
- ライセンス: MIT ([公開元の表記](https://github.com/asukiaaa/asukiaaa-kicad-footprints.pretty/blob/dfbf3b7bd81028c4ec11940d20d3449897818238/README.md))
- 変更:
  - KiCad 9形式へ変換しました。
  - 別型番HRO製コネクタの3Dモデル参照を削除しました。
  - 位置決め穴との銅箔クリアランスを確保するため、以下の変更を加えています:
    - 幅の広い電源・GNDパッド8個（A1/A4/A9/A12/B1/B4/B9/B12）について、穴側の端を0.10 mm短縮しました。長さは1.40 mmから1.30 mm、中心Y座標は-3.80 mmから-3.85 mmとし、反対側の端・幅・穴位置は維持しています。

### MIT License

Author attribution: asukiaaa

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.

## USB_C_Receptacle_GCT_USB4105-xx-A_16P_TopMnt_Horizontal_Clearance025

- 対象部品: GCT USB4105-GF-A
- 元フットプリント: `Connector_USB:USB_C_Receptacle_GCT_USB4105-xx-A_16P_TopMnt_Horizontal`（KiCad 9標準ライブラリ）
- 作者: KiCad library team / KiCad community
- 出典: <https://gitlab.com/kicad/libraries/kicad-footprints>
- ライセンス: [CC-BY-SA-4.0（KiCadライブラリの例外付き）](https://www.kicad.org/libraries/license/)。このコピーにも同じ条件を適用します。
- 変更: 位置決め穴との0.25 mmの銅箔クリアランスを確保するため、GNDパッドA1/A12/B1/B12の穴側を0.10 mm短縮。長さ1.15→1.05 mm、中心Y -3.68→-3.73 mm。幅・反対側の端・穴位置は維持しています。
- 現在のJ1は標準シンボル `Connector:USB_C_Receptacle_USB2.0_16P` と、このプロジェクト用フットプリントを使用します。上記Neltron用ライブラリは旧設計用です。
