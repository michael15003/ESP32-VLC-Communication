# 後續工作規則

- 先看 PROJECT_STATUS.md、git status、兩側 main.cpp、platformio.ini 和實際 Arduino Core。使用繁體中文（台灣用語），C++ 英文識別字，繁中註解。
- 本分支只驗證 Phase 7，Phase 6 保留在 phase-6-freertos，Phase 5 保留在 phase-5-hamming。Phase 4 保留在 phase-4-manchester。Phase 3 保留在 phase-3-packets。原 Phase 2-2 留在 main。舊版來源是 VLX_TX、VLX_RX，新專案名為 VLC_TX、VLC_RX。禁止覆蓋原專案、改動全域環境、擅自升級或改腳位。基準標籤 phase-2-1-baseline。
- TX COM4 GPIO18，RX COM3 GPIO34，115200，受光 ADC 下降。上拉阻值未確認。操作前辨識兩塊 CH340，不依 USB 型號猜用途。
- Phase 7 預設 dual 使用實際收光的兩個 0x55 校準門檻。對照組固定 TX dual、RX fixed。記錄 LOCK、亮暗差、門檻、CRC、距離與光照。不能將事件摘要視為完整 ADC 波形。
- 兩板獨立計時。只用光路傳資料，禁用隱藏同步、回傳或預置答案。PC 限輸入、顯示、記錄與離線分析。
- 一次只進行一個硬體里程碑。修改後跑 tests/run.ps1、Python unittest 和 tools/build.ps1，分開回報建置、主機測試、模擬與實測。保留失敗記錄，不能由模擬宣稱實機成功。
- 原始 CSV 不改寫。收到截圖或 CSV 時另存原檔並記錄來源、條件、不完整區段與排除原因。衍生資料放 processed_data，合成資料放 simulation，缺值留空。
- 各階段以獨立 commit 保存，更新 CHANGELOG.md、PROJECT_STATUS.md。僅對驗證範圍清楚的版本加標籤。不推送、不公開，除非已取得確認。禁止 force push、重寫歷史、覆蓋遠端。
- 報告不貼程式碼。實測、規劃及模擬各自標示。影片須保留真實光路與輸入輸出，進階功能驗證後才加入。
