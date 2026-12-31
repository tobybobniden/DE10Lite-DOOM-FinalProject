# 畫面資料量分析（組員 3）

目前這版的畫面存在 SDRAM（640x480、RGB565），系統時脈 50 MHz，SDRAM 匯流排 16-bit。

## 1. CPU 每幀寫入多少 bytes
RGB565 一像素 2 bytes：
`640 * 480 * 2 = 614,400 bytes`（剛好 600 KiB）

原本 DOOM 只畫 320x200 的 8-bit 索引（64,000 bytes），放大轉 RGB565 後變 9.6 倍，而且還沒算 flush L2 cache 的額外讀取。

## 2. VGA 每秒讀多少 bytes（60 Hz）
`614,400 * 60 = 36,864,000 bytes/s`（約 36.86 MB/s）

## 3. SDRAM 理論上限與 VGA 占比
16-bit 一次傳 2 bytes，50 MHz 理論上限：
`2 * 50,000,000 = 100,000,000 bytes/s`（100 MB/s）

VGA 讀取占比：
`36,864,000 / 100,000,000 = 36.864%`

這還是沒扣掉 SDRAM 開銷（refresh、延遲、仲裁等）的理論上限，實際可用頻寬更低，所以 VGA 跟 CPU 搶 SDRAM 會滿明顯的。

## 4. PC 版畫面確認
```sh
make -j2 -C sw pc
build/l1/doom_pc_det -iwad wad/doom1.wad --frames 5 --png 5:build/l1/title.png
cmp build/l1/title.png docs/evidence/2/l1-title.png && echo SAME
```
結果：
```text
SAME
```
