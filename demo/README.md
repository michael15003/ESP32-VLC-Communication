# 第五組可見光通訊實機 Demo

[下載無聲 MP4](https://github.com/michael15003/ESP32-VLC-Communication/releases/download/phase-7-demo/ESP32-VLC-Demo.mp4) · [GitHub Releases](https://github.com/michael15003/ESP32-VLC-Communication/releases/tag/phase-7-demo) · [期末報告](https://github.com/michael15003/ESP32-VLC-Communication/blob/phase-7-adaptive/docs/report/%E7%AC%AC%E4%BA%94%E7%B5%84_%E5%9F%BA%E6%96%BC%E9%9B%99%20ESP32%20%E8%88%87%20FreeRTOS%20%E4%B9%8B%E8%87%AA%E9%81%A9%E6%87%89%E5%8F%AF%E8%A6%8B%E5%85%89%E9%80%9A%E8%A8%8A%E5%8A%A0%E5%AF%86%E5%8F%8A%E9%8C%AF%E8%AA%A4%E4%BF%AE%E6%AD%A3%E7%B3%BB%E7%B5%B1.pdf) · [返回專題說明](../README.md)

影片長 4 分 46 秒，1280 × 720，30 fps。實拍中可同時看到發射與接收電路、紅色 LED 及 VS Code 的 TX、RX 視窗。片段末尾的特寫取自同一段錄影。

## 實機演示

影片保留四次傳送的實際速度，沒有音軌。每段結尾放大終端機畫面，方便核對左側 TX 與右側 RX 的結果。

|片段起點|測試|接收端觀察|
|---|---|---|
|00:00|正常傳送 A|序號 2，CRC 通過，修正 0 位，還原 A。片尾另有 FreeRTOS 雙核心狀態。|
|01:11|注入一位錯誤，啟用 Hamming|序號 4，修正 1 位，CRC 通過，還原 A。|
|02:15|注入一位錯誤，關閉修正|CRC 失敗，接收端丟棄該包，不顯示錯誤文字。|
|03:12|傳送 123|序號 6，長度 3，CRC 通過，還原 123。GAP 表示先前有序號缺口。|

各段取自不同次實拍，序號不連續。刻意翻轉位元的測試和距離實驗分開統計。

## 如何重現

依[雙板設定](../docs/phase7.md)上傳 dual 版韌體，在 COM4 依序輸入下列文字，每次只傳一行。看到 TX_PACKET=DONE 後再等三秒。COM3 的 LOCK 只代表完成前導碼校準，判斷結果請看 RX_PACKET 及 CRC。

~~~text
A
!fix A
!raw A
123
~~~

!fix 與 !raw 後面均有一個半形空格。若省略空格，系統會將整行當作一般文字。兩個注錯指令只作用於當次封包。不同次拍攝的序號可能不同，請以原文、修正次數和 CRC 判斷。

## 原始拍攝計畫

[拍攝分鏡](shot_list.md)、[早期旁白草稿](script.md)與[拍攝檢查單](checklist.md)保留供重拍參考。實際成片以本頁四段為準。正面遮斷光路與關閉 XOR 的對照未收錄在影片內。
