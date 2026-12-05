# 簡報素材來源（SOURCES）

> 以下事實僅採用實際讀到的頁面內容。標示「搜尋摘要」者只來自搜尋結果的片段，未開啟原頁確認；查不到的標「未確認」。

## 1. DOOM（1993，id Software）

- 事實：DOOM 是 id Software 開發並自行發行的第一人稱射擊遊戲，MS-DOS 版於 1993 年 12 月 10 日（北美）發售；劇情是太空陸戰隊員從火星衛星一路打到地獄。（維基百科頁面）
- 搜尋摘要：開發始於 1992 年；id 與原發行商 Apogee 斷開，改為自行發行。
- 出處網址：https://en.wikipedia.org/wiki/Doom_(1993_video_game)
- 圖片檔名：`docs/img/doom-gameplay.jpg`（320 × 240）
- 圖片來源網址：https://en.wikipedia.org/wiki/File:Doom_ingame_1.png
- 授權：未確認。此檔案在英文維基百科的 /wikipedia/en/ 路徑下，不在 Commons；頁面未標示授權，推測為非自由使用（合理使用），使用前需自行確認。Commons 搜尋未找到可自由使用的 DOOM 畫面截圖。

## 2. 在圖形計算機上跑 DOOM

- 事實：nDoom 是 DOOM 的 source port，目標平台是 TI-Nspire CX CAS（照片中畫面為 nDoom 執行中）。作者是 Mrakoplaz（搜尋摘要，來自 doomwiki 條目片段，未開啟原頁）。
- 搜尋摘要：TI-83 / TI-84 上的 DOOM 版本多為 TI-BASIC 或簡化的 fan 版本；「TI-84 Plus 上可跑的完整 DOOM」未確認。
- 出處網址：https://www.tomshardware.com/news/Doom-2-nDoom-2-TI-Nspire-CX-calculator-Ndless-3.1,14525.html
- 圖片檔名：`docs/img/calculator.jpg`（1075 × 807）
- 圖片來源網址：https://cdn.mos.cms.futurecdn.net/aiHJceCK8N3sHBdt7dE6VN.jpg（Tom's Hardware 報導的配圖）
- 授權：未確認。
- 備註：Commons 上有 TI-Nspire CX CAS 的照片（CC BY-SA 3.0，作者 Joerg Woerner），但照片中沒有 DOOM 畫面，因此未採用。

## 3. 在 Minecraft 裡跑 DOOM

- 事實：ModPunchtree 在 Minecraft 中做出 IRIS 紅石電腦，自製 16 位元 CPU，可執行被大幅簡化的 DOOM。遊戲媒體 Game*Spark 報導標題寫明「未使用 Mod、指令方塊與資料包」（日文頁面標題）。
- 搜尋摘要（builder 的 Reddit 貼文，未開啟原頁）：CPU 為自製 16-bit；RAM 8 kB、ROM 64 kB、螢幕 96 × 64、16 色；沒有 GPU，所有渲染都由電腦上的軟體完成；程式碼以 URCL 撰寫。
- 搜尋摘要（Game*Spark 內文，未完整讀到）：地圖以 E1M1 為基礎，但去掉了扇區高度，牆、地板、天花板只用單色；只有起始手槍。
- 速度：約 23 秒一幀（搜尋摘要）；未確認是否為 Minecraft 的即時執行速度。
- 限制：完整版 DOOM 跑得太慢，因此做了大幅精簡。Sportskeeda 報導的螢幕規格為 64 × 48，與 builder 的 96 × 64 不一致，未能確認哪一個正確。
- 注意：常見文章說的「VM Computers mod」是另一個做法（VirtualBox 跑虛擬機），不是紅石電腦，不可混為一談。
- 出處網址：https://www.gamespark.jp/article/2024/04/08/140147.html（日文）
- 圖片檔名：`docs/img/minecraft.jpg`（600 × 337）
- 圖片來源網址：https://www.gamespark.jp/imgs/ogp_f/868590.jpg（Game*Spark 的 og:image；畫面中可見 "IRIS"、"Built By Mod Punchtree" 與 DOOM 標題畫面）
- 授權：未確認。

## 4. 在 PDF 裡跑 DOOM（doompdf）

- 事實：doompdf 由 ading2210 製作，是 ozkl/doomgeneric 的 fork。它利用 PDF 內建的 JavaScript，用舊版 Emscripten 把 C 編譯成 asm.js。畫面不是用圖形繪製，而是「為螢幕每一列建立一個文字欄位，再把欄位內容設為各種 ASCII 字元」。原頁說是 6 色單色顯示。
- 效能：原頁形容為「pretty poor but playable」；每一幀更新文字約 80 ms。
- 授權：GNU GPL v2（GitHub 頁面）。
- 搜尋摘要：發表時間為 2025 年 1 月（The Register 2025/01/14）；PC Gamer 標題稱作者為 high schooler（高中生），未在原頁確認。
- 瀏覽器需求：GitHub 頁面寫 Chromium 與 Firefox 都有實作 JavaScript 的 PDF 子集；搜尋摘要則說 Firefox 不支援，兩者互相矛盾，未確認。
- 出處網址：https://github.com/ading2210/doompdf
- 圖片檔名：`docs/img/pdf.jpg`（1033 × 581，約 289 KB）
- 圖片來源網址：https://cdn.mos.cms.futurecdn.net/NqjgPa4Z3LS3h92C3Gco9i-1033-80.jpg（Tom's Hardware 報導的 og:image，原文：https://www.tomshardware.com/video-games/doom-ported-to-run-directly-from-a-pdf-file-doompdf-port-runs-at-approximately-12-5-fps）
- 授權：未確認。圖片內容為 DOOM 畫面的點陣／文字化呈現，看起來是 doompdf 的渲染，但原報導文字未確認此點。

## 5. 用細菌（大腸桿菌）顯示 DOOM 畫面

- 事實：MIT 生物技術博士生 Lauren "Ren" Ramlan 用 E. coli 做成 1-bit 顯示器，每個培養孔（cell）為一個像素，亮（螢光）或暗。控制器把二進位影格資料轉成細胞狀態，方法是加入或拿掉控制螢光的 repressor。網格為 32 × 48。
- 時間：點亮一幀約 70 分鐘；重置回原狀態約 8 小時 20 分鐘；合計約每幀 9 小時。以 35 fps 估算，玩完整遊戲約需 599 年。PopSci 說這是「單一幀」，並非即時播放。
- 做法：PopSci 只說細胞是螢幕（display），未明確說遊戲程式在哪裡執行；原文未提到「真正跑遊戲程式」。
- 實作或模擬：PopSci 說 Ramlan 發表了論文。文中描述為實體實驗（細胞在 well plate 中培養），但未明確說明所有數據都來自實際濕實驗，還是包含計算值。未確認。
- 搜尋摘要（Engadget、The Register 等，2024 年 1 月）：遊戲運算由一般電腦負責，細菌只負責發光顯示；「599 年」來自模擬估算。
- 出處網址：https://www.popsci.com/science/doom-e-coli-cells
- 圖片檔名：`docs/img/bacteria.jpg`（1200 × 675）
- 圖片來源網址：https://www.popsci.com/wp-content/uploads/2024/01/31/doom-e-coli.jpg （PopSci 文章的 og:image，即 32 × 48 細胞顯示器上的 DOOM 影格）
- 授權：未確認。

## 備註

- 所有圖片均已實際打開檢查，內容符合各主題（DOOM 截圖、nDoom 在 TI-Nspire 執行、IRIS 在 Minecraft 中的 DOOM 畫面、doompdf 文字化畫面、細菌顯示器上的 DOOM 影格）。
- 原始下載檔不在專案內，只保留在暫存區。
