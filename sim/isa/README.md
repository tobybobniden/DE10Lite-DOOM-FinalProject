# rv32im ISA 模擬器（L2）

建置（WSL）：`make -C sim/isa` → `build/l2/rv32sim`。韌體與映像：`make -C sw fw -j2` → `build/l2/*.bin`、`build/l2/image*.bin`。

## 用法

```
build/l2/rv32sim [選項] build/l2/image.bin
  --cpi X  --penalty N          cycle 模型參數（預設 1.3、20）
  --icache-bytes/--dcache-bytes/--line   預設 4096/4096/32，直接對映
  --store-alloc                 D$ store miss 也配置（預設：寫穿、不配置）
  --dump-index N[,M..]          在第 N 幀寫 frame_N.idx（320x200 索引）與 frame_N.pal（768 B RGB）
  --png N:PATH                  第 N 幀的 VRAM + 硬體調色盤（4-bit 量化，規則同 L1）轉 640x480 PNG
  --run-to-end                  dump 完成後不停止，跑到韌體結束
  --stop-frame N  --max-instr N  --fill HEX  --frame-csv F  --stats F  --out-dir D  --quiet
```

退出碼：韌體寫入的結束碼（0 = 成功）、3 = 模擬器錯誤（非法指令、存取未映射位址）、4 = dump 錯誤、5 = `--max-instr`。
UART 輸出到 stdout；統計摘要到 stderr（`--stats` 寫成 key=value）。

## 韌體協定（`sw/fw/de10_fw.h`）

- `ctrl_scratch` 寫入值 `< 0xD0E00000`：幀邊界，值為幀號（第 N 次 `DG_DrawFrame`，1 起算）。
- `ctrl_scratch` 寫入 `0xD0E00000 | code`：韌體結束，結束碼 `code`。timedemo 正常結束寫 0。
- 畫格資訊區塊（frame info）：`fw_base + 0x10` 起 4 個 32-bit word，由 `crt0.S` 保留位置，韌體在寫幀號前填入：
  magic `0x4D303144`、索引 buffer 位址（`I_VideoBuffer`：DIRECT 模式為 VRAM，COPY 模式為 SDRAM buffer）、768 B RGB 調色盤位址（`de10_palette_rgb`）、DOOM `gametic`。
- 640×480 PNG 由 VRAM 與硬體調色盤（`palette_base`，12-bit）以 L1 相同的 4-bit → RGB565 → 8-bit 規則產生。

## 模擬的硬體

- rv32im + Zicsr（`rdcycle`／`rdinstret`／`rdtime` 回傳模型值，其他 CSR 讀 0、寫忽略）；無中斷、無陷阱；ecall／ebreak 視為錯誤。
- 64 MiB `main_ram`（base 0x40000000），PC 從 `fw_base` 起；misaligned 存取照常執行但計數並警告一次（VexRiscv standard 會陷阱）。
- 視訊：`vram_base`（0x80000000，64000 B，byte／halfword／word 存取，1 cycle、不經 D$ 模型）與 `palette_base`（0x80010000，256 個 12-bit word，只寫）；
  CSR `video_vblank`、`video_frame_count` 依模型 cycles 產生（50 MHz 下一幀 833,333 cycles，525 行中最後 45 行為 vblank）。
- CSR（位址取自 memmap.h 的 `CSR_*`，由 `tools/gen_memmap.py` 依 LiteX csr.json 產生）：UART `rxtx`/`txfull`/`rxempty`/`txempty`；timer0 `uptime_latch`(+0x20)、`uptime_cycles` hi(+0x24)／lo(+0x28)，值為模型 cycles；
  `ctrl_scratch`。其他 CSR 第一次存取警告一次。
- cycle 模型：`cycles = instr × CPI_base + (I_miss + D_miss) × miss_penalty`；D$ 寫穿、不配置，store 不計 penalty；不模擬 LiteDRAM L2，
  韌體不再呼叫 `flush_l2_cache()`（已移除；`l2_flush_base` 區域保留但未使用）。
