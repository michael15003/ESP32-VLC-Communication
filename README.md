# 基於雙 ESP32 與 FreeRTOS 之自適應可見光通訊加密及錯誤修正系統

**第五組期末專題**　[下載實機 Demo（MP4，4 分 46 秒）](https://github.com/michael15003/ESP32-VLC-Communication/releases/download/phase-7-demo/ESP32-VLC-Demo.mp4) · [影片發布頁](https://github.com/michael15003/ESP32-VLC-Communication/releases/tag/phase-7-demo) · [正式 PDF 報告（15 頁）](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/report/%E7%AC%AC%E4%BA%94%E7%B5%84_%E5%9F%BA%E6%96%BC%E9%9B%99%20ESP32%20%E8%88%87%20FreeRTOS%20%E4%B9%8B%E8%87%AA%E9%81%A9%E6%87%89%E5%8F%AF%E8%A6%8B%E5%85%89%E9%80%9A%E8%A8%8A%E5%8A%A0%E5%AF%86%E5%8F%8A%E9%8C%AF%E8%AA%A4%E4%BF%AE%E6%AD%A3%E7%B3%BB%E7%B5%B1.pdf) · [Word 報告](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/report/%E6%9C%9F%E6%9C%AB%E5%B0%88%E9%A1%8C%E5%A0%B1%E5%91%8A.docx)

兩塊 ESP32 之間只靠紅色 LED 和光電晶體傳送文字。發射端把一行 ASCII 文字轉成亮暗變化，接收端從收到的前導碼估計亮暗門檻，修正可復原的錯位，通過 CRC-8 檢查才顯示文字。兩板獨立計時，電腦只負責輸入、顯示和記錄。

[實拍索引與重現方法](demo/README.md) · [雙板測試與校準](docs/phase7.md) · [FreeRTOS 排程比較](docs/phase6.md) · [實驗紀錄](docs/experiments/%E8%B7%9D%E9%9B%A2%E8%88%87%E7%92%B0%E5%A2%83%E5%85%89.md)

## 實機演示

影片保留四次傳送的實際速度，沒有音軌。每段結尾放大終端機畫面，方便核對左側 TX 與右側 RX 的結果。

|片段起點|測試|接收端觀察|
|---|---|---|
|00:00|正常傳送 A|序號 2，CRC 通過，修正 0 位，還原 A。片尾另有 FreeRTOS 雙核心狀態。|
|01:11|注入一位錯誤，啟用 Hamming|序號 4，修正 1 位，CRC 通過，還原 A。|
|02:15|注入一位錯誤，關閉修正|CRC 失敗，接收端丟棄該包，不顯示錯誤文字。|
|03:12|傳送 123|序號 6，長度 3，CRC 通過，還原 123。GAP 表示先前有序號缺口。|

各段取自不同次實拍，序號不連續。刻意翻轉位元的測試和距離實驗分開統計。

## 距離與遮光實測

|間距|1.0 cm|1.5 cm|2.0 cm|2.2 cm|2.5 cm|合計|
|---|---:|---:|---:|---:|---:|---:|
|有遮光罩|3/3|3/3|2/3|1/3|0/3|9/15（60.0%）|
|無遮光罩|2/3|0/3|0/3|0/3|0/3|2/15（13.3%）|

每格為成功次數除以測試次數，資料來自實驗者逐組回報。差異最大的是 1.5 cm，有罩三次全數成功，無罩三次皆失敗。每組僅三次，未控制照度和角度，2.2 cm 僅代表這一輪有罩時最遠的成功測點。

![有罩和無罩的成功次數](experiments/charts/phase7_distance_confirmed.png)

[已確認的分組數據](experiments/processed_data/phase7_distance_confirmed.csv) · [實驗條件與判讀](docs/experiments/%E8%B7%9D%E9%9B%A2%E8%88%87%E7%92%B0%E5%A2%83%E5%85%89.md)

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

使用已安裝的 PlatformIO IDE 開啟 VLC.code-workspace，或在本儲存庫根目錄使用 PowerShell。沿用既有工具鏈，不執行全域升級。需要 MinGW g++ 才能跑主機測試。執行以下步驟建立 Python 3.12 虛擬環境、安裝依賴及執行測試。

~~~powershell
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\tests\run.ps1
.\.venv\Scripts\python.exe -m unittest discover -s tests
.\.venv\Scripts\python.exe tools/analyze_results.py
.\tools\build.ps1
~~~

build.ps1 測試兩端的 dual、single、baseline、nrz 及 RX fixed 共九個組合。PlatformIO 預設編譯 dual。遇到 WinError 623 時先依 [進度](PROJECT_STATUS.md) 檢查編譯器啟動狀態。

## TX 與 RX 操作

請在 phase-7-adaptive 分支的專案根目錄操作。確認實際埠號，先關閉已占用序列埠的程式。兩塊板都選 dual 環境。

~~~powershell
$pio = "$HOME\.platformio\penv\Scripts\pio.exe"
& $pio run -d VLC_TX -e dual -t upload --upload-port COM4
& $pio run -d VLC_RX -e dual -t upload --upload-port COM3
~~~

右側終端機先開 RX 記錄器，左側終端機再開 TX。以下兩行請分開執行。

~~~powershell
& ".\.venv\Scripts\python.exe" tools/serial_logger.py COM3 --events-only
& "$HOME\.platformio\penv\Scripts\pio.exe" device monitor -p COM4 -b 115200 --echo --filter send_on_enter --eol CRLF
~~~

COM4 每行輸入 1 至 32 個可列印 ASCII 字元，按 Enter 組成一包。看到 TX_PACKET=DONE 後再等至少 3 秒才送下一行。COM3 通過檢查才會輸出 RX_PACKET=OK、序號、長度與文字。

## 通訊格式及演算法

每個位元組使用起始位 1、八個資料位（最高位先）與停止位 0，500 ms/位元。NRZ 以亮表示 1、暗表示 0。Manchester 每半位 250 ms，0 亮轉暗，1 暗轉亮。Manchester 預設使用自適應門檻。NRZ 和 RX fixed 保留 3900、4000 雙門檻。封包格式如下。

~~~text
55 55 | D3 91 | FLAGS | SEQ | LEN | CODED DATA | CODED CRC-8
~~~

在預設設定下傳 A 約 55 秒，123 約 75 秒。依序測試 A、!fix A、!raw A 和 Z，確認正常接收、修正一位、CRC 丟包與後續恢復。詳見[指令、時間與錯誤修正限制](docs/phase5.md)。固定 XOR 遮罩只示範可逆運算，不提供保密性。Hamming (7,4) 可修正每個碼字內的一個錯位，無法保證修正多位錯誤。

## 實驗結果與限制

組員提供的約 0.5 cm 量測中，LED OFF 為 4095，ON 平均約 3838.65，差約 256.35。一般室內及完全遮光均為 4095，手機手電筒約 139。切換測試保留首段 301 ms，統計其餘七段均為 2001 ms，相對 2000 ms 偏差 +0.05%。事件取樣無法推估高速 BER。

![原始切換事件](experiments/charts/phase2_1.png)

主機模擬以合成 ADC 和本地計時測試，獨立於上述實測。Phase 5 的[實機紀錄](docs/experiments/驗證.md)涵蓋個別傳輸，尚無足夠樣本估算整體錯誤率。Phase 7 的合成試驗結果與限制見[自適應訊號處理](docs/phase7.md)。單向鏈路無法自行回傳錯誤率。

### 接收流程與改善方向

~~~mermaid
flowchart TD
    S[搜尋前導碼] --> T{亮暗差足夠且連續收到兩個 0x55？}
    T -->|否| S
    T -->|是| L[校準雙門檻]
    L --> F{同步字與欄位有效？}
    F -->|否或逾時| S
    F -->|是| H[依設定解碼並修正]
    H --> C{CRC 通過？}
    C -->|否| S
    C -->|是| O[依設定解除 XOR 並交付文字]
    O --> S
~~~

建議先以治具固定高度及角度，記錄環境照度、實際上拉電阻與每次發送的雙埠 CSV。在 1.5 至 2.2 cm 分組增加重複次數，再於相同取樣設定下比較固定和自適應門檻。高速、長距離與保密通訊均超出本次驗證範圍。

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
|docs|[實驗方法](docs/experiments/驗證.md)、[期末 Word](docs/report/期末專題報告.docx)、[期末 PDF](docs/report/%E7%AC%AC%E4%BA%94%E7%B5%84_%E5%9F%BA%E6%96%BC%E9%9B%99%20ESP32%20%E8%88%87%20FreeRTOS%20%E4%B9%8B%E8%87%AA%E9%81%A9%E6%87%89%E5%8F%AF%E8%A6%8B%E5%85%89%E9%80%9A%E8%A8%8A%E5%8A%A0%E5%AF%86%E5%8F%8A%E9%8C%AF%E8%AA%A4%E4%BF%AE%E6%AD%A3%E7%B3%BB%E7%B5%B1.pdf)，早期階段草稿另存|
|demo|[影片索引、結果與重現方法](demo/README.md)|

原始碼來自同機 PlatformIO Projects 下的 VLX_TX 與 VLX_RX。需要回看時可執行 git worktree add --detach ../VLC-baseline phase-2-1-baseline，另開資料夾，不會覆蓋目前工作。
