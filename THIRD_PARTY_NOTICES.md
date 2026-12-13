# 第三者コンポーネントとライセンス

このプロジェクトでは、以下の第三者コンポーネントを使用しています。各コンポーネントには、それぞれのライセンスが適用されます。

## 使用コンポーネント

| コンポーネント | バージョン | ライセンス | 用途・出典 |
|---|---|---|---|
| TinyUSB | 0.18.0 | MIT | USBホストとCH34xドライバ。[hathach/tinyusb](https://github.com/hathach/tinyusb/tree/0.18.0) |
| Pico SDK | 2.3.1 | BSD 3-Clause | RP2040向けビルドとハードウェア制御。[raspberrypi/pico-sdk](https://github.com/raspberrypi/pico-sdk/tree/2.3.1) |
| no-OS-FatFS-SD-SDIO-SPI-RPi-Pico | 使用中の同梱版 | Apache License 2.0 | microSDとFatFS統合。[carlk3/no-OS-FatFS-SD-SDIO-SPI-RPi-Pico](https://github.com/carlk3/no-OS-FatFS-SD-SDIO-SPI-RPi-Pico) |
| FatFs | 上記ライブラリ同梱版 | FatFs License（BSD-style） | FATファイルシステム。[FatFs](https://elm-chan.org/fsw/ff/) |

## ライセンス文の所在

現在の開発環境では、各ライセンスを以下に保持しています。

| コンポーネント | ライセンスファイル |
|---|---|
| TinyUSB | `external/tinyusb-0.18.0/LICENSE` |
| Pico SDK | `../pico-standalone-swd-programmer/external/pico-sdk-2.3.1/LICENSE.TXT` |
| no-OS-FatFS-SD-SDIO-SPI-RPi-Pico | `../pico-standalone-swd-programmer/external/no-OS-FatFS-SD-SDIO-SPI-RPi-Pico-main/LICENSE` |
| FatFs | `../pico-standalone-swd-programmer/external/no-OS-FatFS-SD-SDIO-SPI-RPi-Pico-main/src/ff15/LICENSE.txt` |

依存ソースをリポジトリや配布物へ含める場合は、各ライセンスファイルと著作権表示を削除せずに保持してください。バイナリ形式で配布する場合も、各ライセンスの再配布条件を確認してください。

## TinyUSBの著作権表示

TinyUSB 0.18.0のライセンスには、以下の著作権表示が含まれます。

```text
The MIT License (MIT)
Copyright (c) 2018, hathach (tinyusb.org)
```

ライセンス全文は `external/tinyusb-0.18.0/LICENSE` を参照してください。

## Pico SDKの著作権表示

Pico SDK 2.3.1のライセンスには、以下の著作権表示が含まれます。

```text
Copyright 2020 (c) 2020 Raspberry Pi (Trading) Ltd.
```

ライセンス全文はPico SDKの `LICENSE.TXT` を参照してください。

## FatFsの著作権表示

FatFsの著作権者はChaNです。FatFs Licenseでは、ソース再配布時に著作権表示、条件、免責事項を保持する必要があります。詳細はFatFsライブラリ同梱の `LICENSE.txt` を参照してください。

## 技術資料

実装の参照先：

- [ATtiny1604 - Microchip](https://www.microchip.com/en-us/product/ATTINY1604)
- [megaTinyCore](https://github.com/SpenceKonde/megaTinyCore)
- [TinyUSB CH34xホストドライバ](https://github.com/hathach/tinyusb/tree/0.18.0/src/class/cdc)

ATtiny1604、TinyUSB、Pico SDK、FatFS、megaTinyCoreの名称と著作権は、それぞれの権利者に帰属します。
