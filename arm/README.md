# Cortex-M0+ / M4Fで日本語を読む

漢字の読みから音声生成までを行うC99ライブラリです。声の基準はブラウザ版のGです。M0+版は整数演算で12 kHz、M4F版は単精度浮動小数点で24 kHzの音声を生成します。

| 構成 | 漢字 | リンク後のFlash | 作業領域 |
|---|---:|---:|---:|
| M0-small | 1,522字 | 44,042 B | 4,868 B |
| M4F-small | 1,522字 | 36,070 B | 11,268 B |
| M4F-medium | 1,932字 | 38,568 B | 11,268 B |
| M4F-large | 2,361字 | 42,440 B | 11,268 B |

Arm GNU Toolchain 16.2.0で、コード、声のモデル、読みの表、必要な演算補助をリンクしたサイズです。基板に合わせた起動処理、タイマー、音声出力ドライバー、入出力バッファーは別に必要です。作業領域に加えてスタックを確保してください。実機での検証は行っていません。

## PCで聴く

リトルエンディアンのPC、Cコンパイラ、shを使用します。このディレクトリで次のコマンドを実行すると、4つの試聴用プログラムができます。WAVの出力先には未使用のファイル名を指定します。

```sh
./host.sh
out/host/M0-small '室温は26.4度、湿度は58％です。' sensor.wav
out/host/M4F-large '白い封筒に、切手を貼ってください。' letter.wav
```

[12 kHzの音声例](https://raw.githubusercontent.com/ryoma-1125/kona-tts/main/samples/m0/sensor.wav) · [24 kHzの音声例](https://raw.githubusercontent.com/ryoma-1125/kona-tts/main/samples/m4f/letter.wav)

## 組み込む

1. Arm GNU ToolchainをPATHに追加し、このディレクトリで `./build.sh` を実行します。`out/構成名/libg.a` をリンクします。**同じ場所にある `probe.bin` はサイズ測定用です。基板へ書き込まないでください。**
2. M0+用は [m0/voice.h](m0/voice.h)、M4F用は [m4f/voice.h](m4f/voice.h) を使います。ABIはM0+用がsoft-float、M4F用がhard-floatです。対象の設定に合わせて再ビルドできます。
3. `g_bytes()` が返すバイト数以上の作業領域を用意します。M0+は4バイト境界、M4Fは8バイト境界にそろえます。入力は別の領域に置く、NULで終わるUTF-8の文字列です。
4. `g_say()` は処理が終わるまで戻りません。1回128サンプルの符号付き16ビット・モノラルPCMを、順にコールバックへ渡します。コールバックが戻ると領域が再利用されるため、必要なデータを再生用バッファーにコピーしてください。再生が追いつかないときは空きができるまで待ちます。

```c
#include <stdint.h>
#include "voice.h"

static uint64_t arena[(11268 + 7) / 8];  /* M0+では11268を4868に変更 */
extern void push_audio(const short *pcm, int n, void *context);

int announce(void) {
    if (g_bytes() > sizeof arena) return -1;
    return g_say(arena, "現在の温度は、23.5度です。", push_audio, 0);
}
```

戻り値は成功時に0、エラー時は負の数です。未登録の漢字はカナに直し、長い入力は分割してください。上限はM0+が192音素、M4Fが224音素です。読みの変換結果は終端を含めて1,024 B以内です。

ソースから組み込む場合、M0+では `m0/m0.c` と `m0/dsp/dsp.c`、M4Fでは `m4f/voice.c` を使います。どちらにも `m4f/kana/kana.c` と `m4f/kanji/kanji.c` が必要です。辞書の選び方とコンパイルオプションは [build.sh](build.sh) を参照してください。

[測定条件](https://github.com/ryoma-1125/kona-tts/blob/main/docs/measurements.md) · [ライセンス](../LICENSE) · [権利表示](../NOTICE)
