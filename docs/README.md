# Phase 2: 通訊協定與日誌系統

## 📋 新增功能

### ✅ 完整通訊協定
- 16-byte 標準協定標頭
- 校驗和驗證
- 版本控制
- 序號管理

### ✅ 雙層日誌控制
- **編譯時控制**: `make DEBUG=1` / `make DEBUG=0`
- **運行時控制**: `./server -l 1` (0-5 級別)

### ✅ 改進的錯誤處理
- 協定驗證失敗檢測
- 校驗和錯誤處理
- 詳細錯誤日誌

---

## 🚀 快速開始

### 方法 1: 預設建構（Release）

```bash
make
./server          # 終端 1
./client          # 終端 2
```

### 方法 2: Debug 建構

```bash
make debug
./server -l 1     # DEBUG 級別
./client -l 1
```

### 方法 3: 自動測試

```bash
make test         # 協定測試
make compare      # 比較 Debug vs Release
```

---

## 📊 雙層日誌控制演示

### 編譯時控制

**Release 版本** (DEBUG=0):
```bash
make DEBUG=0
./server -l 1    # 即使設定 DEBUG，也看不到 TRACE 日誌
```

**Debug 版本** (DEBUG=1):
```bash
make DEBUG=1
./server -l 1    # 可以看到所有 TRACE/DEBUG 日誌
```

### 運行時控制

```bash
./server -l 0    # TRACE 級別（最詳細）
./server -l 1    # DEBUG 級別
./server -l 2    # INFO 級別（預設）
./server -l 3    # WARN 級別
./server -l 4    # ERROR 級別
./server -l 5    # FATAL 級別
```

### 比較測試

```bash
make compare
# 自動生成：
# - compare_release.log (Release 建構)
# - compare_debug.log (Debug 建構)

# 查看差異
diff compare_release.log compare_debug.log
```

**預期結果**: Debug 版本有更多 TRACE/DEBUG 訊息

---

## 🔍 協定格式

```
Header (16 bytes):
+--------+--------+--------+--------+--------+--------+
| Ver(1) | Type(1)| Flags  | SeqID  | Length |Checksum|
|        |        |  (2)   |  (4)   |  (4)   |  (4)   |
+--------+--------+--------+--------+--------+--------+

Payload (Variable):
+------------------------------------------------------+
|              Data (0 - 4096 bytes)                   |
+------------------------------------------------------+
```

### 訊息類型
- `MSG_TYPE_HANDSHAKE` (0x01): 握手
- `MSG_TYPE_REQUEST` (0x02): 請求
- `MSG_TYPE_RESPONSE` (0x03): 回應
- `MSG_TYPE_ERROR` (0x04): 錯誤
- `MSG_TYPE_HEARTBEAT` (0x05): 心跳
- `MSG_TYPE_DISCONNECT` (0x06): 斷線

---

## 🧪 測試

### 測試 1: 基本協定

```bash
make test
```

檢查日誌：
```bash
cat test_server.log | grep "Checksum"
cat test_client.log | grep "Received"
```

### 測試 2: 校驗和驗證

修改 protocol.c 故意產生錯誤校驗和，觀察錯誤處理。

### 測試 3: 版本不符

修改 protocol.h 的 `PROTOCOL_VERSION`，測試版本檢查。

### 測試 4: 日誌級別

```bash
# 終端 1: INFO 級別（只看重要訊息）
./server -l 2

# 終端 2: DEBUG 級別（看詳細過程）
./client -l 1

# 終端 3: TRACE 級別（看所有細節）- 需 DEBUG 建構
make debug
./server -l 0
```

---

## 📝 日誌範例

### Release 建構 + INFO 級別
```
[2024-11-03 14:30:15] [INFO] Server listening on port 8888
[2024-11-03 14:30:20] [INFO] Connection #1 from 127.0.0.1:54321
[2024-11-03 14:30:21] [INFO] Processing request from client
```

### Debug 建構 + DEBUG 級別
```
[2024-11-03 14:30:15] [INFO] Server listening on port 8888
[2024-11-03 14:30:20] [INFO] Connection #1 from 127.0.0.1:54321
[2024-11-03 14:30:20] [DEBUG] [server.c:145:main] Forked child process 12345
[2024-11-03 14:30:21] [DEBUG] [protocol.c:67:protocol_create_header] Created header: type=2, seq=1, len=18
[2024-11-03 14:30:21] [DEBUG] [protocol.c:112:protocol_send_message] Sent header: type=REQUEST, seq=1, len=18
[2024-11-03 14:30:21] [TRACE] [protocol.c:106:protocol_send_message] Calculated checksum: 0x00000A3F
[2024-11-03 14:30:21] [INFO] Processing request from client
```

**差異**：Debug 建構顯示更多細節（檔案、行號、函數名）

---

## 🎯 驗證檢查清單

### Phase 2 核心功能
- [ ] 編譯 Debug 和 Release 版本
- [ ] 運行時調整日誌級別
- [ ] 協定標頭正確發送/接收
- [ ] 校驗和驗證正常工作
- [ ] 版本不符時拒絕連線
- [ ] 日誌輸出包含時間戳和級別

### Phase 1 功能（回歸測試）
- [ ] 多進程 fork 正常
- [ ] 客戶端能連線
- [ ] 訊息能正常交換
- [ ] 優雅斷線正常

---

## 📚 Makefile 指令參考

```bash
# 建構
make              # Release 建構
make debug        # Debug 建構（顯示 "Debug Build: YES"）
make release      # Release 建構
make DEBUG=1      # 明確指定 debug

# 執行
make run-server           # 啟動 server（預設 INFO）
make run-server-debug     # 啟動 server（DEBUG 級別）
make run-client
make run-client-debug

# 測試
make test         # 協定測試
make compare      # 比較 Debug vs Release 日誌

# 工具
make ps-check     # 檢查進程
make kill-all     # 終止所有
make clean        # 清理

# 幫助
make help         # 顯示完整幫助
```

---

## 🔬 進階實驗

### 實驗 1: 觀察編譯時控制

```bash
# 1. Release 建構
make DEBUG=0
./server -l 0 > release.log 2>&1 &
echo -e "1\n4\n" | ./client -l 0
killall server

# 2. Debug 建構
make DEBUG=1
./server -l 0 > debug.log 2>&1 &
echo -e "1\n4\n" | ./client -l 0
killall server

# 3. 比較
diff release.log debug.log
# Debug 版本有 TRACE 日誌！
```

### 實驗 2: 測試校驗和

```bash
# 在 protocol.c 的 protocol_send_message 中
# 故意修改校驗和：
# hdr.checksum = 0xDEADBEEF;  // 錯誤的校驗和

# 重新編譯並執行
make debug
./server -l 1 &
./client -l 1

# 觀察錯誤：
# [ERROR] Checksum mismatch: expected 0x..., got 0xDEADBEEF
```

---

## 🆚 Phase 1 vs Phase 2 對比

| 功能 | Phase 1 | Phase 2 |
|------|---------|---------|
| 協定 | 簡單結構體 | 16-byte 標準標頭 + Checksum |
| 日誌 | printf | 完整日誌系統（6 級別）|
| 編譯時控制 | ❌ | ✅ DEBUG 巨集 |
| 運行時控制 | ❌ | ✅ -l 參數 |
| 錯誤處理 | 基本 | 完善（驗證、校驗和）|
| 時間戳 | ❌ | ✅ |
| 顏色輸出 | ❌ | ✅ |
| 檔案日誌 | ❌ | ✅ -f 參數 |

---

## 🎓 學習重點

### 1. 協定設計
- 固定標頭 + 可變負載
- 版本控制重要性
- 校驗和保證完整性

### 2. 日誌系統
- 條件編譯 (#ifdef)
- 日誌級別管理
- 巨集的妙用

### 3. 錯誤處理
- 協定層驗證
- 分層錯誤碼
- 詳細錯誤資訊

---

## 🐛 常見問題

### Q: 為什麼 Debug 建構看不到 TRACE？
A: 檢查：
1. `make DEBUG=1` 編譯
2. `./server -l 0` 運行（0 = TRACE）
3. 確認 "Debug Build: YES"

### Q: 日誌沒有顏色？
A: 輸出重定向到檔案時自動關閉顏色。
直接在終端執行即可看到顏色。

### Q: 校驗和總是對的？
A: 校驗和演算法簡單（所有位元組相加）。
可以升級為 CRC32 獲得更好的檢測能力。

---

## ⏭️ 下一階段預告

**Phase 3: 系統資訊查詢**
- 實作 CPU 使用率查詢
- 實作記憶體資訊查詢
- 實作系統資訊查詢
- 客戶端互動選單
- 格式化輸出

---

**完成度**: Phase 2/5 ✅  
**新增檔案**: 4 個（protocol.h/c, logger.h/c）  
**總程式碼**: ~2,200 行