# 基於雙 ESP32 與 FreeRTOS 之自適應可見光通訊加密及錯誤修正系統

**第五組期末專題**　[下載實機 Demo（MP4，4 分 46 秒）](https://github.com/michael15003/ESP32-VLC-Communication/releases/download/phase-7-demo/ESP32-VLC-Demo.mp4) · [影片發布頁](https://github.com/michael15003/ESP32-VLC-Communication/releases/tag/phase-7-demo) · [正式 PDF 報告（15 頁）](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/report/%E7%AC%AC%E4%BA%94%E7%B5%84_%E5%9F%BA%E6%96%BC%E9%9B%99%20ESP32%20%E8%88%87%20FreeRTOS%20%E4%B9%8B%E8%87%AA%E9%81%A9%E6%87%89%E5%8F%AF%E8%A6%8B%E5%85%89%E9%80%9A%E8%A8%8A%E5%8A%A0%E5%AF%86%E5%8F%8A%E9%8C%AF%E8%AA%A4%E4%BF%AE%E6%AD%A3%E7%B3%BB%E7%B5%B1.pdf) · [Word 報告](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/report/%E6%9C%9F%E6%9C%AB%E5%B0%88%E9%A1%8C%E5%A0%B1%E5%91%8A.docx)

兩塊 ESP32 之間只靠紅色 LED 和光電晶體傳送文字。發射端把一行 ASCII 文字轉成亮暗變化，接收端從收到的前導碼估計亮暗門檻，修正可復原的錯位，通過 CRC-8 檢查才顯示文字。兩板獨立計時，電腦只負責輸入、顯示和記錄。

## 從哪裡開始

**[開啟期末版程式與操作說明](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-7-adaptive)**。期末版在 phase-7-adaptive 分支。此頁所在的 main 保留 Phase 2-2 ASCII 基準，下載或編譯期末版請選擇下列分支。

~~~powershell
git clone --branch phase-7-adaptive --single-branch https://github.com/michael15003/ESP32-VLC-Communication.git
cd ESP32-VLC-Communication
~~~

使用 VS Code 和 PlatformIO 開啟 VLC.code-workspace。先看[硬體接線與編譯步驟](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-7-adaptive#材料及接線)，再依[雙板實測說明](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/phase7.md)設定兩個序列埠。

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

[距離實驗紀錄](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/experiments/%E8%B7%9D%E9%9B%A2%E8%88%87%E7%92%B0%E5%A2%83%E5%85%89.md) · [FreeRTOS 排程比較](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/phase6.md) · [通訊協定與錯誤修正](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/phase5.md)

## 開發歷程

|版本|主要功能|
|---|---|
|[Phase 2-2](#phase-2-2)|單字元 ASCII 光學傳輸與基本濾波|
|[Phase 3](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-3-packets)|封包同步、序號、CRC-8|
|[Phase 4](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-4-manchester)|Manchester 編碼與位元時序追蹤|
|[Phase 5](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-5-hamming)|Hamming 單一錯位修正與受控注錯|
|[Phase 6](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-6-freertos)|FreeRTOS 雙核心任務與排程比較|
|[Phase 7](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-7-adaptive)|自適應門檻、弱光後恢復與遮光實測|

## Phase 2-2

<details>
<summary>展開 main 分支的早期 ASCII 基準說明</summary>

### 研究動機與功能

亮暗切換能否進一步傳送任意文字，關鍵在於沒有共用時脈時如何選擇取樣點。本階段以慢速 NRZ 和逐字元重新同步建立基準，記錄亮暗判決、取樣序號與失敗原因。接收器不持有預期字串，不使用 Wi-Fi、藍牙、電腦或額外 GPIO 同步。

~~~mermaid
flowchart LR
    A[COM4 文字] --> B[TX 輸入佇列]
    B --> C[GPIO18 紅光 LED]
    C -->|單向光路| D[ST-1CL5]
    D --> E[GPIO34 ADC]
    E --> F[滑動平均與遲滯]
    F --> G[接收狀態機]
    G --> H[COM3 顯示或記錄]
~~~

### 材料及接線

|數量與材料|接法|
|---|---|
|2 塊 ESP32 Dev、2 條 USB 資料線|TX 接 COM4、RX 接 COM3，兩板各自計時|
|紅色 LED、220 Ω 各一|GPIO18 經電阻接正極，負極接 TX GND|
|KODENSHI ST-1CL5 一顆|集極接 GPIO34，射極接 RX GND，基極懸空|
|上拉電阻一顆|GPIO34 與 3.3 V 之間，暫記 10 kΩ，須確認實際值|

![雙板接線示意](docs/report/circuit.png)

### 環境與安裝

Windows、VS Code、PlatformIO Core 6.2.0、Espressif32 7.1.3、Arduino-ESP32 2.0.17、esp32dev、115200 鮑。兩側原始 lib 目錄只有說明檔，沒有額外函式庫相依。新專案透過相對路徑引用 shared，請保留三個目錄的相對位置。

使用已安裝的 PlatformIO IDE 開啟 VLC.code-workspace，或在本儲存庫根目錄使用 PowerShell。沿用既有工具鏈，不執行全域升級。需要 MinGW g++ 才能跑主機測試。Python 工具可使用本機專案 .venv，重建時以 Python 3.12 執行 python -m venv .venv 後安裝 requirements.txt。

~~~powershell
.\tests\run.ps1
.\.venv\Scripts\python.exe -m unittest discover -s tests
.\.venv\Scripts\python.exe tools/analyze_results.py
.\tools\build.ps1
~~~

build.ps1 會分別執行 pio run -d VLC_TX 和 pio run -d VLC_RX，兩端皆須 SUCCESS。若目前終端機無法執行腳本，可直接在 PlatformIO 各按一次 Build。遇到 WinError 623 時先依 [進度](PROJECT_STATUS.md) 檢查編譯器啟動狀態。

### TX 與 RX 操作

確認兩個 COM 埠實際接線與編譯結果後，依 [驗證單](docs/experiments/驗證.md) 上傳。COM3 開啟 RX 監看，確認熄燈為 0，再從 COM4 輸入 A 後按 Enter。約 5 秒後預期收到 0x41。稍停後輸入 HELLO ESP32 並按 Enter，預留約 55 秒。最後用接收端無從預知的字串盲測。

- VLC_TX 的 PlatformIO Monitor 會顯示輸入文字，按 Enter 才送出整行。重開 COM4 監控即可套用設定，無須重新燒錄。輸入 123 後按 Enter，三個字元依序傳輸約 15 秒。其他終端機若未設定整行傳送，仍會逐鍵送出。
- TX 開機先熄燈 1 秒，不自動送預設答案。一般 Serial 輸入限制為 7 位元 ASCII，CR 與 LF 視為終端換行而略過。若需傳送 CR、LF，可在 TX 的 build_flags 末尾加上 -DVLC_RAW_ASCII 後重新建置，這時終端機自動附加的換行也會送出。佇列可等候 128 筆，超量或非 ASCII 以 DROP 回報。
- RX 以十六進位顯示每筆結果。可列印文字累積到 64 字元，控制碼顯示為句點。相鄰成功事件超過 6.5 秒、顯示區滿或格式錯誤時重新累積。這只是顯示分段，沒有透過輸入端傳遞文字邊界。
- 一個 COM 埠同時只能有一個讀取端。串列記錄程式不寫入板子。原始資料皆供事後分析。

### 通訊格式及演算法

本版的單位是字元訊框，尚未加入封包層。LED 亮為 1、暗為 0，每位元 500 ms。標稱 2 bit/s，每字元共 5 秒。

|順序|位元數|內容|相對判定起點的取樣時間|
|---|---:|---|---|
|待機|不定|0，需曾連續判暗至少 100 ms|等候轉亮|
|起始|1|1|250 ms|
|資料|8|D7 至 D0，MSB first|750 至 4250 ms，每 500 ms 一次|
|停止|1|0，可緊接下一個字元|4750 ms|

![大寫 A 的波形與取樣點](docs/report/frame.png)

每 5 ms 讀一次 ADC。20 筆滑動平均低於 3900 判為亮，高於 4000 判為暗，含邊界的中間區間維持前態。亮暗判決共用同一濾波器。中央取樣是相對濾波後起始邊緣的排程，物理響應及濾波延遲待量測。

~~~mermaid
stateDiagram-v2
    [*] --> 等待暗態
    等待暗態 --> 起始確認: 暗態足夠後轉亮
    起始確認 --> 讀取資料: 中央為亮
    讀取資料 --> 檢查停止: 收滿八位元
    檢查停止 --> 輸出字元: 暗
    輸出字元 --> 等待暗態
    起始確認 --> 捨棄: 假起始或逾時
    讀取資料 --> 捨棄: 逾時
    檢查停止 --> 捨棄: 亮或逾時
    捨棄 --> 等待暗態
~~~

超過預定時間 125 ms 即逾時。RX_OK 只表示格式通過。錯誤光位元仍可能產生合法字元，持續暗態也可能讓整個字元消失。

### 實驗結果與限制

組員提供的約 0.5 cm 量測中，LED OFF 為 4095，ON 平均約 3838.65，差約 256.35。一般室內及完全遮光均為 4095，手機手電筒約 139。切換測試保留首段 301 ms，統計其餘七段均為 2001 ms，相對 2000 ms 偏差 +0.05%。事件取樣無法推估高速 BER。

![原始切換事件](experiments/charts/phase2_1.png)

主機模擬以合成 ADC 和本地計時測試，獨立於上述實測。下一步先做 ASCII 實機盲測，再依序加入前導碼、同步字、版本、序號、長度、負載與 CRC-8。之後比較 Manchester、示範 XOR、Hamming (7,4)、FreeRTOS 任務配置與自適應門檻。單向鏈路無法自行回傳錯誤率。

### 檔案與版本

|目錄|用途|
|---|---|
|VLC_TX、VLC_RX|兩個獨立 PlatformIO 專案|
|shared/protocol|共用訊框、ADC 處理與接收狀態機|
|tests、tools|C++ 測試、序列記錄、離線分析及建置|
|experiments|原始 CSV、衍生摘要與圖表|
|docs|[實驗方法](docs/experiments/驗證.md)、[可編輯報告](docs/report/期末報告_階段草稿.docx)、[PDF 草稿](docs/report/期末報告_階段草稿.pdf)|
|demo|[影片位置與分鏡](demo/README.md)，僅供回顧早期規劃|

原始碼來自同機 PlatformIO Projects 下的 VLX_TX 與 VLX_RX。需要回看時可執行 git worktree add --detach ../VLC-baseline phase-2-1-baseline，另開資料夾，不會覆蓋目前工作。

</details>
