# 變更紀錄

## 第五組期末交付

[期末程式與實驗](https://github.com/michael15003/ESP32-VLC-Communication/tree/phase-7-adaptive)、[正式報告](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/report/%E7%AC%AC%E4%BA%94%E7%B5%84_%E5%9F%BA%E6%96%BC%E9%9B%99%20ESP32%20%E8%88%87%20FreeRTOS%20%E4%B9%8B%E8%87%AA%E9%81%A9%E6%87%89%E5%8F%AF%E8%A6%8B%E5%85%89%E9%80%9A%E8%A8%8A%E5%8A%A0%E5%AF%86%E5%8F%8A%E9%8C%AF%E8%AA%A4%E4%BF%AE%E6%AD%A3%E7%B3%BB%E7%B5%B1.pdf)及[實機影片](https://github.com/michael15003/ESP32-VLC-Communication/releases/tag/phase-7-demo)均可從首頁開啟。main 保留原始 ASCII 基準，以下紀錄為當時進度。

## Phase 2-2　首次推送至 GitHub

- 建立私人儲存庫並設定 origin。已核對 main、phase-2-1-baseline 與 phase-2-2-host-tested 的遠端版本。

## Phase 2-2　整行輸入

- COM4 監控增加輸入回顯，按 Enter 才送出文字。板上韌體與光學格式維持原樣。

## Phase 2-2　雙視窗測試

- 保存 TX 發送 j 與 COM3 舊版亮暗切換輸出，尚未確認字元還原。

## Phase 2-2　發射端紀錄

- 保存小寫 b 的發射截圖與逐位元時間，尚待 COM3 核對。

## Phase 2-2　主機測試版

- 將原本固定 2 秒切換改為序列輸入佇列，起始位、8 個資料位與停止位各 500 ms。預設忽略 CR/LF，選配完整 ASCII 輸入。
- 接收端保留 ADC 腳位、取樣點數與遲滯上下限。將不重疊區塊改為 20 點滑動平均，從光訊號重新取得每個字元的時基。
- 增加假起始、取樣逾時、停止位錯誤和佇列超量回報。未加入進階封包或加密功能。
- 加入 C++ 單元與雙端模擬、Python 紀錄分析及回歸測試、實驗紀錄、報告草稿及影片規劃。
- ESP32 Build 尚受 Windows 編譯器啟動錯誤阻擋，沒有新增實機測試結果。

## Phase 2-1　原始版本

- 保留 VLX_TX 和 VLX_RX 的原始專案內容，子資料夾統一命名為 VLC_TX 和 VLC_RX。排除產物及機器專屬設定。
- 以 phase-2-1-baseline 記錄原始碼。量測取自使用者既有實驗，未重新燒錄或補造原始樣本。
