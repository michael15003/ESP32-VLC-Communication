# Phase 6　雙 ESP32 的 FreeRTOS 整合

先開啟本分支的 VLC.code-workspace，在[實機驗證單](experiments/驗證.md)依序上傳兩端並打開監控。韌體保留 Phase 5 的光學時序、[封包格式與注錯指令](phase5.md)。TX 在 GPIO18 控制紅色 LED，RX 只從 GPIO34 取得光學資料，兩板各自計時。PC 只負責輸入、顯示及離線記錄。

## 選擇實驗設定

|PlatformIO 環境|監控顯示|計時與分工|光學編碼|
|---|---|---|---|
|dual（預設）|DUAL|核心 1 執行 TxTask 或 SamplingTask，核心 0 負責輸入或解碼及 UARTTask|Manchester|
|single|SINGLE|所有專題任務固定在核心 1|Manchester|
|baseline|LOOP|在 Arduino loop 依 millis() 輪詢，沿用相同封包和編解碼函式|Manchester|
|nrz|DUAL|與 dual 同樣分工，改用 500 ms 時槽|NRZ|

單核心組僅限制應用任務的核心配置，ESP32 系統仍可使用另一核心。baseline 由 Arduino 原有的 loopTask 執行，沒有額外建立專題任務。比較排程時固定 Manchester。比較光學編碼時固定雙核心，僅切換 dual 與 nrz。

## 資料流

~~~mermaid
flowchart TB
    subgraph TX
        I[COM4 InputTask 讀行與組包] -->|深度 1 的訊框佇列| T[TxTask]
        TT[TX 硬體計時器] -->|ISR 任務通知| T
        T --> L[GPIO18 LED]
        I --> Q1[日誌佇列]
        T --> Q1
        Q1 --> U1[UARTTask]
    end
    L -->|單向可見光| P[光電晶體]
    subgraph RX
        P --> S[SamplingTask 讀取 GPIO34]
        TR[RX 硬體計時器] -->|ISR 任務通知| S
        S -->|深度 32 的取樣佇列| D[DecodeTask 濾波與同步]
        D --> F[Hamming、CRC、XOR 還原]
        F --> Q2[日誌佇列]
        Q2 --> U2[UARTTask 輸出到 COM3]
    end
~~~

|任務|優先序|配置堆疊|責任|
|---|---:|---:|---|
|TxTask 或 SamplingTask|4|4096 bytes|等待硬體計時通知，控制光源或取樣|
|InputTask 或 DecodeTask|2|6144 bytes|TX 每 5 ms 檢查文字輸入，RX 從佇列取資料並進行同步與解碼|
|UARTTask|1|4096 bytes|等待日誌佇列，逐行輸出|
|Arduino loopTask|框架預設|框架預設|每約 5 秒輸出一次 RTOS 狀態，baseline 另直接執行通訊|

將低頻的輸入和組包放在同一任務，避免重複複製文字。RX 的濾波、同步與封包解析由同一任務依序完成，毋須在任務間共享解碼狀態。兩端的 UARTTask 與 loopTask 使用各自的 Mutex 保護序列輸出，取樣與發光任務不等待此鎖。

## 時序與異常處理

- 使用本機 Arduino-ESP32 2.0.17 隨附的 ESP-IDF 4.4 計時器驅動。每板各用 Timer Group 0 的 Timer 0。APB 80 MHz 除以 80，計數單位為 1 µs。Manchester 每 250000 µs 喚醒 TX 一次，RX 每 5000 µs 喚醒一次。
- ISR 僅使用 vTaskNotifyGiveFromISR 通知目標任務，依喚醒結果讓驅動切換任務。ADC 讀取、編解碼、序列輸出都在任務內執行。
- 任一必要佇列、Mutex、任務或計時器建立失敗，會顯示 TX_INIT_FAIL 或 RX_INIT_FAIL，停止進入通訊流程。TX 開機預設關燈。
- 發送忙碌時輸入新行會丟棄整行。若 TX 漏掉時槽、等候通知逾時或偏離既定時刻超過四分之一時槽，會關閉 LED，回報 TX_PACKET=ABORT，並保留包間暗態。
- RX 對累積通知只取當下的一筆 ADC。解碼使用取樣板本地時間戳。若樣本佇列滿，丟棄新樣本並累加 qfull。下一個樣本序號中斷或相隔超過 40 ms 時，重設濾波、同步和未完成的封包並回報 RX_ERR=SAMPLE_GAP。已驗證的序號紀錄保留。
- 日誌佇列深度為 16。入列等待時間為零，日誌塞滿會記錄 logdrop。日誌遺失時不能只依畫面缺行判斷丟包。

## 讀取監控欄位

|欄位|意義|
|---|---|
|RTOS、side、mode|排程設定、板子角色與光學編碼|
|fast_core、worker_core|計時任務與工作任務指定的核心。baseline 僅有 loopTask|
|period_us、intervals|目標間隔與已列入統計的間隔數。TX 不計算跨封包的待機時間|
|maxerr_us|開機至今最大的絕對間隔誤差。TX 於輸出時槽、RX 於讀取 ADC 前，用本板 micros() 計算。這個數字不是平均值或標準差|
|missed|通知等待逾時次數加上合併通知中多出的次數，無法涵蓋所有硬體遺漏|
|qfull、logdrop|資料佇列滿次數、無法保留的日誌數|
|fast_hwm、worker_hwm、uart_hwm|各任務歷來最少剩餘堆疊，以本版 ESP-IDF 的 byte 為單位。越小代表剩餘空間越少|

baseline 的 fast_hwm 對應 Arduino loopTask，未建立的工作和輸出任務顯示 0 作為占位，CSV 解析後留空。計時通知和佇列欄位在 baseline 也不適用。兩板的 t 各自從開機計數，不可相減來推論光路延遲。

## 比較方法與範圍

先固定光路、距離、光照及資料內容，依序測 dual、single、baseline。每組兩端都要上傳相同環境，重啟後給相同準備時間、發相同包數並保留相同觀察時間。正常傳送與刻意注錯分開統計。比較相同板別的 maxerr_us、intervals、接收結果和堆疊餘裕。不同時長下的累計最大值不宜直接排名。

目前已完成主機端的邏輯比較。四個環境都能在合成 ADC 及 1% 模擬時基差下恢復相同文字。三個計時器環境另測試啟動失敗、漏通知、佇列滿與復原。測試替身依固定順序執行任務步驟，不執行 ESP32 核心排程，不提供實體堆疊、CPU 負載、速度提升或實機錯誤率結論。

## 三種排程接收 A 的實測結果

三種模式各有一次接收 A 且 CRC 通過、無須修正的實機紀錄。以下各選一包普通 A，均用 Manchester、FEC 與 XOR，接收端目標取樣間隔為 5 ms。取各段成功後的第一筆完整 RX 狀態，詳見[比較資料 CSV](../experiments/processed_data/phase6_rx_a_comparison.csv)。

|RX 模式及資料來源|序號與順序|開機後經過時間（秒）|累計間隔數|累計最大絕對間隔誤差（µs）|
|---|---|---:|---:|---:|
|[雙核心](../experiments/processed_data/phase6_dual_a_01_COM3.csv)|0，FIRST|831.856|166,362|12|
|[單核心](../experiments/processed_data/phase6_single_7bc3c08e_COM3.csv)|3，GAP|1413.144|282,619|11|
|[傳統迴圈](../experiments/processed_data/phase6_baseline_1809c0d9_COM3.csv)|0，FIRST|80.000|15,959|10,751|

傳統迴圈在開機後第 20 秒的報告就已有 10,751 µs 的最大誤差。本次封包第一個判定位元出現在第 24.665 秒，收包後最大值未再增加。因此無法將這次最大誤差歸因於傳送 A。單核心另有[前導碼解碼失敗的紀錄](../experiments/processed_data/phase6_single_dfaea9a2_COM3.csv)，成功案例不能代表成功率。

### 傳輸期間的取樣間隔

取第一個判定位元之後到最後一個判定位元之前的首末兩筆 RX 排程報告，用經過的毫秒數乘以 1000，再除以累計間隔數的差值。這是以狀態報告時間估算的平均間隔，無法還原每次取樣的誤差。

|模式|RX 報告時間範圍（ms）|新增間隔數|估計平均間隔（µs）|
|---|---:|---:|---:|
|單核心|1,358,022 至 1,408,133|10,022|5,000.1|
|傳統迴圈|25,000 至 75,000|9,980|5,010.0|

雙核心截圖缺少傳輸期間的成對狀態，相關欄位留空。三組開機時間不同，距離和光照未記錄。若要比較排程穩定度，需固定光路與測試時間，重複傳送等量封包並保留兩端紀錄。
