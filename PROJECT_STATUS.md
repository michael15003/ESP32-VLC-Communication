# 專題進度

## 第五組期末交付

[期末程式與實驗](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-7-adaptive)、[正式報告](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/report/%E7%AC%AC%E4%BA%94%E7%B5%84_%E5%9F%BA%E6%96%BC%E9%9B%99%20ESP32%20%E8%88%87%20FreeRTOS%20%E4%B9%8B%E8%87%AA%E9%81%A9%E6%87%89%E5%8F%AF%E8%A6%8B%E5%85%89%E9%80%9A%E8%A8%8A%E5%8A%A0%E5%AF%86%E5%8F%8A%E9%8C%AF%E8%AA%A4%E4%BF%AE%E6%AD%A3%E7%B3%BB%E7%B5%B1.pdf)及[實機影片](https://github.com/michael15003/ESP32-VLC-Communication/releases/tag/phase-7-demo)均可從首頁開啟。無聲成片約 4 分 46 秒，收錄正常傳輸、Hamming 單一錯位修正、CRC 拒收及多字元傳輸。保留原始拍攝計畫供參考。距離實驗的補測間距和每組次數均經實驗者確認。韌體維持原版。

## Phase 7 傳輸距離與環境光實驗

暫不進行 Phase 8。沿用已推送的 Phase 7 韌體，使用者回報 0.5 cm 穩定。沿用原本雙終端機，使用者回報 1 cm 加遮光罩。實測 428bafeb 的序號 6 已接收 A，亮暗差 263，CRC 通過，修正 0 位元。第一輪手動回報在 1.0 與 1.5 cm 有罩均全數成功（實驗者確認各為 3/3），無罩分別為 2/3 與 0/3。2.0 cm 手動回報有罩 2/3、無罩 0/3。2.5 cm 有罩、無罩均為 0/3，按使用者回報記錄。實驗者確認補測為 2.2 cm、每組三次，有罩 1/3、無罩 0/3。五個距離初測完成。有罩最遠成功測點為 2.2 cm，無罩為 1.0 cm，尚未測定長期可靠距離。[測試方式與公式](docs/experiments/距離與環境光.md)

新增電腦端手動測試工具及四項合成測試。12 組 C++ 主機測試及 12 個 Python 測試通過。以既有 RX 紀錄和模擬的 TX 起訖離線檢查判讀，未將該檢查計入實驗。雙埠工具尚待實機操作。未改動韌體，本機 PlatformIO 仍無法啟動 Xtensa 編譯器。

## Phase 7 自適應訊號處理

[工作分支 phase-7-adaptive](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-7-adaptive) 從 Phase 6 實機版本 08c9274 建立。預設 dual，GPIO18、GPIO34、115200 與線上協定不變。[操作與比較](docs/phase7.md)

- RX 完成每次四讀、20 點滑動平均、前導碼亮暗校準、遲滯、五次多數決與慢速追蹤。保留 RX fixed 對照。
- 12 組 C++ 主機測試、8 項 Python 測試通過。模擬採用合成光訊號，涵蓋九個情境、封包同步、錯誤修正、CRC 及異常恢復。詳見測試文件。
- 目前工作階段啟動 Xtensa 編譯器時遇到 Windows 系統 DLL 重新定位錯誤，單獨查詢版本也無法執行。九組 PlatformIO 建置皆未產生可上傳韌體。九組 Clang 32 位元語法檢查採用專案 SDK 標頭，均通過，FreeRTOS 標頭有 section 屬性警告。此檢查無法驗證實際連結與時序。
- 實機紀錄 87137025。TX、RX 均為 DUAL，收到序號 0 的 A，CRC 通過，修正 0 位元。前導碼 on=3821、off=4095、span=274，校準門檻 3930/3986，末位元 3939/3991。距離與環境光未記錄。後續兩次重測另列。
- 弱光觀察 42bac4cd 和 72e8bccb。搜尋時分別提示 span=52、73，均低於 96。第一段沒有有效位元，第二段重新搜尋後讀到 55 57，未通過前導碼檢查。兩段未見新的 LOCK 或 OK。保留原設定。
- 復原觀察 64ed75f3。前段校準亮暗差 150 後解碼中斷，重新搜尋時出現 WEAK 78。後段再鎖定，亮暗差 268，序號 4 的 A 已通過 CRC，修正 0 位元，順序為 GAP。首次成功後已驗證再次收包，距離與光照待記錄。

- 實機紀錄 fa4afb7a。序號 5 的 123 在序號 4 的 A 之後成功接收，順序 NEXT，校準亮暗差 281，CRC 通過，修正 0 位元。phase-7-user-tested 標記本次雙核心實測範圍，phase-7-host-tested 保留原主機測試版本。

## Phase 6 FreeRTOS 整合

[分支 phase-6-freertos](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-6-freertos) 從 Phase 5 版本 8bcb3a5 建立。標籤 phase-6-user-tested 保存三種排程均收到 A 的實測版本。詳見[排程和量測](docs/phase6.md)及[實機操作](docs/experiments/驗證.md)。

|驗證項目|結果|
|---|---|
|主機測試|九個 C++ 測試程式、七項 Python 測試通過。四種環境的收發模擬均可維持原協定，另測計時回呼、核心配置、佇列滿、初始化失敗、漏通知、中止與恢復。|
|標頭與語法|核對 Arduino-ESP32 2.0.17、ESP-IDF 4.4.7 與 1000 Hz 系統節拍。以 PlatformIO 產生的包含路徑、實際 SDK 標頭和 Clang 32 位元語法模式檢查兩端各四種設定。通過語法檢查，SDK 有 section 屬性警告。該檢查沒有產生 Xtensa 機器碼或連結韌體。|
|ESP32 編譯|本機工作階段的 PlatformIO 八個組合均無法啟動 Xtensa 編譯器。單獨查詢編譯器版本也回報 Windows 系統 DLL 重新定位不正確。原始安裝與全域設定未變更。|
|實機驗證|使用者雙埠截圖顯示 dual 待機運作，兩端 missed、qfull、logdrop 都為 0。TX 尚無發送時槽間隔，RX 記錄 147320 個間隔，最大絕對誤差 12 µs。後續雙核心 Manchester 收發 A 通過。TX 和 RX 的序號同為 0，RX 顯示 crc=PASS、corrected=0、text=A。接續 seq=1 的 RX 顯示 order=NEXT、corrected=1、crc=PASS、text=A，符合 !fix A 的預期。截圖未含發送指令和 inject 欄位。後續截圖 f85a9d5a 的 TX 累計間隔升至 620，RX 未顯示封包結果。使用者隨後在終端機找到 crc=FAIL，符合 !raw A 的預期。使用者回報 Z 已成功接收，未提供該包序號與跳號欄位。另一次收到 AA（len=2、crc=PASS），兩端仍為 DUAL，故不列入 single 組。截圖 49bf2592 確認 TX、RX 均為 SINGLE 且兩種任務都在核心 1。使用者確認已傳送 A。後續截圖 93bfb7f4 的 RX 仍為 SINGLE，累計 88190 個間隔，最大絕對誤差 11 µs。後續截圖 921f5de1 顯示搜尋 RX_PACKET=OK，畫面沒有可見的符合項目。前三張截圖均缺少封包結果。另一次單核心重測（dfaea9a2）在前導碼解碼時發生 MANCHESTER 錯誤，之後出現 SYNC、STOP。該段未成功收包。後續單核心重測（7bc3c08e）已收到 seq=3、len=1、text=A、crc=PASS、corrected=0。order=GAP 表示與前一個成功接收的序號不連續。baseline 雙板均為 LOOP，seq=0 的 A 通過 CRC，corrected=0。三種排程均已成功接收 A，詳見[實測比較](docs/phase6.md#三種排程接收-a-的實測結果)。觀察時間和光路條件未統一，尚不能比較成功率。|

## 歷史紀錄（Phase 5 資料轉換與錯誤修正）

分支 phase-5-hamming 從 a589f25 建立。參見[封包格式、注入指令與限制](docs/phase5.md)和[雙板驗證](docs/experiments/驗證.md)。Phase 4 以 phase-4-user-tested 保留。

|驗證項目|結果|
|---|---|
|主機測試|七個 C++ 測試程式、五項 Python 測試通過。涵蓋 112 種單碼字錯位、最大封包 462 種單一錯位、CRC 開關、錯誤注入、截斷、1000 包隨機保護測試。|
|雙板模擬|Manchester 與 NRZ 均通過。最初測試腳本在 123 傳送僅兩秒時即檢查完整封包，已恢復忙碌與傳輸時間檢查，兩種模式重新測試通過。|
|ESP32 編譯|PlatformIO 兩端各兩種模式均在啟動工具鏈失敗。單獨執行 Xtensa g++ --version 仍報 Windows 系統 DLL 重新定位不正確。沒有調整全域環境。|
|實體驗證|[單錯測試 fix_01](experiments/processed_data/phase5_fix_01.csv) 通過。使用者確認輸入 !fix A，TX 與 RX 均為 seq=0，RX 顯示 corrected=1、crc=PASS、text=A。[關閉修正 raw_01](experiments/processed_data/phase5_raw_01.csv) 也符合預期。TX 完成 seq=1，RX 顯示 fec=0、corrected=0、crc=FAIL，沒有輸出文字。使用者回報已完成 Z 復原測試，尚無該包的截圖或日誌可核對序號、跳號及 CRC。使用者回報普通 A 無注錯對照測試成功。未提供該包畫面，未填入推測的序號、CRC、修正次數或時間。|

## 歷史紀錄（Phase 4 光學編碼比較）

本機分支 phase-4-manchester 從 Phase 3 的 7123e28 建立，未推送。預設 manchester，兩端也可同時改用 nrz。詳見[編碼與模擬結果](docs/phase4.md)。

|驗證項目|結果|
|---|---|
|主機測試|C++ 字元、封包、編碼及兩種模式的韌體迴圈測試通過。Python 四項通過。上傳腳本另以模擬指令檢查執行順序與失敗中止。|
|模擬|合成 ADC、500 ms 時兩模式各正確解出 256/256 個位元組。另完成七種位元時間比較、遺失邊緣、時鐘回捲、錯誤停止位與後續復原測試。|
|PlatformIO|TX、RX 各兩種模式共四個建置均失敗。Windows 回報 The system cannot execute the specified program，詳見下方編譯診斷。|
|實體驗證|使用者以 VS Code 操作並回報 Phase 4 測試成功。TX 上傳截圖顯示 Manchester 成功，TX / RX 兩端均有 manchester 韌體（270624 / 277264 bytes）。未取得完整 RX 日誌、測試字串與環境條件，不據此推算 BER、PER 或 NRZ 結果。|

## 歷史紀錄（Phase 3 封包通訊）

本機分支 phase-3-packets 從 main 的 76e906a 建立。7123e28 已推送至同名分支。本版程式、格式說明及測試已完成，詳見 [協定](docs/phase3.md)。以下保留當時的主機驗證紀錄。

|驗證項目|結果|
|---|---|
|主機測試|C++ 既有字元測試、封包測試、雙板模擬通過。Python 三項測試通過。|
|CRC 與同步|固定向量、72 處逐一翻位、截斷、非法長度、同步失敗、時鐘回捲、序號回捲及 1000 包亂數資料通過。|
|離線雙板模擬|含 ADC 雜訊及 1% 時基差。123 通過，第二包注入資料錯誤被捨棄，HELLO ESP32 恢復並回報 GAP。|
|ESP32 編譯|本次兩個 PlatformIO Build 均在啟動交叉編譯器時失敗。工作區無經驗證的 Phase 3 韌體。|
|實體驗證|使用者回報可運作，尚無可重算的 Phase 3 實體 PER 或 BER。|

## 歷史紀錄（Phase 2-2）

使用者已回報更新 RX 後可運作，完整字串與兩端對照畫面仍待補。下表記述原 main 工作區的當時狀態，與 Phase 3 分開。

|項目|狀態與證據|
|---|---|
|Phase 1、2-1|原始量測保存在 experiments/raw_data。七段完整紀錄偏差 +0.05%，無高速 BER 結論。|
|基準版本|91e9999，標籤 phase-2-1-baseline。兩側 main.cpp、platformio.ini 已與 VLX 原檔比對 SHA-256。|
|C++ 主機測試|MinGW g++ 14.2.0，C++11。位序、遲滯邊界、假起始、逾時、停止錯誤與重新同步通過。|
|離線模擬|256 種位元組、含空白字串、15 組合成雜訊和時基偏差、雙端主迴圈、兩種 CR/LF 設定及佇列上限通過。|
|Python|專案專用 .venv，沿用本機執行環境的 pandas 與 numpy，另裝 pyserial、matplotlib。兩個 unittest 通過，歷史資料已重算。未開啟實體埠收集新樣本。|
|PlatformIO TX、RX|先前自動建置兩端皆失敗。後續檢查本工作區已找到 TX 的 firmware.bin，目前 TX、RX 均有本機建置產物。|
|硬體|列舉到兩個 USB-SERIAL CH340，VID/PID 1A86/7523，COM4 位於 1-1，COM3 位於 1-8。實際角色待拔插核對。本助手未燒錄。上拉阻值待量測。|
|報告與影片|Word、PDF、Markdown 草稿，12 頁 PDF。姓名、學號、遠端連結、實體字元量測與實拍影片待補。|
|GitHub|[michael15003/ESP32-VLC-Communication](https://github.com/michael15003/ESP32-VLC-Communication) 為私人儲存庫。本機 main 已追蹤 origin/main，已核對首次推送的 12 筆提交及兩個版本標籤。|
|後續|Phase 3 至 8 依序進行。CRC、Manchester、Hamming、XOR、自訂 FreeRTOS 任務與自適應判決尚未加入韌體。|

## COM4 文字輸入

TX 的 PlatformIO 監控改為本機回顯及按 Enter 送出。只需重開 TX Monitor。以本機 PlatformIO 過濾器離線驗證 123、HELLO ESP32 及 A，按 Enter 前沒有送出內容。主機回歸測試通過，隔離副本的建置仍受編譯器啟動問題影響，未覆蓋使用者的建置產物。尚待實機確認整行輸入。

## Phase 2-2 首筆發射紀錄

[使用者的 TX 截圖](experiments/raw_data/phase2_2_tx_b_01.png) 和 [逐位元轉錄](experiments/processed_data/phase2_2_tx_b_01.csv) 顯示小寫 b（0x62）送出完成。起始 1、資料 01100010、停止 0。十個位元起點從 18857 至 23357 ms，九個相鄰間隔均為 500 ms。TX_DONE 未附時間。這是 TX 本地排程紀錄，未量測 LED 實際切換。埠號、距離、光照和 RX 結果均未出現在截圖中。暫不計算錯誤率。

## 雙視窗測試與版本核對

[原始截圖](experiments/raw_data/phase2_2_j_01.png) 與 [分端轉錄](experiments/processed_data/phase2_2_j_01.csv) 顯示 TX 送完小寫 j（0x6A）。COM3（115200）有亮暗切換，輸出格式與舊版一致，未顯示字元解碼。兩端的 display_order 各自獨立，不可逐行配對。RX 的 Duration 為前一狀態時間。未提供距離及照明條件，不計 BER。下一步只更新接收板，確認出現 RX READY 或 i=-1 再重送。

## 編譯診斷

PlatformIO Core 6.2.0 能讀取兩個 esp32dev 專案，載入 Espressif32 7.1.3、Arduino-ESP32 2.0.17（套件 4.20017.260907+sha.dcc1105b）與 Xtensa GCC 8.4.0+2021r2-patch5。原始碼基準及新版均出現 The system cannot execute the specified program。單獨執行編譯器版本命令也回報 WinError 623（系統 DLL 重新定位不正確），未到 C++ 語法診斷階段。

原安裝、工作區副本及經官方 SHA-256 核對的同版 32 位元 Windows 工具都無法在目前工作階段啟動。另以隔離目錄檢查兩個其他版本的編譯器能否啟動，結果相同。沒有替換專案工具鏈、改動 Arduino Core 或變更 Windows 安全設定。

在平常可建置原始專案的 VS Code PlatformIO 終端機中，先執行以下命令。若版本能印出，從本儲存庫根目錄重跑兩端 Build。若同樣失敗，保留完整錯誤並改在另一個可執行相同版本工具鏈的環境驗證。切勿使用舊專案殘留的 bin 代替本版。

~~~powershell
& "$HOME\.platformio\packages\toolchain-xtensa-esp32\bin\xtensa-esp32-elf-g++.exe" --version
.\tools\build.ps1
~~~

## 版本與下一次紀錄

本儲存庫採專案專用 Git 作者 VLC Project，沒有更改全域設定。phase-2-2-host-tested 僅記錄主機驗證。首次推送已取得確認。後續推送或改為公開前需另取得確認。

實測後記錄 Git 版本、時間、兩端埠號、上拉阻值、距離、光照、每個字元及失敗理由，附 CSV 或截圖。保留原檔後更新本頁、量測摘要與報告。
