# Phase 7 自適應訊號處理

第一輪只驗證雙核心 Manchester 收發 A。請先保持 Phase 6 成功時的距離和角度，記下實際距離及光照。兩板各用自己的時鐘，接收端只根據 GPIO34 的光訊號估計門檻。

## VS Code 上傳與測試

開啟本目錄上層的 VLC.code-workspace。使用 PowerShell，先在原有兩個終端機各按 Ctrl+C，釋放序列埠。以下沿用 TX COM4 和 RX COM3。如有重新插拔，先用裝置管理員確認埠號。

1. 在任一終端機設定專案位置，依序執行兩個上傳命令。每行均應顯示 SUCCESS。若一端失敗，保留第一段錯誤並先暫停測試。

~~~powershell
$project = "$HOME\Documents\Codex\2026-12-22\new-chat\outputs\ESP32-VLC-Phase7"
& "$HOME\.platformio\penv\Scripts\pio.exe" run -d "$project\VLC_TX" -e dual -t upload --upload-port COM4
& "$HOME\.platformio\penv\Scripts\pio.exe" run -d "$project\VLC_RX" -e dual -t upload --upload-port COM3
~~~

2. 在右側終端機啟動 RX 記錄器，等待顯示 CSV 位置。記錄器會即時保存所有行，終端機顯示校準、封包及錯誤。待機時可能沒有輸出。

~~~powershell
& "$HOME\.platformio\penv\Scripts\python.exe" "$HOME\Documents\Codex\2026-12-22\new-chat\outputs\ESP32-VLC-Phase7\tools\serial_logger.py" COM3 --events-only
~~~

若需要一般 PlatformIO Serial Monitor，關閉 RX 記錄器後在右側改用下列命令。兩者只能擇一。一般監控可看到 RTOS、ADC 與門檻，沒有自動 CSV。

~~~powershell
& "$HOME\.platformio\penv\Scripts\pio.exe" device monitor -p COM3 -b 115200
~~~

3. 在左側終端機開啟 TX。輸入 A，按 Enter 一次。避免移動光路或中途重啟任何一端。

~~~powershell
& "$HOME\.platformio\penv\Scripts\pio.exe" device monitor -p COM4 -b 115200 --echo --filter send_on_enter --eol CRLF
~~~

|自 TX 開始的大約時間|預期觀察|
|---|---|
|0 秒|TX_PACKET=START，len=1，bytes=11|
|10 秒|RX_CAL=LOCK，包含 on、off、span 和 th。這只確認前導碼校準|
|55 秒|TX_PACKET=DONE。RX 應有 RX_PACKET=OK、len=1、crc=PASS、text=A。普通 A 預期 corrected=0|

首包成功後再等 3 秒。若要測試重新校準，只在兩包之間改變一項條件，例如稍微增加距離並記錄數值，再傳一次 A。比較兩次 LOCK 的 span 與 th。距離與對比未必呈線性關係。需要固定門檻對照時，保留 TX dual，關掉右側監控，把 RX 上傳命令的 -e dual 改成 -e fixed。該組不會出現 LOCK。測試結束後將 RX 恢復 dual。

## 判讀異常

- RX_CAL=WEAK 代表有細小變化持續約 150 ms，或前導碼估計的對比不足。先固定光路、縮短距離並避免直射外光。這行本身不計一次封包失敗。
- 若 TX 已結束且 RX 沒有事件，查看 CSV 的 avg、min、max 和 light。若亮暗皆停在 4095 或 0，感測器沒有提供可區分的數值。單獨暗態 4095 可以正常運作。沒有訊號時，單向接收端無法知道 TX 是否已經開始。
- 只有 LOCK 而沒有 OK 時，查看 RX_ERR、RX_PACKET、missed、qfull、logdrop。CRC 未通過的封包不交付文字。TX 和 RX 的時間皆由各自開機起算。
- 自動命名的 CSV 在 experiments/raw_data/local。可用具備 requirements.txt 套件的 Python 執行 tools/analyze_results.py 加上 CSV 路徑，查看平均值及實際門檻區域。記錄器只保存板子輸出的事件及摘要，無法重建所有 ADC 轉換。

## 演算法與設計取捨

|處理步驟|預設值與作用|
|---|---|
|過取樣|每 5 ms 連讀 4 次並四捨五入取平均。raw 保留第一讀，min、max 取本窗各組平均的極值。連讀雜訊可能相關，不能直接推論額外有效位數。|
|滑動平均及累加|20 組、約 100 ms。用累加值減舊加新，等價於每次重算 20 點平均。濾波會增加反應時間。|
|搜尋|每 25 ms 保留一個平均值，最近 32 個加當前點估計亮暗。對比不足 96 ADC 計數先當暗態。此值是可驗證的起始設定，尚未由多距離實測最佳化。|
|前導碼校準|解析器確認兩個連續 0x55。每字元包含起始位與停止位，取各位元後半中心的滑動平均。兩個字元共 10 個亮樣本、10 個暗樣本，各自平均成 on 與 off。|
|遲滯|span = off − on。低門檻取 on 加 40% 的 span，高門檻取 off 減 40% 的 span，增減量取整數。低於低門檻判亮，高於高門檻判暗，中間保持上次狀態。|
|多數決|最近 5 次遲滯輸出至少 3 次為亮才輸出亮，避免一兩次短脈衝翻轉穩定狀態。連續變化需多等 2 個間隔，約 10 ms。|
|包內追蹤|解碼中心與對應基準的差距不超過 span 的三分之一時，往新值移動約八分之一。更新後須保有最小對比。光路突變仍可能中斷當包。收包完成或失去同步後重新搜尋。|

兩個 0x55 只用於估計光強，仍需通過同步字、封包格式與 CRC 驗證。傳送速度與 Phase 6 相同，無額外前導時間。NRZ 對照沿用固定門檻。

## 第一次雙核心實測

使用者提供的 87137025 截圖和同一輪 [COM3 接收紀錄](../experiments/processed_data/phase7_dual_87137025_COM3.csv) 顯示，RX 接收序號 0、長度 1 的 A，FIRST、CRC 通過、FEC 與 XOR 開啟、修正 0 位元。原圖保存於本機 experiments/raw_data/local/phase7-dual-87137025。取 COM3_20261229T102516_051998Z.csv 第 22 至 146 筆資料（不含標題），涵蓋第一個有效位元前和封包完成後的排程報告。

|RX 時間（ms）|事件|結果|
|---:|---|---|
|391120|首個有效位元|開始核對前導碼|
|400645|完成校準|亮 3821、暗 4095、對比 274，門檻 3930／3986|
|445645|最後一個位元及封包通過|末筆門檻 3939／3991，text=A|

依韌體相同的兩次四捨五入規則，以前 20 個位元的中心平均值重新計算 10 亮、10 暗，結果符合 LOCK。其餘 90 個有效位元的低門檻介於 3926 至 3939，高門檻介於 3983 至 3991。110 個判定位元包含 11 組完整的起始及停止位，資料依序為 55 55 D3 91 27 00 01 4B 66 7F 07（十六進位）。

![光強與門檻追蹤](../experiments/charts/phase7_dual_87137025.png)

[COM4 發送紀錄](../experiments/processed_data/phase7_dual_87137025_COM4.csv) 只轉錄畫面內兩筆完整狀態。兩端皆為 DUAL、Manchester。TX 的累計最大間隔誤差為 10 µs，RX 的 12 筆報告為 8 µs，兩端 missed、qfull、logdrop 均為 0。截圖未顯示 TX 起訖、距離與環境光。兩端時間各自起算，無法由這些資料估計端對端延遲或多距離成功率。下一輪先量目前距離，再僅調整距離並重送 A。

## 雙核心弱光重測

截圖 42bac4cd 與 72e8bccb 存在本機 experiments/raw_data/local/phase7-weak-42bac4cd-72e8bccb。依 COM3_20261229T102516_051998Z.csv 分段，以下資料列從 1 開始計算，不含標題。兩張圖中的 seq=0 是首次成功的舊紀錄。畫面重複出現的 52 也只計一次。

|來源|RX 資料列|搜尋時的 WEAK 提示|接收結果|
|---|---|---|---|
|42bac4cd [TX](../experiments/processed_data/phase7_dual_42bac4cd_COM4.csv) · [RX](../experiments/processed_data/phase7_dual_42bac4cd_COM3.csv)|1205 至 1277|52，t=1329560 ms|沒有有效位元事件，未鎖定前導碼|
|72e8bccb [TX](../experiments/processed_data/phase7_dual_72e8bccb_COM4.csv) · [RX](../experiments/processed_data/phase7_dual_72e8bccb_COM3.csv)|1313 至 1443|73，t=1418635 ms|101 個有效位元事件，未鎖定，沒有通過驗證的封包|

搜尋時的 span 是近期平滑值的極差，兩次提示時都小於最低對比 96。它與成功校準時由前導碼估計的亮暗差定義不同，不能據此計算整包光強衰減百分比。第二段稍後已能判定位元。第一次 Manchester 錯誤後，重新搜尋時收到的兩個完整字元為 0x55 與 0x57，不符合必要的兩個 0x55。接收端回報 SYNC、crc=NA，之後另有 STOP 與 Manchester 錯誤。這些事件不各自計為一包失敗。

TX 第一張有 DONE seq=1，第二張只見累計時槽間隔從 440 增至 660，沒有完整起訖與序號。COM4 僅轉錄完整行。兩段 RX 分別有 12 和 13 筆 DUAL 狀態，最大累計取樣間隔誤差 8 µs。可見的兩端報告中 missed、qfull、logdrop 均為 0。兩端時鐘獨立，沒有用時間戳推定封包序號。距離、角度及環境光尚未記錄，未將結果歸因於特定距離，也不據此推算最遠傳輸距離。

下一步保持同一韌體，先回到首次成功的位置傳送 A 確認復原。成功後在該位置與較遠位置之間取中間距離，固定對準角度和光照，記錄間距、校準結果及 CRC。

## 弱光後重新校準並恢復接收

截圖 64ed75f3 保存於本機 experiments/raw_data/local/phase7-recovery-64ed75f3。以下兩段取自同一份 COM3_20261229T102516_051998Z.csv，資料列不含標題。截圖上半部的錯誤發生於前一段，與後來成功的序號 4 分開計算。

|接收紀錄|校準亮／暗|亮暗差|初始門檻|結果|
|---|---:|---:|---:|---|
|[首次成功](../experiments/processed_data/phase7_dual_87137025_COM3.csv)|3821／4095|274|3930／3986|序號 0，A，CRC 通過|
|[第 1647 至 1775 筆](../experiments/processed_data/phase7_dual_64ed75f3_before_COM3.csv)|3944／4094|150|4004／4034|已鎖定，後續解碼中斷|
|[第 1932 至 2061 筆](../experiments/processed_data/phase7_dual_64ed75f3_recovery_COM3.csv)|3826／4094|268|3933／3987|序號 4，A，CRC 通過|

前段在 RX 時間 1660880 ms 完成校準，後續見 Manchester 錯誤與搜尋期 WEAK 提示 78，沒有成功交付文字。三筆解碼錯誤不各自計為三次丟包。達到 96 的最低對比僅允許嘗試解碼，無法保證整包成功。

後段於 1851130 ms 重新校準，1896130 ms 成功交付 A，末筆有效門檻 3917／3977。依 110 個位元核對出 55 55 D3 91 27 04 01 4B 66 52 61（十六進位）。[發送端截圖轉錄](../experiments/processed_data/phase7_dual_64ed75f3_recovery_COM4.csv) 保留完整的兩個末尾半位、DONE 與兩筆狀態。兩端序號 4、末位元組 0x61 一致。RX 自上次成功的序號 0 跳到 4，故顯示 GAP，期間未見序號 1 至 3 的成功紀錄。該包 CRC 通過，修正 0 位元。

兩段各 13 筆 RX 狀態的累計最大間隔誤差皆為 8 µs，TX 兩筆為 10 µs。可見狀態的 missed、qfull、logdrop 均為 0。各次間距與光照未記錄，不指定前段序號或推估距離上限。後續先固定光路重送 A 驗證重複性，記下距離與光照後再改變單項條件。

## 連續序號與三字元傳輸

使用者截圖 fa4afb7a 原檔保存在本機 experiments/raw_data/local/phase7-123-fa4afb7a。圖中舊的序號 4 僅供比對。新一包的 [TX 紀錄](../experiments/processed_data/phase7_dual_fa4afb7a_COM4.csv) 有 DONE seq=5 及三筆完整狀態，未包含發送起點。對應的 [RX 紀錄](../experiments/processed_data/phase7_dual_fa4afb7a_COM3.csv) 來自 COM3_20261229T102516_051998Z.csv 第 2199 至 2372 筆資料，不含標題。

|RX 事件|實測結果|
|---|---|
|前導碼校準，t=2028130 ms|亮 3813、暗 4094、亮暗差 281、門檻 3925／3982|
|收包，t=2093120 ms|序號 5、NEXT、長度 3、文字 123、CRC 通過、修正 0 位元|
|最後一個有效位元|門檻 3920／3978|

以 20 個前導位元中心的平均值重算亮暗基準，符合校準紀錄。150 個有效位元包含 15 組完整起始位與停止位，資料依序為 55 55 D3 91 27 05 03 33 66 33 07 33 4C 52 7F（十六進位）。兩端皆為雙核心 Manchester。17 筆 RX 狀態與 3 筆 TX 狀態的 missed、qfull、logdrop 皆為 0。TX 與 RX 的累計最大間隔誤差分別為 10 和 8 µs。兩端時間獨立，未相減推算傳輸延遲。距離與光照未提供。此筆確認弱光後恢復的 A 之後成功接收 123，未測定長期成功率或最遠距離。

## 主機模擬結果

執行 tests/run.ps1 會使用 tests/optics.cpp 的固定亂數種子重跑[合成情境資料](../experiments/simulation/phase7_optics.csv)。每個情境傳一包，兩組使用相同的合成轉換序列。固定組每 5 ms 取第一讀，自適應組使用四讀平均。此測試比較整套接收流程，無法單獨把結果歸因於某一項演算法。

|合成情境|暗／亮 ADC 基準|固定組|自適應組|
|---|---:|---|---|
|一般|4095／3839|通過|通過|
|較亮的環境|3200／2820|未收到|通過|
|較小光強差|4095／3950|未收到|通過|
|緩慢漂移，55 秒內增加 180|2900／2500|未收到|通過|
|雜訊 ±200|4095／3760|通過|通過|
|微弱對比|4095／4035|未收到|未收到|
|兩態均飽和|4095／4095 或 0／0|未收到|未收到|
|恢復光路|4095／3800|通過|通過|

獨立元件測試中，累加法與完整重算的 2,000 次總和完全相同。對 3000 加上 ±100 的合成雜訊，單讀與四讀平均的平均絕對誤差分別為 49.754 和 23.151。3920 和 3980 的交替輸入讓單一 3950 門檻切換 19 次，雙門檻維持暗態。4095 跳至 3839 時，以第一筆新值為零時刻，固定組與自適應搜尋首次判亮各需 75 和 45 ms。這些結果僅供重現主機模擬，實際光路、取樣成本及效能待量測。
