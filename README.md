# TCP System Monitor Server

這是一個基於 Linux C 語言開發的 TCP 伺服器與客戶端專案。採用純 Fork-based 多進程架構，實作了自定義的應用層通訊協定，並提供系統硬體資訊監控與雙層日誌系統。

![C](https://img.shields.io/badge/Language-C11-blue.svg)
![Platform](https://img.shields.io/badge/Platform-Linux-lightgrey.svg)
![Architecture](https://img.shields.io/badge/Architecture-Multi--Process-orange.svg)

## 核心功能

1. Fork-based 多進程架構
   - 使用 `fork()` 創建獨立子進程處理客戶端請求，取代 `pthread`，確保進程間的記憶體隔離與安全性。
   - 支援多並行客戶端連線，並透過 `SIGCHLD` 回收子進程，避免殭屍進程 (Zombie Process)。

2. 自定義二進位通訊協定
   - 實作 16-byte 標準協定標頭（包含版本控制、訊息類型、負載長度等）。
   - 內建 Checksum 校驗和驗證，用於捕捉並丟棄損壞的封包。
   - 支援握手 (Handshake)、心跳 (Heartbeat) 及正常斷線機制。

3. 動態共享庫
   - 將通訊協定、日誌系統、系統查詢等共用模組編譯為 `libutils.so` 動態函式庫以供載入。

4. 系統監控功能
   - 客戶端提供互動式選單，可查詢伺服器端狀態：
     - 系統基本資訊 (OS, 核心版本, 運行時間)
     - CPU 使用率
     - 記憶體與 Swap 狀態
     - 磁碟空間資訊

5. 雙層日誌系統
   - 編譯時控制: 支援 `make DEBUG=1` 開啟 TRACE 級別追蹤。
   - 執行期控制: 伺服器與客戶端皆可透過 `-l` 參數調整日誌級別 (0=TRACE ~ 5=FATAL)。

6. 錯誤處理與健壯性
   - 包含對無效請求的過濾、Checksum 驗證、客戶端異常斷線處理，以及伺服器過載保護。

---

## 專案架構

```text
tcp-server-project/
├── Makefile                # 建構腳本
├── test.sh                 # 整合與自動化測試腳本
├── bin/                    # 執行檔產生目錄 (server, client)
├── build/                  # 編譯產生的 .o 目的檔
├── lib/                    # 動態庫產生目錄 (libutils.so)
├── include/                # 標頭檔
│   ├── common.h
│   ├── protocol.h          # 協定定義 (16-byte header)
│   ├── sysinfo.h           # 系統監測介面
│   └── ...
├── src/
│   ├── client/             # 客戶端實作
│   ├── server/             # 伺服器主體
│   └── common/             # 共用核心模組
└── test_logs/              # 測試報告與 tcpdump 封包側錄
```

---

## 通訊協定設計

採用固定長度標頭 (Header) + 可變長度負載 (Payload)：

```text
Header (16 bytes):
+--------+--------+--------+--------+--------+--------+
| Ver(1) | Type(1)| Flags  | SeqID  | Length |Checksum|
|        |        |  (2)   |  (4)   |  (4)   |  (4)   |
+--------+--------+--------+--------+--------+--------+

Payload (Variable: 0 ~ 4096 bytes):
+------------------------------------------------------+
|                    Application Data                  |
+------------------------------------------------------+
```
- Type 定義: `0x01` 握手 | `0x02` 請求 | `0x03` 回應 | `0x04` 錯誤 | `0x05` 心跳 | `0x06` 斷線

---

## 建構方式

專案透過 `Makefile` 進行管理：

```bash
# 一般編譯 (Release Build)
make

# 開發除錯編譯 (Debug Build)
make debug

# 清除編譯檔案
make clean
```

> 註：執行檔會產生於 `bin/` 目錄，`libutils.so` 位於 `lib/`。編譯時已設定 rpath，執行時無需額外配置 `LD_LIBRARY_PATH`。

---

## 執行方式

### 啟動伺服器

```bash
# 預設啟動 (監聽 Port 8888, 預設 INFO 日誌級別)
./bin/server

# 指定 Port 與日誌級別 (0-5)
./bin/server -p 8888 -l 1
```

### 啟動客戶端

在另一個終端機執行：

```bash
# 預設連線 (localhost:8888)
./bin/client

# 連線至指定 IP 與 Port，同時開啟 DEBUG 日誌
./bin/client -l 1 127.0.0.1 8888
```

進入客戶端後，將顯示互動式介面，可輸入數字（1 ~ 6）進行系統狀態查詢，輸入 `0` 將中斷連線。

---

## 測試與驗證

專案內附 `test.sh` 測試腳本，用於自動化驗證各項功能：

```bash
chmod +x test.sh
./test.sh
```

指令將進行下列測試：
- Fork-based 多進程架構行為分析
- 並發客戶端壓力測試
- 整合 tcpdump 進行底層封包擷取與驗證 (需 sudo 權限)
- 雙層日誌系統正確性
- 動態連結函式庫完整性
- 斷線、無效輸入、負載過重等例外處理與健壯性驗證

> 測試完成後，日誌與 `.pcap` 流量側錄檔會儲存於 `test_logs/`，可使用 Wireshark 手動分析。

---

## 日誌分級

| 參數 | 級別 | 說明 |
|----|--------|---------|
| `-l 0` | TRACE | 印出傳輸與解析過程的演算法細節 (僅在 `DEBUG=1` 編譯時生效) |
| `-l 1` | DEBUG | 追蹤程式邏輯流程與 Payload 內容 |
| `-l 2` | INFO  | 預設級別。顯示連線/斷線及主要狀態 |
| `-l 3` | WARN  | 顯示潛在的風險警告，如收到未知的請求 |
| `-l 4` | ERROR | 發生錯誤但不影響伺服器運行，如 Checksum 不符 |
| `-l 5` | FATAL | 嚴重錯誤，伺服器必須中止 (如 Socket 綁定失敗) |

---

## 技術與實作重點
- 系統編程 (System Programming): Socket API 應用、進程生命週期與訊號管理 (`fork`, `waitpid`, `signal`)。
- 協定設計: 解決 TCP 黏包/半包問題，校驗和確保訊息完整性。
- 專案架構: 動態連結庫設計 (`-shared -fPIC`)、條件編譯實作。
