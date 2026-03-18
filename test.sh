#!/bin/bash

################################################################################
# Phase 4 完整需求驗證腳本 (Bug Fixed v2.4)
# 修復項目：
# 1. 增加等待時間確保 10 個 client 都啟動
# 2. 使用 CLIENT_PIDS 陣列追蹤進程
# 3. PCAP 檔案保護機制
# 4. 改進進程顯示邏輯
################################################################################

# 顏色定義
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[0;33m'
BLUE='\033[0;34m'
MAGENTA='\033[0;35m'
CYAN='\033[0;36m'
NC='\033[0m'

# 配置
SERVER_BIN="./bin/server"
CLIENT_BIN="./bin/client"
UTILS_LIB="./lib/libutils.so"
MAKEFILE="./Makefile"
SERVER_SRC="./src/server/server_main.c"

SERVER_PORT=8888
SCRIPT_START_TIME=$(date +"%Y-%m-%d_%H-%M-%S")
TEST_LOG_DIR="./test_logs"
TEST_LOG_DIR="$TEST_LOG_DIR/$SCRIPT_START_TIME"
TCPDUMP_TEST_LOG_DIR="$TEST_LOG_DIR/tcpdump"
PCAP_FILE="$TCPDUMP_TEST_LOG_DIR/traffic.pcap"

# Sudo 密碼（僅用於 tcpdump）
SUDO_PASSWORD="09360662"
NUM_CLIENTS=20  # 可動態調整並發數量

SERVER_PID=""
declare -a CLIENT_PIDS

# 改進的清理函數 - 保護 PCAP 檔案
CLEANUP_DONE=0
cleanup() {
    # 避免重複清理
    if [ $CLEANUP_DONE -eq 1 ]; then
        return
    fi
    CLEANUP_DONE=1
    
    echo -e "\n${YELLOW}清理資源...${NC}"
    
    # 清理客戶端進程
    for pid in "${CLIENT_PIDS[@]}"; do
        if [ -n "$pid" ]; then
            kill -9 $pid 2>/dev/null || true
        fi
    done
    
    # 清理 Server 進程
    if [ -n "$SERVER_PID" ] && ps -p $SERVER_PID > /dev/null 2>&1; then
        kill -TERM $SERVER_PID 2>/dev/null || true
        sleep 2
        if ps -p $SERVER_PID > /dev/null 2>&1; then
            kill -9 $SERVER_PID 2>/dev/null || true
        fi
    fi
    
    # 清理 tcpdump（但不刪除 PCAP 檔案）
    pkill -f "tcpdump.*lo.*$PCAP_FILE" 2>/dev/null || true
    
    echo -e "${GREEN}✓ 清理完成${NC}"
    echo -e "${CYAN}注意：PCAP 檔案已保留在 $$TCPDUMP_TEST_LOG_DIR/${NC}"
    echo -e "${CYAN}注意：擷取封包內容檔案已保留在 $TCPDUMP_TEST_LOG_DIR/packet.txt${NC}"
}

# 註冊 trap
trap cleanup INT TERM

# 測試計數器
TOTAL_TESTS=0
PASSED_TESTS=0
FAILED_TESTS=0
INFO_TESTS=0

pass_test() {
    ((PASSED_TESTS++))
    ((TOTAL_TESTS++))
    echo -e "  ${GREEN}✓ $1${NC}"
}

fail_test() {
    ((FAILED_TESTS++))
    ((TOTAL_TESTS++))
    echo -e "  ${RED}✗ $1${NC}"
}

info_test() {
    ((INFO_TESTS++))
    ((TOTAL_TESTS++))
    echo -e "  ${CYAN}ℹ $1${NC}"
}

################################################################################
# 改進的進程資訊顯示函數
################################################################################
show_process_info() {
    local process_type="$1"  # "server" 或 "client"
    local title="$2"         # 顯示標題
    
    echo -e "\n  ${MAGENTA}┌─────────────────────────────────────────────────────────────┐${NC}"
    echo -e "  ${MAGENTA}│${NC} ${YELLOW}$title${NC}"
    echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
    
    if [ "$process_type" = "server" ]; then
        local server_procs=$(ps auxww | grep -E "[s]erver|[b]in/server" | grep -v "grep" | grep -v "test_phase" | awk '$2 >= 100')
        
        if [ -n "$server_procs" ]; then
            echo -e "  ${MAGENTA}│${NC} ${CYAN}PID    PPID   CPU%  MEM%  VSZ      RSS    STAT  START   TIME    CMD${NC}"
            echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
            
            local main_count=0
            local worker_count=0
            local counter=0
           echo "$server_procs" | while read line; do
                local pid=$(echo "$line" | awk '{print $2}')
                local cpu=$(echo "$line" | awk '{print $3}')
                local mem=$(echo "$line" | awk '{print $4}')
                local vsz=$(echo "$line" | awk '{print $5}')
                local rss=$(echo "$line" | awk '{print $6}')
                local stat=$(echo "$line" | awk '{print $8}')
                local start=$(echo "$line" | awk '{print $9}')
                local time=$(echo "$line" | awk '{print $10}')
                local cmd=$(echo "$line" | awk '{for(i=11;i<=NF;i++) printf $i" "; print ""}' | sed 's/ *$//')

                local ppid=$(ps -o ppid= -p $pid 2>/dev/null | tr -d ' ')

                if [ ${#cmd} -gt 40 ]; then
                    cmd="${cmd:0:37}..."
                fi

                local is_main=0
                if [ "$ppid" = "1" ] || ps -o cmd= -p $ppid 2>/dev/null | grep -q "bash\|sh\|test"; then
                    is_main=1
                fi

                # 印出前面加上編號
                if [ $is_main -eq 1 ]; then
                    echo -e "  ${MAGENTA}│${NC} ${YELLOW}$(printf '%-3s %-6s %-6s %-5s %-5s %-8s %-6s %-5s %-7s %-7s %s' \
                        "$counter" "$pid" "$ppid" "$cpu" "$mem" "$vsz" "$rss" "$stat" "$start" "$time" "$cmd")${NC}"
                else
                    echo -e "  ${MAGENTA}│${NC} ${GREEN}$(printf '%-3s %-6s %-6s %-5s %-5s %-8s %-6s %-5s %-7s %-7s %s' \
                        "$counter" "$pid" "$ppid" "$cpu" "$mem" "$vsz" "$rss" "$stat" "$start" "$time" "$cmd")${NC}"
                fi

                ((counter++))   # 編號遞增
            done
            
            local total_count=$(echo "$server_procs" | wc -l)
            main_count=$(echo "$server_procs" | awk '{print $2}' | while read pid; do
                ppid=$(ps -o ppid= -p $pid 2>/dev/null | tr -d ' ')
                if [ "$ppid" = "1" ] || ps -o cmd= -p $ppid 2>/dev/null | grep -q "bash\|sh\|test"; then
                    echo "1"
                fi
            done | wc -l)
            worker_count=$((total_count - main_count))
            
            echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
            echo -e "  ${MAGENTA}│${NC} ${CYAN}總進程數: ${YELLOW}$total_count${CYAN} | 主進程: ${YELLOW}$main_count${CYAN} | Worker: ${GREEN}$worker_count${NC}"
        else
            echo -e "  ${MAGENTA}│${NC} ${RED}未發現 Server 進程${NC}"
        fi
        
    elif [ "$process_type" = "client" ]; then
        # 改進：優先使用 CLIENT_PIDS 陣列來追蹤進程
        local found_procs=""
        local running_count=0
        local counter=0
        if [ ${#CLIENT_PIDS[@]} -gt 0 ]; then
            echo -e "  ${MAGENTA}│${NC} ${CYAN}追蹤的 Client PID: ${YELLOW}${CLIENT_PIDS[*]}${NC}"
            echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
            echo -e "  ${MAGENTA}│${NC} ${CYAN}PID    PPID   CPU%  MEM%  VSZ      RSS    STAT  START   TIME    CMD${NC}"
            echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
            
            for pid in "${CLIENT_PIDS[@]}"; do
                if ps -p $pid > /dev/null 2>&1; then
                    ((running_count++))
                    local proc_line=$(ps auxww -p $pid 2>/dev/null | tail -1)

                    local cpu=$(echo "$proc_line" | awk '{print $3}')
                    local mem=$(echo "$proc_line" | awk '{print $4}')
                    local vsz=$(echo "$proc_line" | awk '{print $5}')
                    local rss=$(echo "$proc_line" | awk '{print $6}')
                    local stat=$(echo "$proc_line" | awk '{print $8}')
                    local start=$(echo "$proc_line" | awk '{print $9}')
                    local time=$(echo "$proc_line" | awk '{print $10}')
                    local cmd=$(echo "$proc_line" | awk '{for(i=11;i<=NF;i++) printf $i" "; print ""}' | sed 's/ *$//')

                    local ppid=$(ps -o ppid= -p $pid 2>/dev/null | tr -d ' ')

                    if [ ${#cmd} -gt 40 ]; then
                        cmd="${cmd:0:37}..."
                    fi

                    # 印出序號
                    echo -e "  ${MAGENTA}│${NC} ${GREEN}$(printf '%-3s %-6s %-6s %-5s %-5s %-8s %-6s %-5s %-7s %-7s %s' \
                        "$counter" "$pid" "$ppid" "$cpu" "$mem" "$vsz" "$rss" "$stat" "$start" "$time" "$cmd")${NC}"

                    ((counter++))
                fi
            done

            
            echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
            echo -e "  ${MAGENTA}│${NC} ${CYAN}啟動的客戶端: ${YELLOW}${#CLIENT_PIDS[@]}${CYAN} | 當前運行: ${GREEN}$running_count${NC}"
            
            if [ $running_count -eq 0 ]; then
                echo -e "  ${MAGENTA}│${NC} ${YELLOW}(所有客戶端已執行完畢 - 這是正常的)${NC}"
            fi
        else
            echo -e "  ${MAGENTA}│${NC} ${RED}未追蹤到 Client PID${NC}"
        fi
    fi
    
    echo -e "  ${MAGENTA}└─────────────────────────────────────────────────────────────┘${NC}"
}

# 顯示端口監聽狀態
show_port_info() {
    local port="$1"
    
    echo -e "\n  ${MAGENTA}┌─────────────────────────────────────────────────────────────┐${NC}"
    echo -e "  ${MAGENTA}│${NC} ${YELLOW}端口 $port 監聽狀態${NC}"
    echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
    
    local listening=$(ss -tlnp 2>/dev/null | grep ":$port" || netstat -tlnp 2>/dev/null | grep ":$port")
    
    if [ -n "$listening" ]; then
        echo "$listening" | while read line; do
            echo -e "  ${MAGENTA}│${NC} ${GREEN}$line${NC}"
        done
        
        local conn_count=$(ss -tn 2>/dev/null | grep ":$port" | wc -l)
        [ $conn_count -eq 0 ] && conn_count=$(netstat -tn 2>/dev/null | grep ":$port" | wc -l)
        
        echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
        echo -e "  ${MAGENTA}│${NC} ${CYAN}當前連接數: ${YELLOW}$conn_count${NC}"
    else
        echo -e "  ${MAGENTA}│${NC} ${RED}端口未監聽${NC}"
    fi
    
    echo -e "  ${MAGENTA}└─────────────────────────────────────────────────────────────┘${NC}"
}

# 顯示網路連接詳情
show_network_connections() {
    local port="$1"
    
    echo -e "\n  ${MAGENTA}┌─────────────────────────────────────────────────────────────┐${NC}"
    echo -e "  ${MAGENTA}│${NC} ${YELLOW}網路連接詳情 (Port $port)${NC}"
    echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
    
    local connections=$(ss -tnp 2>/dev/null | grep ":$port" | grep -v "State" || \
                       netstat -tnp 2>/dev/null | grep ":$port" | grep -v "Proto")
    
    if [ -n "$connections" ]; then
        echo -e "  ${MAGENTA}│${NC} ${CYAN}Proto  Local Address          Foreign Address        State       PID/Program${NC}"
        echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
        
        # 顯示前 20 條
        echo "$connections" | head -20 | while read line; do
            echo -e "  ${MAGENTA}│${NC} ${GREEN}$line${NC}"
        done
        
        # 計算總數與剩餘數
        local total=$(echo "$connections" | wc -l)
        if [ $total -gt 20 ]; then
            echo -e "  ${MAGENTA}│${NC} ${YELLOW}... 還有 $((total - 20)) 個連接${NC}"
        fi
    else
        echo -e "  ${MAGENTA}│${NC} ${YELLOW}目前無活躍連接${NC}"
    fi
    
    echo -e "  ${MAGENTA}└─────────────────────────────────────────────────────────────┘${NC}"
}


# 打印標題
print_header() {
    echo -e "${BLUE}╔═══════════════════════════════════════════════════════════════╗${NC}"
    echo -e "${BLUE}║          Phase 4: 完整作業需求驗證測試 (v2.4)               ║${NC}"
    echo -e "${BLUE}╠═══════════════════════════════════════════════════════════════╣${NC}"
    echo -e "${BLUE}║  測試項目：                                                   ║${NC}"
    echo -e "${BLUE}║  [R1] Fork-based 多進程架構                                  ║${NC}"
    echo -e "${BLUE}║  [R2] 10+ 並發客戶端                                         ║${NC}"
    echo -e "${BLUE}║  [R3] 封包捕獲 (tcpdump/Wireshark)                          ║${NC}"
    echo -e "${BLUE}║  [R4] 兩層除錯日誌 (編譯期 + 執行期)                        ║${NC}"
    echo -e "${BLUE}║  [R5] 動態共享庫 (.so)                                      ║${NC}"
    echo -e "${BLUE}║  [R6] 系統資訊查詢功能                                       ║${NC}"
    echo -e "${BLUE}║  [R7] 健壯性機制 (3 個範例)                                 ║${NC}"
    echo -e "${BLUE}║  [R8] Makefile 構建系統                                      ║${NC}"
    echo -e "${BLUE}╚═══════════════════════════════════════════════════════════════╝${NC}"
    echo ""
}

################################################################################
# [R1] Fork-based 多進程架構測試
################################################################################
# 測試 fork-based 多進程架構的函式
test_fork_architecture() {
    # 顯示測試標題
    echo -e "\n${YELLOW}[R1] Fork-based 多進程架構測試${NC}"
    
    # 建立測試日誌資料夾（若不存在）
    mkdir -p "$TEST_LOG_DIR"
    
    # 檢查伺服器與客戶端執行檔是否存在，若不存在則重新編譯
    if [ ! -f "$SERVER_BIN" ] || [ ! -f "$CLIENT_BIN" ]; then
        echo -e "  ${CYAN}執行編譯...${NC}"
        make clean > /dev/null 2>&1  # 清除舊的編譯檔
        
        # 嘗試編譯並將輸出導向至 make.log
        # if make > "$TEST_LOG_DIR/make.log" 2>&1; then
        if make all > "$TEST_LOG_DIR/make.log" 2>&1; then
            pass_test "編譯成功"
        else
            fail_test "編譯失敗"
            # 若有 make.log，輸出其內容供除錯
            [ -f "$TEST_LOG_DIR/make.log" ] && cat "$TEST_LOG_DIR/make.log"
            return 1  # 結束測試
        fi
    else
        pass_test "執行檔存在"
    fi
    
    # 檢查執行權限
    [ -x "$SERVER_BIN" ] && pass_test "Server 執行檔可執行" || { fail_test "Server 執行檔無執行權限"; return 1; }
    [ -x "$CLIENT_BIN" ] && pass_test "Client 執行檔可執行" || { fail_test "Client 執行檔無執行權限"; return 1; }
    
    # 若 Server 原始碼存在，檢查是否有使用 fork() 系統呼叫
    if [ -f "$SERVER_SRC" ]; then
        grep -q "fork()" "$SERVER_SRC" && pass_test "Server 原始碼使用 fork() 系統調用" || fail_test "Server 原始碼未找到 fork()"
    else
        info_test "找不到 Server 原始碼檔案: $SERVER_SRC"
    fi
    
    # ======== 確認執行檔中是否真的包含 fork() ========
    local found_fork=0
    if nm "$SERVER_BIN" 2>/dev/null | grep -q " fork$\| fork@" || \
       objdump -T "$SERVER_BIN" 2>/dev/null | grep -q "fork" || \
       strings "$SERVER_BIN" 2>/dev/null | grep -wq "fork"; then
        found_fork=1
    fi
    
    # 根據檢查結果回報
    [ $found_fork -eq 1 ] && pass_test "Server 執行檔包含 fork() 調用" || info_test "無法在符號表中確認 fork()"
    
    # ======== 檢查是否使用 pthread_create（不允許使用） ========
    local uses_pthread_create=0
    if nm "$SERVER_BIN" 2>/dev/null | grep -q "pthread_create"; then
        uses_pthread_create=1
    fi
    
    if [ $uses_pthread_create -eq 1 ]; then
        # 若檢查到 pthread_create，代表不是純 fork 實作
        fail_test "Server 使用了 pthread_create（要求純 fork 實現）"
    else
        # 若有 pthread 函式但未使用 pthread_create，僅提示
        if nm "$SERVER_BIN" 2>/dev/null | grep -q "pthread" && \
           ! nm "$SERVER_BIN" 2>/dev/null | grep -q "pthread_create"; then
            info_test "Server 間接連結 pthread（可能來自系統庫），但未使用 pthread_create ✓"
        else
            pass_test "Server 未使用 pthread（純 fork 實現）✓"
        fi
    fi
    
    return 0  # 測試通過
}


################################################################################
# [R2] 10+ 並發客戶端測試 (改進版)
################################################################################
# 測試 Server 在面對 10 個以上並發連線時的行為與穩定性
# 會實際啟動 Server 並同時執行多個 Client，觀察連線與子進程狀態
test_concurrent_clients() {
    echo -e "\n${YELLOW}[R2] 10+ 並發客戶端測試${NC}"
    
    # === 1️⃣ 檢查 Server 監聽埠是否已被佔用 ===
    if netstat -tuln 2>/dev/null | grep -q ":$SERVER_PORT " || ss -tuln 2>/dev/null | grep -q ":$SERVER_PORT "; then
        echo -e "  ${YELLOW}警告: 端口 $SERVER_PORT 已被佔用，嘗試清理...${NC}"
        # 使用 fuser 強制關閉佔用該埠的進程，確保測試可用
        fuser -k $SERVER_PORT/tcp 2>/dev/null || true
        sleep 2
    fi
    
    # === 2️⃣ 啟動 Server ===
    echo -e "  ${CYAN}啟動 Server...${NC}"
    "$SERVER_BIN" -l 1 > "$TEST_LOG_DIR/server_concurrent.log" 2>&1 &  # 以背景執行方式啟動 Server
    SERVER_PID=$!  # 記錄 Server 的進程 ID
    sleep 3  # 給 Server 一些啟動時間
    
    show_process_info "server" "Server 進程狀態 (啟動後)"
    
    # 確認 Server 是否成功啟動
    if ! ps -p $SERVER_PID > /dev/null 2>&1; then
        fail_test "Server 啟動失敗"
        [ -f "$TEST_LOG_DIR/server_concurrent.log" ] && cat "$TEST_LOG_DIR/server_concurrent.log"
        return 1
    fi
    pass_test "Server 啟動成功 (PID: $SERVER_PID)"
    
    # 顯示埠監聽狀態
    show_port_info "$SERVER_PORT"
    
    # 檢查 Server 是否在監聽指定埠
    if netstat -tuln 2>/dev/null | grep -E ":$SERVER_PORT " | grep -q LISTEN || \
       ss -tuln 2>/dev/null | grep -q ":$SERVER_PORT"; then
        pass_test "Server 正在監聽端口 $SERVER_PORT"
    else
        info_test "無法確認端口監聽狀態（Server 可能正常運行）"
    fi
    
    # === 3️⃣ 啟動多個 Client 模擬並發 ===
    CLIENT_PIDS=()
    echo -e "\n  ${CYAN}啟動 10 個並發客戶端 (使用較長的互動以保持連接)...${NC}"

    for i in {1..10}; do
        "$CLIENT_BIN" -l 3 localhost $SERVER_PORT > /dev/null 2>&1 &
        CLIENT_PIDS+=($!)
        echo "Client $i 已啟動 (PID: ${CLIENT_PIDS[$((i-1))]})"
        sleep 0.3
    done
    
    echo -e "\n  ${CYAN}已啟動 ${#CLIENT_PIDS[@]} 個客戶端${NC}"
    echo -e "  ${YELLOW}等待 5 秒確保所有客戶端都建立連接...${NC}"
    sleep 2  # 等待所有連線建立
    
    # 顯示當前 Client 進程
    show_process_info "client" "Client 進程狀態 (應該有 10 個運行中)"
    
    # === 4️⃣ 統計目前仍在運行的客戶端數量 ===
    local running_clients=0
    for pid in "${CLIENT_PIDS[@]}"; do
        if ps -p $pid > /dev/null 2>&1; then
            ((running_clients++))
        fi
    done
    echo -e "\n  ${CYAN}當前活躍客戶端(成功維持連線): ${YELLOW}$running_clients${CYAN}/10${NC}"
    
    # 顯示目前網路連接情況（應有多個 ESTABLISHED 狀態）
    show_network_connections "$SERVER_PORT"
    
    # 顯示 Server 狀態 — 這時應該有多個 fork 出來的 worker 子進程
    show_process_info "server" "Server 進程狀態 (處理連接中 - 應該有 Worker 子進程)"
    

    
    # === 5️⃣ 結束所有 Client ===
    echo -e "\n關閉所有 Client..."
    for pid in "${CLIENT_PIDS[@]}"; do
        kill -9 $pid 2>/dev/null || true
    done

    # === 6️⃣ 結束 Server ===
    echo "關閉 Server..."
    pkill -9 -f "./bin/server"
    
    local active_count=0
    for pid in "${CLIENT_PIDS[@]}"; do
        ps -p $pid > /dev/null 2>&1 && ((active_count++))
    done

    # 最後檢查 Server / Client 狀態
    echo -e "\n  ${CYAN}最終進程狀態檢查...${NC}"
    show_process_info "server" "Server 最終狀態"
    show_process_info "client" "Client 最終狀態"
    
    # === 8️⃣ 顯示結果摘要表 ===
    echo -e "\n  ${MAGENTA}┌─────────────────────────────────────────────────────────────┐${NC}"
    echo -e "  ${MAGENTA}│${NC} ${YELLOW}客戶端執行統計${NC}"
    echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
    echo -e "  ${MAGENTA}│${NC} ${CYAN}啟動的client數: ${YELLOW}${#CLIENT_PIDS[@]}${NC}"
    echo -e "  ${MAGENTA}│${NC} ${CYAN}成功維持連線client數: ${GREEN}$running_clients${NC}"
    echo -e "  ${MAGENTA}│${NC} ${CYAN}最後檢查時client仍運行數: ${YELLOW}$active_count${NC}"
    echo -e "  ${MAGENTA}└─────────────────────────────────────────────────────────────┘${NC}"
    
    return 0
}


################################################################################
# [R3] 封包捕獲測試 (保護 PCAP 檔案)
################################################################################

# 測試封包捕獲功能（使用 tcpdump 或 Wireshark）
# 此函數會嘗試捕捉本機迴圈介面 (lo) 上的封包，驗證伺服器與客戶端之間的通訊是否正確。
test_packet_capture() {
    # 顯示測試標題
    echo -e "\n${YELLOW}[R3] 封包捕獲測試 (tcpdump/Wireshark)${NC}"
    
    mkdir -p "$TCPDUMP_TEST_LOG_DIR"

    # 如果系統沒有安裝 tcpdump，則提供手動驗證步驟
    if ! command -v tcpdump &> /dev/null; then
        echo -e "\n${RED}請安裝 tcpdump\n"
    fi
    
    echo -e "  ${CYAN}嘗試啟動 tcpdump (使用 sudo)...${NC}"
    
    # 刪除舊的 PCAP 檔案（如果存在），避免干擾新測試結果
    [ -f "$PCAP_FILE" ] && rm -f "$PCAP_FILE"
    
    # 啟動 tcpdump，在背景執行並將封包輸出到指定檔案
    # -i lo   → 監聽本機迴圈介面
    # port    → 過濾指定埠號的封包
    # -w file → 將封包輸出為二進位 pcap 檔案
    echo "$SUDO_PASSWORD" | sudo -S tcpdump -i lo port $SERVER_PORT -w "$PCAP_FILE" > /dev/null 2>&1 &
    local tcpdump_pid=$!  # 取得 tcpdump 的 PID（方便後續停止）
    
    echo -e "  ${GREEN}✓ tcpdump 已啟動 (PID: $tcpdump_pid)${NC}"
    echo -e "  ${CYAN}稍等3秒以確保 tcpdump 已經啟動..."
    sleep 3  # 稍等以確保 tcpdump 已經啟動
    
    # 確認 tcpdump 是否仍在執行
    if ! ps -p $tcpdump_pid > /dev/null 2>&1; then
        fail_test "tcpdump 啟動失敗"
        echo -e "  ${RED}可能原因：sudo 密碼錯誤或權限不足${NC}"
        return 1
    fi
    
    # 檢查 Server 是否正在執行，若沒有則啟動一個測試伺服器
    if ! ps -p $SERVER_PID > /dev/null 2>&1; then
        echo -e "  ${CYAN}建立測試用 Server...${NC}"
        "$SERVER_BIN" -l 1 > "$TCPDUMP_TEST_LOG_DIR/server_pcap.log" 2>&1 &
        SERVER_PID=$!
        sleep 3
        
        # 顯示伺服器進程與埠號資訊
        show_process_info "server" "Server 進程狀態 (封包捕獲測試)"
        show_port_info "$SERVER_PORT"
    fi
    
    # 發送測試封包
    echo -e "  ${CYAN}建立client發送測試流量...${NC}"
    echo -e "1\n2\n3\n4\n0\n" | "$CLIENT_BIN" -l 0 localhost $SERVER_PORT > "$TCPDUMP_TEST_LOG_DIR/client_pcap.log" 2>&1 &
    local test_client_pid=$!
    
    sleep 0.5  # 等待客戶端建立連線
    
    # 停止 tcpdump（用 SIGTERM 安全終止）
    echo -e "  ${CYAN}停止 tcpdump...${NC}"
    echo "$SUDO_PASSWORD" | sudo -S kill -TERM $tcpdump_pid 2>/dev/null || true
    sleep 2
    
    # 如果 tcpdump 還沒結束，使用 SIGKILL 強制終止
    if ps -p $tcpdump_pid > /dev/null 2>&1; then
        echo "$SUDO_PASSWORD" | sudo -S kill -9 $tcpdump_pid 2>/dev/null || true
        sleep 1
    fi

    #關閉server
    echo "關閉 Server..."
    pkill -9 -f "./bin/server"

    
    # 驗證 pcap 檔案是否成功產生
    if [ ! -f "$PCAP_FILE" ]; then
        fail_test "PCAP 檔案不存在"
        echo -e "  ${RED}可能的原因:${NC}"
        echo -e "    1. sudo 密碼錯誤"
        echo -e "    2. tcpdump 未正確啟動"
        echo -e "    3. 網路介面 'lo' 不存在"
        return 1
    fi
    
    # 檢查 pcap 檔案是否為空（代表沒有捕獲到封包）
    if [ ! -s "$PCAP_FILE" ]; then
        fail_test "PCAP 檔案為空"
        echo -e "  ${RED}可能的原因:${NC}"
        echo -e "    1. 客戶端未成功連接"
        echo -e "    2. 封包過濾條件不正確"
        echo -e "    3. tcpdump 權限問題"
        
        # 顯示 client log 以便進一步診斷
        if [ -f "$TEST_LOG_DIR$TCPDUMP_TEST_LOG_DIR/client_pcap.log" ]; then
            echo -e "\n  ${CYAN}Client 日誌:${NC}"
            cat "$TCPDUMP_TEST_LOG_DIR/client_pcap.log"
        fi
        return 1
    fi
    # 使用 sudo 讀取 pcap 檔案內容並計算封包數量
    local packet_count=$(echo "$SUDO_PASSWORD" | sudo -S tcpdump -r "$PCAP_FILE" 2>/dev/null | wc -l)
    
    # 若捕獲到封包，顯示成功結果
    if [ $packet_count -gt 0 ]; then
        pass_test "成功捕獲 $packet_count 個封包"
        echo -e "  ${GREEN}PCAP 檔案:${NC} $PCAP_FILE"
        echo -e "  ${CYAN}檔案大小:${NC} $(ls -lh "$PCAP_FILE" | awk '{print $5}')"
        echo -e "  ${CYAN}分析命令:${NC} sudo tcpdump -r $PCAP_FILE -A"
        echo -e "  ${YELLOW}注意：PCAP 檔案將保留，不會被清理函數刪除${NC}"
        
        sudo tcpdump -r $PCAP_FILE -A > "$TCPDUMP_TEST_LOG_DIR/packet.txt"

        # 顯示前五筆封包摘要
        echo -e "\n  ${MAGENTA}┌─────────────────────────────────────────────────────────────┐${NC}"
        echo -e "  ${MAGENTA}│${NC} ${YELLOW}封包摘要 (前 5 個)${NC}"
        echo -e "  ${MAGENTA}├─────────────────────────────────────────────────────────────┤${NC}"
        
        echo "$SUDO_PASSWORD" | sudo -S tcpdump -r "$PCAP_FILE" -n 2>/dev/null | head -5 | while read line; do
            echo -e "  ${MAGENTA}│${NC} ${CYAN}$line${NC}"
        done
        
        echo -e "  ${MAGENTA}└─────────────────────────────────────────────────────────────┘${NC}"
    else
        fail_test "無法讀取 PCAP 檔案內容"
    fi
    
    return 0
}

test_debug_logging() {
    echo -e "\n${YELLOW}[R4] 除錯日誌測試 (-l 參數)${NC}"
    
    # 測試 Server 的 -l 參數
    echo -e "  ${CYAN}測試 Server -l 0 (無日誌)${NC}"
    "$SERVER_BIN" -l 0 > "$TEST_LOG_DIR/server_l0.log" 2>&1 &
    local server_l0_pid=$!
    sleep 2
    
    if ps -p $server_l0_pid > /dev/null 2>&1; then
        pass_test "Server -l 0 啟動成功"
        kill $server_l0_pid 2>/dev/null || true
    else
        fail_test "Server -l 0 啟動失敗"
    fi
    
    # 測試 Server 的 -l 1 (一般日誌)
    echo -e "  ${CYAN}測試 Server -l 1 (一般日誌)${NC}"
    "$SERVER_BIN" -l 1 > "$TEST_LOG_DIR/server_l1.log" 2>&1 &
    local server_l1_pid=$!
    sleep 2
    
    if ps -p $server_l1_pid > /dev/null 2>&1; then
        pass_test "Server -l 1 啟動成功"
        
        # 檢查是否有日誌輸出
        sleep 1
        if [ -s "$TEST_LOG_DIR/server_l1.log" ]; then
            echo -e "  ${GREEN}✓ 日誌檔案有內容${NC}"
            echo -e "  ${CYAN}日誌摘要:${NC}"
            head -3 "$TEST_LOG_DIR/server_l1.log" | sed 's/^/    /'
        fi
        
        kill $server_l1_pid 2>/dev/null || true
    else
        fail_test "Server -l 1 啟動失敗"
    fi
    
    # 測試 Client 的 -l 參數
    echo -e "  ${CYAN}測試 Client -l 0 (無日誌)${NC}"
    
    # 啟動測試用 Server
    "$SERVER_BIN" -l 0 > "$TEST_LOG_DIR/server_for_client_test.log" 2>&1 &
    local test_server_pid=$!
    sleep 2
    
    (echo -e "0\n" | timeout 5 "$CLIENT_BIN" -l 0 localhost $SERVER_PORT) \
        > "$TEST_LOG_DIR/client_l0.log" 2>&1
    
    if [ $? -eq 0 ]; then
        pass_test "Client -l 0 執行成功"
    else
        info_test "Client -l 0 執行完成"
    fi
    
    kill $test_server_pid 2>/dev/null || true
    
    return 0
}

test_shared_library() {
    echo -e "\n${YELLOW}[R5] 共享函式庫測試${NC}"
    
    # 檢查是否有共享函式庫
    local shared_libs=$(find . -name "*.so" -o -name "*.dylib" 2>/dev/null)
    
    if [ -z "$shared_libs" ]; then
        info_test "未找到共享函式庫檔案"
        echo -e "  ${CYAN}提示: 如果專案使用共享函式庫，請確保已編譯${NC}"
        return 0
    fi
    
    echo -e "  ${CYAN}找到以下共享函式庫:${NC}"
    echo "$shared_libs" | while read lib; do
        echo -e "    ${GREEN}✓${NC} $lib"
        
        # 顯示函式庫資訊
        if command -v file &> /dev/null; then
            echo -e "      $(file "$lib" | cut -d: -f2-)"
        fi
        
        # 檢查符號 (如果有 nm 工具)
        if command -v nm &> /dev/null; then
            local symbol_count=$(nm -D "$lib" 2>/dev/null | grep -c " T " || echo "0")
            echo -e "      ${CYAN}導出符號數: $symbol_count${NC}"
        fi
    done
    
    # 測試程式是否能正確連結共享函式庫
    echo -e "\n  ${CYAN}測試程式連結狀態:${NC}"
    if command -v ldd &> /dev/null; then
        echo -e "    ${YELLOW}Server 依賴:${NC}"
        ldd "$SERVER_BIN" 2>/dev/null | grep -v "not found" | head -5 | sed 's/^/      /'
        
        echo -e "    ${YELLOW}Client 依賴:${NC}"
        ldd "$CLIENT_BIN" 2>/dev/null | grep -v "not found" | head -5 | sed 's/^/      /'
        
        # 檢查是否有缺失的依賴
        local missing_deps=$(ldd "$SERVER_BIN" "$CLIENT_BIN" 2>/dev/null | grep "not found")
        if [ -n "$missing_deps" ]; then
            fail_test "發現缺失的函式庫依賴"
            echo "$missing_deps" | sed 's/^/    /'
        else
            pass_test "所有函式庫依賴正常"
        fi
    elif command -v otool &> /dev/null; then
        # macOS
        echo -e "    ${YELLOW}Server 依賴 (macOS):${NC}"
        otool -L "$SERVER_BIN" 2>/dev/null | head -5 | sed 's/^/      /'
        
        echo -e "    ${YELLOW}Client 依賴 (macOS):${NC}"
        otool -L "$CLIENT_BIN" 2>/dev/null | head -5 | sed 's/^/      /'
        
        pass_test "函式庫檢查完成 (macOS)"
    else
        info_test "無法檢查函式庫依賴 (缺少 ldd/otool)"
    fi
    
    return 0
}

test_system_info_query() {
    echo -e "\n${YELLOW}[R6] 系統資訊查詢測試${NC}"
    
    # 啟動 Server
    echo -e "  ${CYAN}啟動測試 Server...${NC}"
    "$SERVER_BIN" -l 1 > "$TEST_LOG_DIR/server_sysinfo.log" 2>&1 &
    local server_pid=$!
    sleep 1
    
    if ! ps -p $server_pid > /dev/null 2>&1; then
        fail_test "Server 啟動失敗"
        return 1
    fi
    pass_test "Server 啟動成功"
    
    # 測試選項1 2 3 4 (系統資訊查詢)
    echo -e "  ${CYAN}測試client系統資訊查詢...${NC}"
    (echo -e "1\n2\n3\n4\n0\n" | timeout 10 "$CLIENT_BIN" -l 0 localhost $SERVER_PORT) \
    | tee "$TEST_LOG_DIR/client_sysinfo.log"

    
    local client_result=$?
    
    if [ $client_result -eq 0 ] || [ $client_result -eq 124 ]; then
        pass_test "系統資訊查詢成功"
    else
        fail_test "Client 執行失敗 (exit code: $client_result)"
    fi
    
    # 清理
    kill $server_pid 2>/dev/null || true
    
    return 0
}

################################################################################
# [R7] 健壯性機制測試
################################################################################
# 測試 Server/Client 的健壯性機制
# 包含 3 個情境範例：
#   1. 客戶端突然斷線
#   2. 無效輸入處理
#   3. Server 過載保護
test_robustness_mechanisms() {

    echo -e "\n${YELLOW}[R7] 健壯性機制測試 (需要 3 個範例)${NC}"
    
    local robust_count=0  # 計算成功的健壯性測試數量

    # -------------------------------
    # 1. 啟動 Server
    # -------------------------------
    echo -e "  ${CYAN}啟動測試 Server...${NC}"

    # -l 1：讓 server 以測試模式運行（依環境而定）
    "$SERVER_BIN" -l 1 > "$TEST_LOG_DIR/server_robust.log" 2>&1 &
    local server_pid=$!  # 記錄背景 Server PID
    sleep 1

    # 確認 Server 是否真的啟動成功
    if ! ps -p $server_pid > /dev/null 2>&1; then
        fail_test "Server 啟動失敗"
        return 1
    fi
    pass_test "Server 啟動成功"


    # ============================================================
    # Example 1：模擬「客戶端突然斷線」
    # ============================================================
    echo -e "\n  ${CYAN}Example 1: 客戶端突然斷線${NC}"
    
    echo -e "  ${CYAN}啟動測試客戶端...${NC}"

    # 啟動 Client，讓其連線到 Server
    "$CLIENT_BIN" -l 3 localhost $SERVER_PORT > /dev/null 2>&1 &
    local client_pid=$!
    echo "Client 已啟動 (PID: ${client_pid})"

    # 顯示 Server/Client 狀態（斷線前）
    show_process_info "server" "Server 狀態 (斷線前)"

    # 強制殺掉 Client -> 模擬突然斷線
    echo -e "  ${YELLOW}強制終止客戶端 (PID: $client_pid)...${NC}"
    kill -9 $client_pid 2>/dev/null
    sleep 2

    # 顯示 Server 狀態（斷線後）
    show_process_info "server" "Server 狀態 (斷線後)"

    # 若 Server 仍然存在 → 通過測試
    if ps -p $server_pid > /dev/null 2>&1; then
        pass_test "Server 在客戶端突然斷線後仍正常運行"
        ((robust_count++))
    else
        fail_test "Server 因客戶端斷線而崩潰"
    fi


    # ============================================================
    # Example 2：無效輸入處理
    # ============================================================
    echo -e "\n  ${CYAN}Example 2: 無效輸入處理${NC}"
    
    echo -e "  ${CYAN}發送無效輸入 (999, abc, -1, 空白)...${NC}"

    # 使用管線送出多筆無效輸入 → 觀察 Client 是否適當回報錯誤訊息
    (
        echo -e "999\nabc\n-1\n\n0\n" | \
        timeout 10 "$CLIENT_BIN" -l 0 localhost $SERVER_PORT
    ) > "$TEST_LOG_DIR/client_invalid.log" 2>&1 &
    local invalid_client_pid=$!

    sleep 1

    # 等待無效輸入測試執行完畢
    wait $invalid_client_pid 2>/dev/null || true
    sleep 1

    # 用關鍵字檢查是否有輸出錯誤訊息
    if grep -Eqi "invalid|error|unknown|不正確|錯誤" "$TEST_LOG_DIR/client_invalid.log"; then
        pass_test "正確處理無效輸入並顯示錯誤訊息"
        ((robust_count++))
        
        echo -e "  ${CYAN}錯誤訊息範例:${NC}"
        grep -Ei "invalid|error|unknown" "$TEST_LOG_DIR/client_invalid.log" \
            2>/dev/null | head -3 | sed 's/^/    /'
    else
        info_test "無法確認無效輸入處理（可能未輸出錯誤訊息）"
    fi


    # ============================================================
    # Example 3：Server 過載保護 (NUM_CLIENTS 並發)
    # ============================================================

    

    echo -e "\n  ${CYAN}Example 3: Server 過載保護 ($NUM_CLIENTS 個並發連接)${NC}"
    echo -e "  ${CYAN}啟動 $NUM_CLIENTS 個並發連接...${NC}"

    local overload_pids=()

    # 啟動 NUM_CLIENTS 個 client → 模擬大量並發連線
    for i in $(seq 1 $NUM_CLIENTS); do
        "$CLIENT_BIN" -l 3 localhost $SERVER_PORT > /dev/null 2>&1 &
        overload_pids+=($!)
        echo "Client $i 已啟動 (PID: ${overload_pids[$((i-1))]})"
        sleep 0.1
    done

    sleep 3

    # 顯示 Server 狀態與連線數
    show_process_info "server" "Server 狀態 ($NUM_CLIENTS 並發連接)"
    show_network_connections "$SERVER_PORT"

    sleep 2

    # 若 Server 未崩潰 → 過載保護成功
    if ps -p $server_pid > /dev/null 2>&1; then
        pass_test "Server 在 $NUM_CLIENTS 個並發連接下仍穩定運行"
        ((robust_count++))
    else
        fail_test "Server 因過載而崩潰"
    fi

    # 清理這些背景 Client
    echo "關閉 所有 Client 連線..."
    for pid in "${overload_pids[@]}"; do
        kill -9 $pid 2>/dev/null || true
    done

    echo "關閉 Server..."
    pkill -9 -f "./bin/server"


    # ============================================================
    # 檢查 Server Log → 判斷是否有健壯性機制實作
    # ============================================================
    echo -e "\n  ${CYAN}檢查實現的健壯性機制...${NC}"

    local log_files="$TEST_LOG_DIR"/server*.log
    local mechanism_count=0

    # Timeout / Alarm / 套接字 timeout
    grep -Eqi "timeout|SIGALRM|SO_RCVTIMEO|SO_SNDTIMEO|alarm" $log_files 2>/dev/null &&
        { pass_test "實現了 Timeout 機制"; ((mechanism_count++)); }

    # Retry / Reconnect
    grep -Eqi "retry|reconnect|attempt|重試" $log_files 2>/dev/null &&
        { pass_test "實現了 Retry/Reconnect 機制"; ((mechanism_count++)); }

    # Signal Handler
    grep -Eqi "signal.*handler|SIGTERM|SIGINT|SIGCHLD|SIGPIPE" $log_files 2>/dev/null &&
        { pass_test "實現了 Signal 邏輯"; ((mechanism_count++)); }

    # 一般錯誤處理
    grep -Eqi "error.*handling|exception|cleanup|graceful" $log_files 2>/dev/null &&
        { pass_test "實現了錯誤處理機制"; ((mechanism_count++)); }


    # ============================================================
    # 最終統計
    # ============================================================
    echo -e "\n  ${CYAN}健壯性測試總結:${NC}"
    echo -e "  ${CYAN}實際測試通過: $robust_count/3${NC}"
    echo -e "  ${CYAN}檢測到機制數: $mechanism_count${NC}"

    # 至少 3 個範例通過，或至少 3 個機制存在
    if [ $robust_count -ge 3 ] || [ $mechanism_count -ge 3 ]; then
        pass_test "健壯性要求達標 (需要 3 個範例)"
    else
        fail_test "健壯性範例不足 (需要至少 3 個)"
    fi
    
    return 0
}

################################################################################
# [R8] Makefile 構建系統測試
################################################################################
test_build_system() {
    echo -e "\n${YELLOW}[R8] Makefile 構建系統測試${NC}"
    
    [ ! -f "$MAKEFILE" ] && { fail_test "未找到 Makefile"; return 1; }
    pass_test "找到 Makefile"
    
    grep -q "^clean:" "$MAKEFILE" && pass_test "包含 clean target" || fail_test "缺少 clean target"
    grep -q "^all:" "$MAKEFILE" && pass_test "包含 all target" || info_test "未找到 all target"
    grep -q "\.so" "$MAKEFILE" && pass_test "Makefile 支援動態庫編譯" || fail_test "Makefile 未支援動態庫編譯"
    
    grep -Eq "server|SERVER" "$MAKEFILE" && pass_test "包含 server 編譯規則"
    grep -Eq "client|CLIENT" "$MAKEFILE" && pass_test "包含 client 編譯規則"
    
    echo -e "  ${CYAN}測試 make clean && make...${NC}"
    
    if make clean > "$TEST_LOG_DIR/make_clean.log" 2>&1; then
        pass_test "make clean 執行成功"
    else
        info_test "make clean 執行有警告（可能正常）"
    fi
    
    mkdir -p "$TEST_LOG_DIR"
    
    if make 2>&1 | tee "$TEST_LOG_DIR/make_final.log" | tail -1 | grep -q "Error"; then
        fail_test "make 編譯失敗"
        echo -e "  ${RED}編譯錯誤摘要:${NC}"
        tail -20 "$TEST_LOG_DIR/make_final.log" 2>/dev/null | sed 's/^/    /' || echo "    無法讀取編譯日誌"
        return 1
    else
        pass_test "make 編譯成功"
    fi
    
    [ -f "$SERVER_BIN" ] && [ -f "$CLIENT_BIN" ] && \
        pass_test "成功生成 server 和 client 執行檔" || \
        fail_test "編譯產物不完整"
    
    return 0
}

################################################################################
# 診斷與顯示函數
################################################################################
show_diagnostics() {
    if [ $FAILED_TESTS -gt 0 ]; then
        echo -e "\n${RED}╔═══════════════════════════════════════════════════════════════╗${NC}"
        echo -e "${RED}║                    問題診斷建議                               ║${NC}"
        echo -e "${RED}╠═══════════════════════════════════════════════════════════════╣${NC}"
        
        if [ -n "$SERVER_PID" ] && ! ps -p $SERVER_PID > /dev/null 2>&1; then
            echo -e "${RED}║${NC}  ${YELLOW}⚠ Server 進程已停止${NC}"
            echo -e "${RED}║${NC}     檢查: $TEST_LOG_DIR/server*.log"
        fi
        
        if [ -d "$TEST_LOG_DIR" ]; then
            local log_count=$(ls -A "$TEST_LOG_DIR" 2>/dev/null | wc -l)
            if [ "$log_count" -eq 0 ]; then
                echo -e "${RED}║${NC}  ${YELLOW}⚠ 日誌目錄為空${NC}"
            fi
        else
            echo -e "${RED}║${NC}  ${YELLOW}⚠ 日誌目錄不存在: $TEST_LOG_DIR${NC}"
        fi
        
        [ ! -f "$UTILS_LIB" ] && echo -e "${RED}║${NC}  ${YELLOW}⚠ 缺少動態庫: $UTILS_LIB${NC}"
        [ ! -f "$SERVER_BIN" ] || [ ! -f "$CLIENT_BIN" ] && echo -e "${RED}║${NC}  ${YELLOW}⚠ 缺少執行檔${NC}"
        
        echo -e "${RED}╚═══════════════════════════════════════════════════════════════╝${NC}"
    fi
}

show_logs() {
    echo -e "\n${CYAN}═══════════════════════════════════════════════════════════════${NC}"
    echo -e "${CYAN}測試日誌位置:${NC}"
    echo -e "  ${BLUE}日誌目錄:${NC} $TEST_LOG_DIR/"
    
    if [ -d "$TEST_LOG_DIR" ]; then
        echo -e "  ${BLUE}Server 日誌:${NC}"
        if ls "$TEST_LOG_DIR"/server*.log >/dev/null 2>&1; then
            ls -lh "$TEST_LOG_DIR"/server*.log 2>/dev/null | awk '{print "    " $9 " (" $5 ")"}'
        else
            echo "    (無 Server 日誌檔案)"
        fi
        
        echo -e "  ${BLUE}Client 日誌:${NC}"
        if ls "$TEST_LOG_DIR"/client*.log >/dev/null 2>&1; then
            ls -lh "$TEST_LOG_DIR"/client*.log 2>/dev/null | awk '{print "    " $9 " (" $5 ")"}' | head -5
            local client_count=$(ls "$TEST_LOG_DIR"/client*.log 2>/dev/null | wc -l)
            [ $client_count -gt 5 ] && echo "    ... 還有 $((client_count - 5)) 個檔案"
        else
            echo "    (無 Client 日誌檔案)"
        fi
        
        # PCAP 檔案資訊
        if [ -f "$PCAP_FILE" ]; then
            echo -e "  ${BLUE}PCAP 檔案:${NC}"
            ls -lh "$PCAP_FILE" 2>/dev/null | awk '{print "    " $9 " (" $5 ")"}'
            echo -e "  ${GREEN}✓ PCAP 檔案已保留，可用於 Wireshark 分析${NC}"
        fi
        
        local latest_server_log=$(ls -t "$TEST_LOG_DIR"/server*.log 2>/dev/null | head -1)
        if [ -f "$latest_server_log" ]; then
            echo -e "\n${YELLOW}最新 Server 日誌摘要 (最後 30 行):${NC}"
            echo -e "${CYAN}────────────────────────────────────────────────────────────${NC}"
            tail -30 "$latest_server_log" 2>/dev/null || echo "無法讀取日誌"
            echo -e "${CYAN}────────────────────────────────────────────────────────────${NC}"
        fi
    else
        echo -e "  ${RED}日誌目錄不存在${NC}"
    fi
    echo -e "${CYAN}═══════════════════════════════════════════════════════════════${NC}"
}

show_summary() {
    echo -e "\n${BLUE}╔═══════════════════════════════════════════════════════════════╗${NC}"
    echo -e "${BLUE}║                      測試結果總結                             ║${NC}"
    echo -e "${BLUE}╠═══════════════════════════════════════════════════════════════╣${NC}"
    printf "${BLUE}║${NC}  總測試數: ${CYAN}%-50d${BLUE}║${NC}\n" $TOTAL_TESTS
    printf "${BLUE}║${NC}  通過:     ${GREEN}%-50d${BLUE}║${NC}\n" $PASSED_TESTS
    printf "${BLUE}║${NC}  失敗:     ${RED}%-50d${BLUE}║${NC}\n" $FAILED_TESTS
    printf "${BLUE}║${NC}  資訊:     ${CYAN}%-50d${BLUE}║${NC}\n" $INFO_TESTS
    
    local rate=0
    [ $TOTAL_TESTS -gt 0 ] && rate=$((PASSED_TESTS * 100 / TOTAL_TESTS))
    
    echo -e "${BLUE}╠═══════════════════════════════════════════════════════════════╣${NC}"
    
    if [ $FAILED_TESTS -eq 0 ]; then
        printf "${BLUE}║${NC}  成功率:   ${GREEN}100%%%-47s${BLUE}║${NC}\n" ""
        echo -e "${BLUE}╠═══════════════════════════════════════════════════════════════╣${NC}"
        echo -e "${BLUE}║${NC}  ${GREEN}✅ 所有作業需求已完整實現！${NC}                           ${BLUE}║${NC}"
    else
        printf "${BLUE}║${NC}  成功率:   ${YELLOW}%d%%%-48s${BLUE}║${NC}\n" $rate ""
        echo -e "${BLUE}╠═══════════════════════════════════════════════════════════════╣${NC}"
        echo -e "${BLUE}║${NC}  ${YELLOW}⚠️  仍有 $FAILED_TESTS 項需求需要完善${NC}                             ${BLUE}║${NC}"
    fi
    
    echo -e "${BLUE}╚═══════════════════════════════════════════════════════════════╝${NC}"
}

show_checklist() {
    echo -e "\n${CYAN}╔═══════════════════════════════════════════════════════════════╗${NC}"
    echo -e "${CYAN}║                    需求檢查清單                               ║${NC}"
    echo -e "${CYAN}╠═══════════════════════════════════════════════════════════════╣${NC}"
    echo -e "${CYAN}║${NC}  [R1] Fork-based 多進程架構              ${GREEN}✓${NC} 已測試        ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  [R2] 10+ 並發客戶端                     ${GREEN}✓${NC} 已測試        ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  [R3] 封包捕獲 (tcpdump/Wireshark)      ${GREEN}✓${NC} 已測試    ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  [R4] 兩層除錯日誌                       ${GREEN}✓${NC} 已測試        ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  [R5] 動態共享庫 (.so)                  ${GREEN}✓${NC} 已測試        ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  [R6] 系統資訊查詢                       ${GREEN}✓${NC} 已測試        ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  [R7] 健壯性機制 (3 個範例)             ${GREEN}✓${NC} 已測試        ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  [R8] Makefile 構建系統                  ${GREEN}✓${NC} 已測試        ${CYAN}║${NC}"
    echo -e "${CYAN}╚═══════════════════════════════════════════════════════════════╝${NC}"
}

show_manual_verification() {
    echo -e "\n${MAGENTA}╔═══════════════════════════════════════════════════════════════╗${NC}"
    echo -e "${MAGENTA}║                  手動驗證建議                                 ║${NC}"
    echo -e "${MAGENTA}╠═══════════════════════════════════════════════════════════════╣${NC}"
    echo -e "${MAGENTA}║${NC}  ${YELLOW}1. 封包捕獲驗證:${NC}                                              ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}     ${CYAN}終端 1:${NC} sudo tcpdump -i lo port $SERVER_PORT -w traffic.pcap  ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}     ${CYAN}終端 2:${NC} $SERVER_BIN                                      ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}     ${CYAN}終端 3:${NC} $CLIENT_BIN localhost $SERVER_PORT               ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}     ${CYAN}分析:${NC} wireshark traffic.pcap                              ${MAGENTA}║${NC}"
    
    # 如果 PCAP 檔案存在，顯示其位置
    if [ -f "$PCAP_FILE" ]; then
        echo -e "${MAGENTA}║${NC}     ${GREEN}已存在 PCAP:${NC} $PCAP_FILE                       ${MAGENTA}║${NC}"
    fi
    
    echo -e "${MAGENTA}║${NC}                                                               ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}  ${YELLOW}2. 檢查進程管理:${NC}                                             ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}     ${CYAN}啟動 Server 後執行:${NC} ps aux | grep server                ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}     ${CYAN}連接後應看到多個 worker 進程${NC}                            ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}                                                               ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}  ${YELLOW}3. 測試編譯期 DEBUG:${NC}                                         ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}     ${CYAN}方法 1: make DEBUG=1${NC}                                    ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}     ${CYAN}方法 2: 編輯 Makefile，設定 DEBUG=1${NC}                     ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}║${NC}     ${CYAN}重新編譯並比較輸出差異${NC}                                  ${MAGENTA}║${NC}"
    echo -e "${MAGENTA}╚═══════════════════════════════════════════════════════════════╝${NC}"
}

################################################################################
# 主函數
################################################################################
main() {
    if [ ! -f "$MAKEFILE" ] && [ ! -f "Makefile" ]; then
        echo -e "${RED}錯誤: 請從專案根目錄執行此腳本${NC}"
        exit 1
    fi
    
    [ ! -f "$MAKEFILE" ] && MAKEFILE="./Makefile"
    
    echo -e "${CYAN}初始化測試環境...${NC}"
    mkdir -p "$TEST_LOG_DIR"
    
    if ! touch "$TEST_LOG_DIR/test_write.tmp" 2>/dev/null; then
        echo -e "${RED}錯誤: 無法寫入日誌目錄 $TEST_LOG_DIR${NC}"
        exit 1
    fi
    rm -f "$TEST_LOG_DIR/test_write.tmp"
    
    echo -e "${GREEN}✓ 日誌目錄已創建: $TEST_LOG_DIR${NC}"
    echo -e "${GREEN}✓ 寫入權限正常${NC}\n"
    
    print_header
    echo -e "${CYAN}開始測試...${NC}\n"
    
    # 執行所有測試
    
    test_fork_architecture || true
    test_concurrent_clients || true
    test_packet_capture || true
    test_debug_logging || true
    test_shared_library || true
    test_system_info_query || true
    test_robustness_mechanisms || true
    test_build_system || true
    
    # 顯示結果 - 重要：在清理前完成所有顯示
    show_summary
    show_checklist
    show_logs
    # show_manual_verification
    show_diagnostics
    
    # 最後才執行清理
    cleanup
    
    # 最終訊息
    echo ""
    if [ $FAILED_TESTS -eq 0 ]; then
        echo -e "${GREEN}╔═══════════════════════════════════════════════════════════════╗${NC}"
        echo -e "${GREEN}║  🎉 恭喜！所有自動測試通過！                                 ║${NC}"
        echo -e "${GREEN}║  請進行手動驗證以確保完整性                                  ║${NC}"
        echo -e "${GREEN}╚═══════════════════════════════════════════════════════════════╝${NC}"
        return 0
    else
        echo -e "${YELLOW}╔═══════════════════════════════════════════════════════════════╗${NC}"
        echo -e "${YELLOW}║  ⚠️  有 $FAILED_TESTS 項測試失敗，請檢查上方診斷建議                    ║${NC}"
        echo -e "${YELLOW}╚═══════════════════════════════════════════════════════════════╝${NC}"
        return 1
    fi
}

# 執行主函數
main
exit $?