# Pico Standalone UPDI Programmer

> Standalone ATtiny1604 SerialUPDI programmer using Raspberry Pi Pico, CH340/CH341, microSD, SSD1306 OLED, and four buttons. No PC is required after the initial setup.

Raspberry Pi Pico（RP2040）をUSBホストにし、ATtiny1604基板上のCH340/CH341経由でファームウェアを書き込むスタンドアロン書き込み器です。microSD内のIntel HEXをOLEDと4ボタンで選択し、消去・書き込み・全データ照合・ターゲット再起動までを行います。

**ATtiny1604実機への書き込みを確認済みです。**

## 特徴

- 初回セットアップ後はPC不要
- CH340/CH341をPicoのUSBホスト機能で直接制御
- SerialUPDI、230400bps、8E2、BREAK再試行
- ATtiny1604のデバイスID `0x1E9425` を確認
- Intel HEXを消去前に検証
- SDルートと `attiny/` ディレクトリのHEXを一覧表示
- 16KBフラッシュの消去・64バイトページ書き込み・全データ照合
- SSD1306 OLEDに進捗とエラーを表示
- EEPROM、ヒューズ、USERROWは変更しない
- ホストPCで実行できるHEX・UPDI模擬テストを同梱

## 対応ハードウェア

| 項目 | 対応 |
|---|---|
| 書き込み器 | Raspberry Pi Pico（RP2040） |
| ターゲット | ATtiny1604 |
| USBシリアル | CH340 / CH341 |
| OLED | SSD1306 128×64、I2C `0x3C` / `0x3D` |
| SDカード | SPI接続microSD、FAT32推奨 |
| ファームウェア | ATtiny1604用Intel HEX |

Pico 2 / RP2350、FTDI、CP210x、PL2303、ATtiny1604以外のターゲットには対応していません。

## ドキュメント

| ドキュメント | 内容 |
|---|---|
| [docs/HARDWARE.md](docs/HARDWARE.md) | 部品、最終ピン配置、USB OTG接続、給電上の注意 |
| [docs/USAGE.md](docs/USAGE.md) | HEXの準備、書き込み操作、画面表示、エラー対処 |
| [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) | ビルド、テスト、ソース構成、UPDI実装情報 |
| [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) | 使用コンポーネントとライセンス情報 |

## クイックスタート

### 1. Picoへ書き込み器ファームウェアを導入

初回のみPCを使用します。

1. PicoのBOOTSELボタンを押しながらPCへ接続します。
2. ビルドした `build/pico_standalone_updi_programmer.uf2` をPicoへコピーします。
3. PicoをPCから取り外します。

ビルド方法は[開発者向けドキュメント](docs/DEVELOPMENT.md)を参照してください。

### 2. microSDを準備

FAT32のmicroSDへ、ATtiny1604用HEXを配置します。

```text
/
├── game.hex
├── clock.hex
└── attiny/
    ├── asteroids.hex
    └── invaders.hex
```

ルートと `attiny/` を合わせて最大32件を表示します。`attiny/` は省略できます。

### 3. 配線

| 機能 | Pico GPIO |
|---|---|
| OLED SDA / SCL | GP4 / GP5（I2C0） |
| SD CS / Card Detect | GP6 / GP7 |
| SD MISO / CLK / MOSI | GP8 / GP10 / GP11（SPI1） |
| PREV / NEXT | GP26 / GP27 |
| WRITE / BACK | GP28 / GP9 |

ボタンは各GPIOとGNDの間に接続します。USB OTGアダプタでPicoとATtiny1604基板上のCH340/CH341を接続し、PicoのVBUS（40番ピン）へ5Vを供給します。

詳細と給電上の注意は[ハードウェアドキュメント](docs/HARDWARE.md)を必ず確認してください。

### 4. 書き込み

1. PREV / NEXTでHEXを選択します。
2. `CH340 READY` を確認します。
3. WRITEを1.5秒以上長押しします。
4. 以下の順で処理が進みます。

```text
CHECK HEX
CHECK CH340
CONNECT TARGET
ERASE
WRITE
VERIFY
PASS
```

`PASS` と `WRITE + VERIFY OK` が表示されれば完了です。

## OLED表示の例

```text
PICO UPDI WRITER
OLED OK I2C 0X3C
STARTING USB HOST
```

ファイル選択時のUSB状態：

| 表示 | 意味 |
|---|---|
| `NO CH340` | USBシリアル変換ICを検出していません |
| `CH340 READY` | CH340/CH341を検出しています |

`CH340 READY` はATtiny1604本体の確認完了ではありません。デバイスIDの確認はWRITE後に行います。

## 重要な注意事項

- ターゲットの従来のフラッシュ内容は全て消去されます。
- `ERASE`、`WRITE`、`VERIFY` の途中で電源を切ったり、USBやSDを抜いたりしないでください。
- 書き込み中はキャンセルできません。
- ターゲットを別電源で駆動する場合は、USB VBUSとの二重給電を避けてください。
- `ERASE` または `WRITE` 後に失敗した場合は、従来ファームウェアが残っていないことがあります。電源を切らずに再書き込みしてください。

## リポジトリ構成

```text
.
├── CMakeLists.txt
├── README.md
├── THIRD_PARTY_NOTICES.md
├── docs/
│   ├── HARDWARE.md
│   ├── USAGE.md
│   └── DEVELOPMENT.md
├── include/
├── src/
├── tests/
├── tools/
└── external/
    └── tinyusb-0.18.0/
```

## 制限事項

- ATtiny1604のみに対応
- CH340/CH341のみに対応し、BREAK制御が必要
- Intel HEXのタイプ00と01のみに対応
- BINやUF2をターゲットへ書き込む機能はありません
- EEPROM、ヒューズ、USERROWの書き込み、ロック解除には非対応
- SDではルートと `attiny/` の直接配下だけを検索し、再帰検索は行いません

## 第三者コンポーネント

TinyUSB、Pico SDK、FatFS関連ライブラリを使用しています。各コンポーネントのライセンスと出典は[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)を参照してください。
