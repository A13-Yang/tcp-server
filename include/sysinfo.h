#ifndef SYSINFO_H
#define SYSINFO_H

#include <stddef.h>

/* System Information Functions */

/**
 * Get system information (OS, hostname, kernel, uptime, etc.)
 * @param buffer Output buffer
 * @param size Buffer size
 * @return 0 on success, -1 on error
 */
int get_system_info(char *buffer, size_t size);

/**
 * Get CPU usage information
 * @param buffer Output buffer
 * @param size Buffer size
 * @return 0 on success, -1 on error
 */
int get_cpu_usage(char *buffer, size_t size);

/**
 * Get memory information
 * @param buffer Output buffer
 * @param size Buffer size
 * @return 0 on success, -1 on error
 */
int get_memory_info(char *buffer, size_t size);

/**
 * Get disk information
 * @param buffer Output buffer
 * @param size Buffer size
 * @return 0 on success, -1 on error
 */
int get_disk_info(char *buffer, size_t size);

#endif /* SYSINFO_H */