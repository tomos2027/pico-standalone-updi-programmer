# 開発者向けドキュメント

このドキュメントでは、ビルド、テスト、ソース構成、UPDI実装の概要を説明します。

## 1. 必要なツール

- CMake 3.13以降
- Python 3
- C++17対応のホストコンパイラ（テスト用）
- Arm GNU Toolchain
- Pico SDK 2.3.1
- no-OS-FatFS-SD-SDIO-SPI-RPi-Pico
- TinyUSB 0.18.0（`external/` に同梱）

picotoolは不要です。`tools/bin2uf2.py` がBINからUF2を生成します。

## 2. 現在の依存ディレクトリ構成

現在の `CMakeLists.txt` は、Pico SDKとFatFSライブラリを隣接する `pico-standalone-swd-programmer` から参照します。以下の構成を用意してください。

```text
<作業ディレクトリ>/
├── pico-standalone-updi-programmer/
└── pico-standalone-swd-programmer/
    ├── external/
    │   ├── pico-sdk-2.3.1/
    │   └── no-OS-FatFS-SD-SDIO-SPI-RPi-Pico-main/
    └── .tools/
        └── arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi/
```

TinyUSBは本プロジェクト内の `external/tinyusb-0.18.0` を使用します。

## 3. Pico向けビルド

プロジェクトのルートで実行します。

```bash
export ARM_TOOLCHAIN="$PWD/../pico-standalone-swd-programmer/.tools/arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi"
export PATH="$ARM_TOOLCHAIN/bin:$PATH"

cmake -S . -B build \
  -DPICO_TOOLCHAIN_PATH="$ARM_TOOLCHAIN" \
  -DCMAKE_BUILD_TYPE=MinSizeRel

cmake --build build -j2
```

成果物：

| ファイル | 用途 |
|---|---|
| `build/pico_standalone_updi_programmer.uf2` | 書き込み器Picoへの初回導入 |
| `build/pico_standalone_updi_programmer.elf` | デバッグとサイズ確認 |

アプリのC/C++コンパイルは `-Wall -Wextra -Werror` を使用しています。

## 4. ホスト側テスト

PC上でIntel HEX解析と模擬UPDI通信をテストできます。PicoやATtiny1604は不要です。

```bash
g++ -std=c++17 -Wall -Wextra -Werror \
  -Iinclude \
  src/intel_hex.cpp src/attiny1604_flasher.cpp tests/test_programmer.cpp \
  -o build/test_programmer_host

build/test_programmer_host
```

期待される出力：

```text
All Intel HEX and UPDI checks passed
```

サニタイザーを有効にする場合：

```bash
g++ -std=c++17 -Wall -Wextra -Werror \
  -fsanitize=address,undefined -fno-omit-frame-pointer \
  -Iinclude \
  src/intel_hex.cpp src/attiny1604_flasher.cpp tests/test_programmer.cpp \
  -o build/test_programmer_san

build/test_programmer_san
```

### 主なテスト項目

- 正常なIntel HEX
- LF、CRLF、行末空白
- チェックサム異常
- EOF欠落、EOF後のデータ
- 不正な16進文字、レコード長、未対応レコード
- 16KB範囲外アドレス
- UPDI初期化とデバイスID確認
- 全256ページ消去
- 64バイトページ書き込み
- 全データ照合と照合失敗アドレス
- デバイスID不一致、ACK異常、読み出しタイムアウト、NVM異常

## 5. ソース構成

| ファイル | 役割 |
|---|---|
| `src/main.cpp` | ファイル選択、書き込み手順、状態・進捗・結果表示 |
| `src/ch340_host.cpp` | TinyUSBホスト、CH340設定、BREAK、送受信、タイムアウト |
| `src/attiny1604_flasher.cpp` | UPDI、デバイス確認、消去・書き込み・照合 |
| `src/intel_hex.cpp` | Intel HEX検証と16KBイメージ生成 |
| `src/storage.cpp` | SDマウント、ルート・`attiny/` のHEX一覧、ファイル読み込み |
| `src/oled.cpp` | SSD1306初期化、I2Cアドレス検出、画面描画 |
| `src/buttons.cpp` | 4ボタンのデバウンスとWRITE長押し検出 |
| `src/hw_config.c` | SPI1 microSDとカード検出のピン設定 |
| `include/tusb_config.h` | TinyUSBホストとCH34xドライバ設定 |
| `tools/bin2uf2.py` | RP2040 BINからUF2生成 |
| `tests/test_programmer.cpp` | ホスト側HEX・UPDIテスト |

## 6. UPDI実装の概要

### CH340/CH341

- TinyUSBホストのCH34xドライバを使用
- 230400bps、8データビット、偶数パリティ、2ストップビット（8E2）
- CH340のベンダーコントロール転送でBREAKを生成
- 書き込みごとに送信バイト数と同じ数のエコーを読み捨て
- USB切断、制御転送失敗、送受信タイムアウトを検出

### ATtiny1604

- デバイスID：`0x1E9425`
- シグネチャ読み出し：`0x1100`、代替 `0x1080`
- SIBでtinyAVRとNVMリビジョン0を確認
- `NVMProg ` キーでプログラムモードへ移行
- フラッシュUPDIベース：`0x8000`
- ページサイズ：64バイト、全256ページ
- NVMCTRLベース：`0x1000`

NVMコマンド：

| コマンド | 値 |
|---|---:|
| WRITE_PAGE | `0x01` |
| ERASE_PAGE | `0x02` |
| PAGE_BUFFER_CLR | `0x04` |

ページ書き込み後は全16KBを読み戻して照合し、成功後にプログラムモードを終了してターゲットを再起動します。

## 7. 公開・リリース前の確認

1. ホスト側テストを実行します。
2. 可能ならAddressSanitizerとUndefinedBehaviorSanitizerでも実行します。
3. Pico向けビルドが警告なく成功することを確認します。
4. 実機でHEX選択、消去、書き込み、照合、ターゲット再起動を確認します。
5. ルートと `attiny/` の両方にあるHEXを表示できることを確認します。
6. 配線図とREADMEのGPIOが実機と一致していることを確認します。
7. 配布するUF2とソースが同じ変更内容から生成されていることを確認します。
8. 第三者ライセンス情報を配布物に含めます。
