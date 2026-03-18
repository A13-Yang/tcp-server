#include "logger.h"
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h> // for fileno(), isatty()

/* Logger state */
static struct {
    LogLevel runtime_level;
    FILE *log_file;
    int use_color;
    int initialized;
} g_logger = {
    .runtime_level = LOG_LEVEL_INFO,
    .log_file = NULL,
    .use_color = 1,
    .initialized = 0
};

/* Log level names */
static const char* level_names[] = {
    "TRACE", "DEBUG", "INFO", "WARN", "ERROR", "FATAL"
};

/* ANSI color codes */
static const char* level_colors[] = {
    "\x1b[36m",  // TRACE: Cyan
    "\x1b[34m",  // DEBUG: Blue
    "\x1b[32m",  // INFO: Green
    "\x1b[33m",  // WARN: Yellow
    "\x1b[31m",  // ERROR: Red
    "\x1b[35m"   // FATAL: Magenta
};

static const char* color_reset = "\x1b[0m";

/* Initialize logger */
int logger_init(const char *log_file, LogLevel level) {
    if (g_logger.initialized) {
        return 0;
    }
    
    g_logger.runtime_level = level;
    
    /* Open log file if specified */
    if (log_file && strlen(log_file) > 0) {
        g_logger.log_file = fopen(log_file, "a");
        if (!g_logger.log_file) {
            fprintf(stderr, "Failed to open log file: %s\n", log_file);
            return -1;
        }
        g_logger.use_color = 0; /* No color in file */
    } else {
        g_logger.log_file = stdout;
        /* Check if stdout is a terminal for color support */
        g_logger.use_color = isatty(fileno(stdout));
    }
    
    g_logger.initialized = 1;
    
    return 0;
}

/* Cleanup logger */
void logger_cleanup(void) {
    if (!g_logger.initialized) return;
    
    if (g_logger.log_file && g_logger.log_file != stdout) {
        fclose(g_logger.log_file);
    }
    
    g_logger.initialized = 0;
}

/* Set runtime log level */
int logger_set_level(LogLevel level) {
    if (level < LOG_LEVEL_TRACE || level > LOG_LEVEL_NONE) {
        return -1;
    }
    
    g_logger.runtime_level = level;
    return 0;
}

/* Get current log level */
LogLevel logger_get_level(void) {
    return g_logger.runtime_level;
}

/* Log a message */
void logger_log(LogLevel level, const char *file, int line,
                const char *func, const char *fmt, ...) {
    /* Check if initialized */
    if (!g_logger.initialized) {
        logger_init(NULL, LOG_LEVEL_INFO);
    }
    
    /* Check runtime level */
    if (level < g_logger.runtime_level) {
        return;
    }
    
    FILE *output = g_logger.log_file ? g_logger.log_file : stdout;
    
    /* Get timestamp */
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_buf[64];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
    
    /* Print timestamp */
    fprintf(output, "[%s] ", time_buf);
    
    /* Print level with color */
    if (g_logger.use_color) {
        fprintf(output, "%s[%s]%s ", level_colors[level], 
                level_names[level], color_reset);
    } else {
        fprintf(output, "[%s] ", level_names[level]);
    }
    
    /* Print location for DEBUG and below */
    if (level <= LOG_LEVEL_DEBUG) {
        fprintf(output, "[%s:%d:%s] ", file, line, func);
    }
    
    /* Print message */
    va_list args;
    va_start(args, fmt);
    vfprintf(output, fmt, args);
    va_end(args);
    
    fprintf(output, "\n");
    fflush(output);
}