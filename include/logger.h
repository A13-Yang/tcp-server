#ifndef LOGGER_H
#define LOGGER_H

#include <stdio.h>

/* Log Levels */
typedef enum {
    LOG_LEVEL_TRACE = 0,
    LOG_LEVEL_DEBUG = 1,
    LOG_LEVEL_INFO = 2,
    LOG_LEVEL_WARN = 3,
    LOG_LEVEL_ERROR = 4,
    LOG_LEVEL_FATAL = 5,
    LOG_LEVEL_NONE = 6
} LogLevel;

/* Compile-time log level control */
#ifdef ENABLE_DEBUG
    #define COMPILE_TIME_LOG_LEVEL LOG_LEVEL_TRACE
#else
    #define COMPILE_TIME_LOG_LEVEL LOG_LEVEL_INFO
#endif

/* Logger Functions */
int logger_init(const char *log_file, LogLevel level);
void logger_cleanup(void);
int logger_set_level(LogLevel level);
LogLevel logger_get_level(void);
void logger_log(LogLevel level, const char *file, int line, 
                const char *func, const char *fmt, ...);

/* Logging Macros */
#define LOG_TRACE(...) \
    do { \
        if (COMPILE_TIME_LOG_LEVEL <= LOG_LEVEL_TRACE) { \
            logger_log(LOG_LEVEL_TRACE, __FILE__, __LINE__, __func__, __VA_ARGS__); \
        } \
    } while(0)

#define LOG_DEBUG(...) \
    do { \
        if (COMPILE_TIME_LOG_LEVEL <= LOG_LEVEL_DEBUG) { \
            logger_log(LOG_LEVEL_DEBUG, __FILE__, __LINE__, __func__, __VA_ARGS__); \
        } \
    } while(0)

#define LOG_INFO(...) \
    do { \
        if (COMPILE_TIME_LOG_LEVEL <= LOG_LEVEL_INFO) { \
            logger_log(LOG_LEVEL_INFO, __FILE__, __LINE__, __func__, __VA_ARGS__); \
        } \
    } while(0)

#define LOG_WARN(...) \
    do { \
        if (COMPILE_TIME_LOG_LEVEL <= LOG_LEVEL_WARN) { \
            logger_log(LOG_LEVEL_WARN, __FILE__, __LINE__, __func__, __VA_ARGS__); \
        } \
    } while(0)

#define LOG_ERROR(...) \
    do { \
        if (COMPILE_TIME_LOG_LEVEL <= LOG_LEVEL_ERROR) { \
            logger_log(LOG_LEVEL_ERROR, __FILE__, __LINE__, __func__, __VA_ARGS__); \
        } \
    } while(0)

#define LOG_FATAL(...) \
    do { \
        if (COMPILE_TIME_LOG_LEVEL <= LOG_LEVEL_FATAL) { \
            logger_log(LOG_LEVEL_FATAL, __FILE__, __LINE__, __func__, __VA_ARGS__); \
        } \
    } while(0)

#endif /* LOGGER_H */