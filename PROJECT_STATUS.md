# 專題進度

## 第五組期末交付

[期末程式與實驗](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-7-adaptive)、[正式報告](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/report/%E7%AC%AC%E4%BA%94%E7%B5%84_%E5%9F%BA%E6%96%BC%E9%9B%99%20ESP32%20%E8%88%87%20FreeRTOS%20%E4%B9%8B%E8%87%AA%E9%81%A9%E6%87%89%E5%8F%AF%E8%A6%8B%E5%85%89%E9%80%9A%E8%A8%8A%E5%8A%A0%E5%AF%86%E5%8F%8A%E9%8C%AF%E8%AA%A4%E4%BF%AE%E6%AD%A3%E7%B3%BB%E7%B5%B1.pdf)及[實機影片](https://github.com/michael15003/ESP32-VLC-Communication/releases/tag/phase-7-demo)均可從首頁開啟。main 保留原始 ASCII 基準，以下紀錄為當時進度。

Phase 2-2 已看到 TX 發射與 COM3 亮暗切換。使用者回報更新 RX 後可運作，仍待完整字串紀錄。下一個可驗收項目是兩板在實際光路還原 A 和 HELLO ESP32，並以未知字串及遮光測試復原。請先閱讀 [實機步驟](docs/experiments/驗證.md)。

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
