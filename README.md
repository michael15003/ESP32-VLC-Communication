# 基於雙 ESP32 與 FreeRTOS 之自適應可見光通訊加密及錯誤修正系統

ESP32-Based Adaptive Visible Light Communication System with FreeRTOS, Encryption and Error Correction

**Phase 4　Manchester 與 NRZ**　[光學編碼與模擬](docs/phase4.md)　[協定與測試向量](docs/phase3.md)　[實機驗證](docs/experiments/驗證.md)　[目前進度](PROJECT_STATUS.md)

本機分支 phase-4-manchester 已通過主機測試。使用者回報 Manchester 實測成功，兩端均有對應韌體，尚待量化實測與 NRZ 對照。Phase 3 保留於 phase-3-packets。兩板須選擇相同模式，預設為 manchester。

## 研究動機與功能

亮暗切換能否進一步傳送任意文字，關鍵在於沒有共用時脈時如何選擇取樣點。本階段比較 NRZ 逐字元重新同步與 Manchester 逐位元追蹤中央邊緣的效果。兩者使用相同封包和 2 bit/s 邏輯位元速率。接收器不持有預期字串，不使用 Wi-Fi、藍牙、電腦或額外 GPIO 同步。

~~~mermaid
flowchart LR
    A[COM4 文字] --> B[逐行組包與 CRC-8]
    B --> X[Manchester 或 NRZ]
    X --> C[GPIO18 紅光 LED]
    C -->|單向光路| D[ST-1CL5]
    D --> E[GPIO34 ADC]
    E --> F[滑動平均與遲滯]
    F --> Y[取樣與解碼]
    Y --> G[同步與 CRC-8 驗證]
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

build.ps1 測試兩端的 manchester 與 nrz 共四個組合。PlatformIO 的預設 Build 僅編譯 manchester。遇到 WinError 623 時先依 [進度](PROJECT_STATUS.md) 檢查編譯器啟動狀態。

## TX 與 RX 操作

確認視窗標題為 Phase 4 光學編碼比較。依照[實機驗證單](docs/experiments/驗證.md)分別編譯與上傳，再打開 COM3 和 COM4。COM4 每行輸入 1 至 32 個可列印 ASCII 字元，按 Enter 組成一包。等待 TX_PACKET=DONE 才送下一行。COM3 通過檢查才會輸出 RX_PACKET=OK、序號、長度與文字。

## 通訊格式及演算法

每個位元組使用起始位 1、八個資料位（最高位先）與停止位 0，500 ms/位元。NRZ 以亮表示 1、暗表示 0。Manchester 每半位 250 ms，0 亮轉暗，1 暗轉亮。兩種模式沿用 20 點滑動平均、3900 與 4000 雙門檻。封包格式如下。

~~~text
55 55 | D3 91 | 01 | SEQ | LEN | PAYLOAD | CRC-8
~~~

接收器逐步檢查同步字、版本、長度、負載與 CRC。CRC-8 多項式 0x07，初始值 0x00，涵蓋版本至負載。每包額外 8 個位元組，傳送 A 約需 45 秒，123 約需 55 秒。詳見[完整欄位、狀態機與錯誤處理](docs/phase3.md)。

## 實驗結果與限制

組員提供的約 0.5 cm 量測中，LED OFF 為 4095，ON 平均約 3838.65，差約 256.35。一般室內及完全遮光均為 4095，手機手電筒約 139。切換測試保留首段 301 ms，統計其餘七段均為 2001 ms，相對 2000 ms 偏差 +0.05%。事件取樣無法推估高速 BER。

![原始切換事件](experiments/charts/phase2_1.png)

主機模擬以合成 ADC 和本地計時測試，獨立於上述實測。下一步用相同條件實測兩種編碼的封包接收與受干擾後的復原能力。後續規劃示範 XOR、Hamming (7,4)、FreeRTOS 任務配置與自適應門檻。單向鏈路無法自行回傳錯誤率。

## 檔案與版本

|目錄|用途|
|---|---|
|VLC_TX、VLC_RX|兩個獨立 PlatformIO 專案|
|shared/protocol|共用訊框、ADC 處理、同步與 CRC-8 驗證|
|shared/encoding|Manchester 編解碼、邊緣追蹤與模式選擇|
|tests、tools|C++ 測試、序列記錄、離線分析及建置|
|experiments|原始 CSV、衍生摘要與圖表|
|docs|報告沿用 Phase 2-2 草稿。[實驗方法](docs/experiments/驗證.md)、[可編輯報告](docs/report/期末報告_階段草稿.docx)、[PDF 草稿](docs/report/期末報告_階段草稿.pdf)|
|demo|[影片位置與分鏡](demo/README.md)，待實拍|

原始碼來自同機 PlatformIO Projects 下的 VLX_TX 與 VLX_RX。需要回看時可執行 git worktree add --detach ../VLC-baseline phase-2-1-baseline，另開資料夾，不會覆蓋目前工作。
