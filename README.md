# 基於雙 ESP32 與 FreeRTOS 之自適應可見光通訊加密及錯誤修正系統

ESP32-Based Adaptive Visible Light Communication System with FreeRTOS, Encryption and Error Correction

**Phase 6　FreeRTOS 整合**　[任務配置和時序](docs/phase6.md)　[實機驗證與指令](docs/experiments/驗證.md)　[進度](PROJECT_STATUS.md)

本機分支 phase-6-freertos 預設使用 dual。Phase 5 保留在 phase-5-hamming，版本為 8bcb3a5。本階段已通過主機端模擬與語法檢查，已確認 dual 雙板待機與兩包 A 收發，第二包修正一次後通過 CRC。使用者回報關閉修正後看到 crc=FAIL。使用者亦確認 Z 復原測試成功，接續比較 single 和 baseline。

## 研究動機與功能

保持封包、編碼與光路條件一致，觀察取樣及 LED 發光的間隔誤差是否隨排程方式改變。baseline 由 Arduino loop 輪詢，single 將應用任務固定在核心 1，dual 把計時任務與文字、解碼和輸出分配到不同核心。兩板各自使用本地時鐘，無額外同步線。

~~~mermaid
flowchart LR
    A[COM4 文字] --> B[XOR、CRC-8、Hamming]
    B --> X[Manchester 或 NRZ]
    X --> C[GPIO18 紅光 LED]
    C -->|單向光路| D[ST-1CL5]
    D --> E[GPIO34 ADC]
    E --> F[滑動平均與遲滯]
    F --> Y[取樣與解碼]
    Y --> G[同步、修正、CRC 驗證與還原]
    G --> H[COM3 顯示或記錄]
~~~

## 材料及接線

|數量與材料|接法|
|---|---|
|2 塊 ESP32 Dev、2 條 USB 資料線|TX 接 COM4、RX 接 COM3，兩板各自計時|
|紅色 LED、220 Ω 各一|GPIO18 經電阻接正極，負極接 TX GND|
|KODENSHI ST-1CL5 一顆|集極接 GPIO34，射極接 RX GND，基極懸空|
|上拉電阻一顆|GPIO34 與 3.3 V 之間，暫記 10 kΩ，須確認實際值|

![雙板接線示意](docs/report/circuit.png)

## 環境與安裝

Windows、VS Code、PlatformIO Core 6.2.0、Espressif32 7.1.3、Arduino-ESP32 2.0.17、esp32dev、115200 鮑。兩側原始 lib 目錄只有說明檔，沒有額外函式庫相依。新專案透過相對路徑引用 shared，請保留三個目錄的相對位置。

使用已安裝的 PlatformIO IDE 開啟 VLC.code-workspace，或在本儲存庫根目錄使用 PowerShell。沿用既有工具鏈，不執行全域升級。需要 MinGW g++ 才能跑主機測試。此工作目錄不含舊版的 .venv。Python 工具首次使用時以 Python 3.12 執行 python -m venv .venv 後安裝 requirements.txt。

~~~powershell
.\tests\run.ps1
.\.venv\Scripts\python.exe -m unittest discover -s tests
.\.venv\Scripts\python.exe tools/analyze_results.py
.\tools\build.ps1
~~~

build.ps1 測試兩端的 dual、single、baseline、nrz 共八個組合。PlatformIO 預設編譯 dual。遇到 WinError 623 時先依 [進度](PROJECT_STATUS.md) 檢查編譯器啟動狀態。

## TX 與 RX 操作

確認視窗標題為 Phase 6 FreeRTOS。依照[實機驗證單](docs/experiments/驗證.md)分別編譯與上傳，再打開 COM3 和 COM4。COM4 每行輸入 1 至 32 個可列印 ASCII 字元，按 Enter 組成一包。等待 TX_PACKET=DONE 才送下一行。COM3 通過檢查才會輸出 RX_PACKET=OK、序號、長度與文字。

## 通訊格式及演算法

每個位元組使用起始位 1、八個資料位（最高位先）與停止位 0，500 ms/位元。NRZ 以亮表示 1、暗表示 0。Manchester 每半位 250 ms，0 亮轉暗，1 暗轉亮。兩種模式沿用 20 點滑動平均、3900 與 4000 雙門檻。封包格式如下。

~~~text
55 55 | D3 91 | FLAGS | SEQ | LEN | CODED DATA | CODED CRC-8
~~~

在預設設定下傳 A 約 55 秒，123 約 75 秒。依序測試 A、!fix A、!raw A 和 Z，確認正常接收、修正一位、CRC 丟包與後續恢復。詳見[指令、時間與錯誤修正限制](docs/phase5.md)。XOR 僅作教學示範。

## 實驗結果與限制

組員提供的約 0.5 cm 量測中，LED OFF 為 4095，ON 平均約 3838.65，差約 256.35。一般室內及完全遮光均為 4095，手機手電筒約 139。切換測試保留首段 301 ms，統計其餘七段均為 2001 ms，相對 2000 ms 偏差 +0.05%。事件取樣無法推估高速 BER。

![原始切換事件](experiments/charts/phase2_1.png)

主機模擬以合成 ADC 和本地計時測試，獨立於上述實測。Phase 5 的[實機紀錄](docs/experiments/驗證.md)涵蓋個別傳輸，尚無足夠樣本估算整體錯誤率。後續規劃自適應門檻。單向鏈路無法自行回傳錯誤率。

## 檔案與版本

|目錄|用途|
|---|---|
|VLC_TX、VLC_RX|兩個獨立 PlatformIO 專案|
|shared/protocol|共用訊框、ADC 處理、同步、修正、CRC 驗證與還原|
|shared/runtime|硬體計時、FreeRTOS 任務通知、序列輸出與堆疊監測|
|shared/encoding|Manchester 編解碼、邊緣追蹤、XOR 與 Hamming|
|tests、tools|C++ 測試、序列記錄、離線分析及建置|
|experiments|原始 CSV、衍生摘要與圖表|
|docs|報告沿用 Phase 2-2 草稿。[實驗方法](docs/experiments/驗證.md)、[可編輯報告](docs/report/期末報告_階段草稿.docx)、[PDF 草稿](docs/report/期末報告_階段草稿.pdf)|
|demo|[影片位置與分鏡](demo/README.md)，待實拍|

原始碼來自同機 PlatformIO Projects 下的 VLX_TX 與 VLX_RX。需要回看時可執行 git worktree add --detach ../VLC-baseline phase-2-1-baseline，另開資料夾，不會覆蓋目前工作。
