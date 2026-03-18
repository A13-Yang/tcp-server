#include "sysinfo.h"
#include "logger.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/utsname.h>
#include <sys/sysinfo.h>
#include <sys/statvfs.h>

/* Get system information */
int get_system_info(char *buffer, size_t size) {
    if (!buffer || size == 0) {
        LOG_ERROR("Invalid buffer");
        return -1;
    }
    
    struct utsname uts;
    struct sysinfo si;
    
    if (uname(&uts) < 0) {
        LOG_ERROR("uname() failed");
        return -1;
    }
    
    if (sysinfo(&si) < 0) {
        LOG_ERROR("sysinfo() failed");
        return -1;
    }
    
    /* Calculate uptime */
    long uptime_days = si.uptime / 86400;
    long uptime_hours = (si.uptime % 86400) / 3600;
    long uptime_mins = (si.uptime % 3600) / 60;
    
    snprintf(buffer, size,
        "╔════════════════════════════════════════╗\n"
        "║         System Information             ║\n"
        "╠════════════════════════════════════════╣\n"
        "║ OS:          %-25s ║\n"
        "║ Hostname:    %-25s ║\n"
        "║ Kernel:      %-25s ║\n"
        "║ Architecture: %-24s ║\n"
        "║ Uptime:      %ld days %02ld:%02ld:%02ld        ║\n"
        "║ Processes:   %-25d ║\n"
        "╚════════════════════════════════════════╝",
        uts.sysname,
        uts.nodename,
        uts.release,
        uts.machine,
        uptime_days, uptime_hours, uptime_mins, si.uptime % 60,
        si.procs
    );
    
    LOG_DEBUG("System info retrieved successfully");
    return 0;
}

/* Get CPU usage */
int get_cpu_usage(char *buffer, size_t size) {
    if (!buffer || size == 0) {
        LOG_ERROR("Invalid buffer");
        return -1;
    }
    
    FILE *fp = fopen("/proc/stat", "r");
    if (!fp) {
        LOG_ERROR("Failed to open /proc/stat");
        return -1;
    }
    
    unsigned long user, nice, system, idle;
    unsigned long iowait, irq, softirq, steal;
    
    if (fscanf(fp, "cpu %lu %lu %lu %lu %lu %lu %lu %lu",
               &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal) < 4) {
        LOG_ERROR("Failed to parse /proc/stat");
        fclose(fp);
        return -1;
    }
    fclose(fp);
    
    unsigned long total = user + nice + system + idle + iowait + irq + softirq + steal;
    unsigned long used = user + nice + system;
    double usage = total > 0 ? (double)used / total * 100.0 : 0.0;
    
    snprintf(buffer, size,
        "╔════════════════════════════════════════╗\n"
        "║          CPU Usage Statistics          ║\n"
        "╠════════════════════════════════════════╣\n"
        "║ User:        %-10lu (%-5.1f%%)        ║\n"
        "║ Nice:        %-10lu (%-5.1f%%)        ║\n"
        "║ System:      %-10lu (%-5.1f%%)        ║\n"
        "║ Idle:        %-10lu (%-5.1f%%)        ║\n"
        "║ IOWait:      %-10lu (%-5.1f%%)        ║\n"
        "╠════════════════════════════════════════╣\n"
        "║ Total Usage: %.1f%%                     ║\n"
        "╚════════════════════════════════════════╝",
        user, total > 0 ? (double)user / total * 100.0 : 0.0,
        nice, total > 0 ? (double)nice / total * 100.0 : 0.0,
        system, total > 0 ? (double)system / total * 100.0 : 0.0,
        idle, total > 0 ? (double)idle / total * 100.0 : 0.0,
        iowait, total > 0 ? (double)iowait / total * 100.0 : 0.0,
        usage
    );
    
    LOG_DEBUG("CPU usage retrieved: %.1f%%", usage);
    return 0;
}

/* Get memory information */
int get_memory_info(char *buffer, size_t size) {
    if (!buffer || size == 0) {
        LOG_ERROR("Invalid buffer");
        return -1;
    }
    
    struct sysinfo si;
    
    if (sysinfo(&si) < 0) {
        LOG_ERROR("sysinfo() failed");
        return -1;
    }
    
    /* Convert to MB */
    unsigned long total_mb = si.totalram / (1024 * 1024);
    unsigned long free_mb = si.freeram / (1024 * 1024);
    unsigned long used_mb = total_mb - free_mb;
    unsigned long buffers_mb = si.bufferram / (1024 * 1024);
    unsigned long shared_mb = si.sharedram / (1024 * 1024);
    
    double usage = total_mb > 0 ? (double)used_mb / total_mb * 100.0 : 0.0;
    
    snprintf(buffer, size,
        "╔════════════════════════════════════════╗\n"
        "║        Memory Information (MB)         ║\n"
        "╠════════════════════════════════════════╣\n"
        "║ Total:       %-10lu MB              ║\n"
        "║ Used:        %-10lu MB              ║\n"
        "║ Free:        %-10lu MB              ║\n"
        "║ Shared:      %-10lu MB              ║\n"
        "║ Buffers:     %-10lu MB              ║\n"
        "╠════════════════════════════════════════╣\n"
        "║ Usage:       %.1f%%                     ║\n"
        "╚════════════════════════════════════════╝",
        total_mb,
        used_mb,
        free_mb,
        shared_mb,
        buffers_mb,
        usage
    );
    
    LOG_DEBUG("Memory info retrieved: %lu MB used / %lu MB total (%.1f%%)", 
              used_mb, total_mb, usage);
    return 0;
}

/* Get disk information */
int get_disk_info(char *buffer, size_t size) {
    if (!buffer || size == 0) {
        LOG_ERROR("Invalid buffer");
        return -1;
    }
    
    struct statvfs stat;
    
    if (statvfs("/", &stat) < 0) {
        LOG_ERROR("statvfs() failed");
        return -1;
    }
    
    /* Convert to GB */
    unsigned long total_gb = (stat.f_blocks * stat.f_frsize) / (1024 * 1024 * 1024);
    unsigned long free_gb = (stat.f_bfree * stat.f_frsize) / (1024 * 1024 * 1024);
    unsigned long avail_gb = (stat.f_bavail * stat.f_frsize) / (1024 * 1024 * 1024);
    unsigned long used_gb = total_gb - free_gb;
    
    double usage = total_gb > 0 ? (double)used_gb / total_gb * 100.0 : 0.0;
    
    snprintf(buffer, size,
        "╔════════════════════════════════════════╗\n"
        "║       Disk Information (/) GB          ║\n"
        "╠════════════════════════════════════════╣\n"
        "║ Total:       %-10lu GB              ║\n"
        "║ Used:        %-10lu GB              ║\n"
        "║ Free:        %-10lu GB              ║\n"
        "║ Available:   %-10lu GB              ║\n"
        "╠════════════════════════════════════════╣\n"
        "║ Usage:       %.1f%%                     ║\n"
        "╚════════════════════════════════════════╝",
        total_gb,
        used_gb,
        free_gb,
        avail_gb,
        usage
    );
    
    LOG_DEBUG("Disk info retrieved: %lu GB used / %lu GB total (%.1f%%)",
              used_gb, total_gb, usage);
    return 0;
}