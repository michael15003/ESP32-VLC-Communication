# 基於雙 ESP32 與 FreeRTOS 之自適應可見光通訊加密及錯誤修正系統

ESP32-Based Adaptive Visible Light Communication System with FreeRTOS, Encryption and Error Correction

**Phase 7　自適應訊號處理**　[Phase 7 上傳、測試與模擬](docs/phase7.md)　[進度](PROJECT_STATUS.md)　[Phase 6 排程實測](docs/phase6.md)

分支 phase-7-adaptive 從 Phase 6 的 08c9274 建立。預設為雙核心 Manchester，沿用原始 GPIO、封包、CRC 與錯誤修正。Phase 7 雙核心實測已完成自動校準、弱光後恢復接收 A 與連續序號的 123 收發。詳見[驗證紀錄](docs/phase7.md)與[首次校準圖](experiments/charts/phase7_dual_87137025.png)。

[距離與環境光實驗操作單](docs/experiments/距離與環境光.md)　沿用 Phase 7 dual 韌體，每次手動輸入一個 A，記錄兩端及每組成功率。

## 研究動機與功能

傳輸距離、角度與背景光會改變亮暗 ADC。接收端先從最近的訊號估計亮暗，再用實際收到的兩個 0x55 校準遲滯門檻。兩板獨立計時，PC 只輸入、顯示、保存與離線分析。

~~~mermaid
flowchart LR
    A[COM4 文字] --> B[XOR、CRC-8、Hamming]
    B --> X[Manchester 或 NRZ]
    X --> C[GPIO18 紅光 LED]
    C -->|單向光路| D[ST-1CL5]
    D --> E[GPIO34 ADC]
    E --> F[過取樣、滑動平均、前導碼校準與投票]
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

build.ps1 測試兩端的 dual、single、baseline、nrz 及 RX fixed 共九個組合。PlatformIO 預設編譯 dual。遇到 WinError 623 時先依 [進度](PROJECT_STATUS.md) 檢查編譯器啟動狀態。

## TX 與 RX 操作

確認視窗標題為 Phase 7 自適應訊號處理。依照[Phase 7 實機驗證單](docs/phase7.md)分別編譯與上傳，再打開 COM3 和 COM4。COM4 每行輸入 1 至 32 個可列印 ASCII 字元，按 Enter 組成一包。等待 TX_PACKET=DONE 才送下一行。COM3 通過檢查才會輸出 RX_PACKET=OK、序號、長度與文字。

## 通訊格式及演算法

每個位元組使用起始位 1、八個資料位（最高位先）與停止位 0，500 ms/位元。NRZ 以亮表示 1、暗表示 0。Manchester 每半位 250 ms，0 亮轉暗，1 暗轉亮。Manchester 預設使用自適應門檻。NRZ 和 RX fixed 保留 3900、4000 雙門檻。封包格式如下。

~~~text
55 55 | D3 91 | FLAGS | SEQ | LEN | CODED DATA | CODED CRC-8
~~~

在預設設定下傳 A 約 55 秒，123 約 75 秒。依序測試 A、!fix A、!raw A 和 Z，確認正常接收、修正一位、CRC 丟包與後續恢復。詳見[指令、時間與錯誤修正限制](docs/phase5.md)。XOR 僅作教學示範。

## 實驗結果與限制

組員提供的約 0.5 cm 量測中，LED OFF 為 4095，ON 平均約 3838.65，差約 256.35。一般室內及完全遮光均為 4095，手機手電筒約 139。切換測試保留首段 301 ms，統計其餘七段均為 2001 ms，相對 2000 ms 偏差 +0.05%。事件取樣無法推估高速 BER。

![原始切換事件](experiments/charts/phase2_1.png)

主機模擬以合成 ADC 和本地計時測試，獨立於上述實測。Phase 5 的[實機紀錄](docs/experiments/驗證.md)涵蓋個別傳輸，尚無足夠樣本估算整體錯誤率。Phase 7 的合成試驗結果與限制見[自適應訊號處理](docs/phase7.md)。單向鏈路無法自行回傳錯誤率。

## 檔案與版本

|目錄|用途|
|---|---|
|VLC_TX、VLC_RX|兩個獨立 PlatformIO 專案|
|shared/protocol|共用訊框、ADC 處理、同步、修正、CRC 驗證與還原|
|shared/signal|前導碼校準、門檻追蹤與投票|
|shared/runtime|硬體計時、FreeRTOS 任務通知、序列輸出與堆疊監測|
|shared/encoding|Manchester 編解碼、邊緣追蹤、XOR 與 Hamming|
|tests、tools|C++ 測試、序列記錄、離線分析及建置|
|experiments|原始 CSV、衍生摘要與圖表|
|docs|報告沿用 Phase 2-2 草稿。[實驗方法](docs/experiments/驗證.md)、[可編輯報告](docs/report/期末報告_階段草稿.docx)、[PDF 草稿](docs/report/期末報告_階段草稿.pdf)|
|demo|[影片位置與分鏡](demo/README.md)，待實拍|

原始碼來自同機 PlatformIO Projects 下的 VLX_TX 與 VLX_RX。需要回看時可執行 git worktree add --detach ../VLC-baseline phase-2-1-baseline，另開資料夾，不會覆蓋目前工作。
