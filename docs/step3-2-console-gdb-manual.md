# Step 3-2 Console と printk の学習マニュアル

## Console と PixelWriter

Console は画面を固定幅の文字セルとして扱うカーネルのテキスト出力先です。
`KernelMain` は GOP から引き継いだ `FramebufferConfig` と 2 色を
`Console::Initialize` に渡し、`InitializePrintk(console)` で出力先を登録します。
初期化前の `printk` はログを破棄します。

`kernel/pixel_writer.hpp` の `PixelWriter` はピクセル座標で動きます。
`DrawChar` は `Glyph` と `GlyphRow` から得たビットを調べ、立っているビットを
`WritePixel` に渡します。たとえば `J` の字形の最初の点はセル内の `(3, 1)`
です。CPU は `y * pixels_per_scan_line + x` でピクセル番号を求め、基底
アドレスからその 4 倍だけ進めたアドレスに色を 1 バイトずつ書き込みます。
stride は走査線のピクセル間隔で、解像度の幅より大きい場合があります。
RGB では R/G/B/0、BGR では B/G/R/0 の順です。
`volatile` を付けたアクセスにより、コンパイラがこの書き込みを省略しません。
`WritePixel` は座標と framebuffer のバイト容量を確認します。

`kernel/font.h` のフォントは Step 3-1 の jdy-os オリジナル字形と、
今回同じ形式で作成した記号字形です。全データを CC0-1.0 とし、外部フォントは
取り込んでいません。7 行分の各 5 ビットを `GlyphRow` が 8×16 セルへ展開します。
ASCII の `0x20`〜`0x7E` を表示でき、改行を除く範囲外バイトは 1 バイトごとに `?`
として表示します。 [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/)

## 文字バッファ、カーソル、改行

`cells_[kMaxRows][kMaxColumns]` は 144 行 × 256 列の `char` 配列で、
36,864 バイトを使います。各行のメモリ上の間隔は 256 バイトです。
`rows_` と `columns_` は解像度を各セル寸法で整数除算し、それぞれ上限に収めます。
セルに満たない画面端と、上限を超える部分は Console の表示領域の外です。
縦か横に 1 セルも取れない場合、文字と改行の出力は何も行いません。

`static constinit Console console{}` は静的記憶域にあり、配列をカーネルの
スタックに置きません。今回の ELF では `.bss` は書き込み可能な `PT_LOAD`
に属します。ローダーは `p_filesz` バイトをコピーし、後続の
`p_memsz - p_filesz` バイトをゼロにします。`constinit` は動的初期化を
コンパイル時に排除します。表示領域の初期化は `Initialize` が明示的に行い、
`Clear` がセルを空白に、表示領域を背景色に、カーソルを `(0, 0)` に戻します。

`cursor_row_` と `cursor_column_` は次に書き込むセルです。`PutChar` はそこに
文字を保存し、`x = cursor_column_ * kFontWidth`、`y = cursor_row_ * kFontHeight`
で字形を描画して列を進めます。`PutString` は終端 NUL までこの処理を繰り返します。
`\n` と右端への書き込み直後はどちらも `NewLine` に進みます。右端の直後に
`\n` があればさらに 1 行進みます。最終行の右端への書き込みも直ちに
スクロールするため、1 行だけの画面では折り返した時点で行が空になります。

## スクロール

`NewLine` は列を 0 に戻し、最終行なら `Scroll` を呼びます。
`Scroll` は `cells_[row]` を `cells_[row - 1]` へ先頭側から順にコピーします。
コピー元は常にコピー先より後ろにあり、まだ読む行を上書きしません。
次に最終行のセルを空白にし、表示領域を背景色で塗り、残った空白以外の
字形を再描画します。`cursor_row_` は最終行に留まります。

この方式は通常のメモリにある 1 バイト単位の文字を移動し、framebuffer には
背景と字形を書き込みます。描画のたびに表示を再構築するため、表示領域に
別途描いた図形は消えます。framebuffer を直接移動する方式では、
既存のピクセル列を 16 走査線だけ上にコピーし、下端を塗ります。図形も
一緒に移動し、字形の展開は不要です。ピクセルの移動には stride と画素形式に
沿った重複安全なコピーが必要で、映像メモリの読み取りコストも発生します。

## 可変長引数と書式解析

`printk` は `va_start(args, format)` で可変長引数の走査を始めます。書式を
左から読み、普通の文字は直接 `PutChar` へ渡します。`%` を見つけると
`directive` で開始位置を覚え、`wide` と `specifier` を読みます。
指定に応じた型を `va_arg` で取り出し、最後に `va_end` を呼びます。

| 書式 | 呼び出し側の型と出力 |
| --- | --- |
| `%c` | `int` に昇格した文字 |
| `%s` | `const char*` が指す NUL 終端文字列。null は `(null)` |
| `%d` | `int` の符号付き 10 進数 |
| `%u` / `%x` | `unsigned int` の 10 進数 / 小文字 16 進数 |
| `%llu` / `%llx` | `unsigned long long` の 10 進数 / 小文字 16 進数 |
| `%p` | `void*` を `uintptr_t` に変換し、`0x` 付き小文字 16 進数で表示 |
| `%%` | 引数なしで `%` |

`%q`、`%lld`、`%08x` と、末尾で途切れた `%`、`%l`、`%ll` は見たまま
出力し、引数を消費しません。`%p` の null は `0x0` です。printf の
全書式を使えるとコンパイラが判定するのを避けるため、printf 形式の
`format` 属性は付けていません。`%llu` に `uint64_t` を渡す場合は
`static_cast<unsigned long long>(value)` で型を合わせてください。
指定と引数の型や個数が合わない呼び出しの動作は未定義です。

`PutUnsigned` は値を基数で割り、余りを `digits` で文字に変換します。
123 は余り 3、2、1 の順に得られるため、`reversed` を逆順に出力します。
`do` ループが 0 にも 1 桁を割り当てます。64 ビットの最大値は 10 進で
20 桁、16 進で 16 桁なので、20 バイトで収まり、終端 NUL は不要です。
負数は先に `-` を出し、`unsigned int` の法演算 `0u - magnitude` で
絶対値を得ます。これにより `INT_MIN` の符号付き反転による
オーバーフローを避けます。出力全体を保持する一時バッファはなく、
長い文字列は表示領域に合わせて折り返し、スクロールします。

## System V AMD64 ABI で CPU が受け渡すもの

`printk` は Kernel 内の System V AMD64 呼び出し規約に従います。
整数・ポインタは先頭から `rdi`、`rsi`、`rdx`、`rcx`、`r8`、`r9` を
使います。`rdi` は名前付きの `format` に使うため、可変長の整数・ポインタ
は `rsi` から始まり、レジスタを使い切るとスタックに続きます。
呼び出し元はベクトル引数レジスタ使用数の上限を `al` に伝えます。
今回の呼び出しは整数とポインタだけなので 0 です。

Clang が生成する関数入口のコードは参照される引数レジスタをメモリに保存します。
`va_list` の `reg_save_area` はその領域を指し、`gp_offset` は次の汎用
レジスタ引数のバイト位置です。`overflow_arg_area` はスタック側の次の引数を
指します。`va_arg` は指定型に応じて読み出し位置を選び、対応する位置を
進めます。ABI に `fp_offset` もありますが、ここでは浮動小数点を読み出しません。
[System V AMD64 psABI の Variable Argument Lists](https://gitlab.com/x86-psABIs/x86-64-ABI/-/blob/master/x86-64-ABI/low-level-sys-info.tex)

## GDB で初期化、描画、書式解析を追う

端末 1 で `make debug`、端末 2 で `gdb -q build/kernel.elf` を実行します。
QEMU は `continue` するまで停止します。ローダーが ELF を配置する前から
止められるよう、まずハードウェアブレークポイントを使用します。

```gdb
target remote localhost:1234
hbreak KernelMain
continue
p *config
p console.rows_
p output
delete 1
hbreak Console::Initialize
continue
finish
p console.rows_
p console.columns_
p console.cursor_row_
p console.cursor_column_
x/6cb &console.cells_[0][0]
delete breakpoints
```

`finish` 後は列と行が解像度に対応し、カーソルは `(0, 0)`、セルは空白です。
実測の 1280×800 では 160 列、50 行です。以下は最初の文字 `J` の描画を
追う操作です。

```gdb
break Console::PutChar
continue
p c
p this->cursor_column_
break kernel/pixel_writer.hpp:26
continue
p x
p y
set $pixel = (unsigned char *) pixel
x/4ub $pixel
next
next
next
next
x/4ub $pixel
delete breakpoints
break Console::NewLine
continue
p this->cursor_row_
p this->cursor_column_
x/6cb &this->cells_[0][0]
finish
p console.cursor_row_
p console.cursor_column_
delete breakpoints
```

最初の `PutChar` では `c = 'J'`、列は 0 です。`WritePixel` では
`x = 3`、`y = 1`、書き込み後の BGR は `255 242 235 0` です。
最初の `NewLine` の入口では `(0, 6)`、復帰後は `(1, 0)` になります。

```gdb
break kernel/printk.cpp:43
continue
x/s directive
p specifier
p wide
p args[0].gp_offset
delete breakpoints
break PutUnsigned
continue
p value
p base
```

最初の変換は `Framebuffer: %ux%u` の `%u` で、`specifier` は `'u'`、
`wide` は false、`gp_offset` は 8 です。`PutUnsigned` の `value` は
実際の横解像度、`base` は 10 です。

## GDB で Scroll の前後を比較する

`make debug` で QEMU を起動し直し、GDB を再接続します。初期化直後に GDB
上で行数だけ一時的に 2 にすると、起動表示の 2 回目の改行で `Scroll` に
入ります。この変更は実行中のメモリだけに適用されます。

```gdb
target remote localhost:1234
hbreak Console::Initialize
continue
finish
set variable console.rows_ = 2
delete breakpoints
break Console::Scroll
continue
p this->cursor_row_
p this->cursor_column_
x/6cb &this->cells_[0][0]
x/6cb &this->cells_[1][0]
finish
x/6cb &console.cells_[0][0]
x/6cb &console.cells_[1][0]
p console.cursor_row_
p console.cursor_column_
```

呼び出し前の先頭 6 セルは 0 行目が `JDY-OS`、1 行目が `======` です。
復帰後の 0 行目は `======`、1 行目は空白で、カーソルは `(1, 0)` です。

## 症状から切り分ける

- 起動表示が空であれば `KernelMain` に到達したか、`output` と `rows_`、
  `columns_` がセットされたかを確認します。`readelf -lW build/kernel.elf`
  で書き込み可能セグメントの `MemSiz` と `FileSiz` を確認できます。
- 行が斜めにずれる場合は `pixels_per_scan_line` と `horizontal_resolution`、
  色が入れ替わる場合は `pixel_format` と `pixel[0]`、`pixel[2]` を確認します。
- 文字が残る場合は `Scroll` と `Clear` の `FillRect` を確認します。
  `DrawChar` は字形の立っているビットに前景色を書きます。
- 大きな値が化ける場合は呼び出し時の型と `va_arg` の型を確認します。
  `disassemble /m printk` で引数を読み出す位置も調べられます。
- `make test` はホストの模擬 framebuffer で RGB/BGR、stride、番兵バイト、
  折り返し、複数回のスクロール、クリア、容量上限と書式を ASan/UBSan 付きで
  確認します。`nm -u build/kernel.elf` は空、`readelf -dW build/kernel.elf` は
  動的セクションなし、`readelf -SW build/kernel.elf` には `.init_array` が
  ないことが期待されます。
