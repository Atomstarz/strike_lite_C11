#if !defined(_WIN32)
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#endif

#include "Engine/log.h"

#include <stdarg.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <direct.h>
#include <errno.h>
#include <sys/stat.h>
#define STRIKE_MKDIR(path) _mkdir(path)
#define STRIKE_PATH_SEPARATOR '\\'
#else
#include <errno.h>
#include <sys/stat.h>
#define STRIKE_MKDIR(path) mkdir((path), 0755)
#define STRIKE_PATH_SEPARATOR '/'
#endif

#define STRIKE_LOG_PATH_CAP 4096
#define STRIKE_LOG_MESSAGE_CAP 2048
#define STRIKE_LOG_LINE_CAP 2304
#define STRIKE_LOG_KEEP_MAX 16

static FILE *g_log_file = NULL;
static char g_log_path[STRIKE_LOG_PATH_CAP];
static struct timespec g_log_start;
static atomic_flag g_log_lock = ATOMIC_FLAG_INIT;

static void lock_log(void)
{
    while (atomic_flag_test_and_set_explicit(&g_log_lock, memory_order_acquire)) {
        /* Logging sections are short; a C11 spin lock avoids a platform thread dependency. */
    }
}

static void unlock_log(void)
{
    atomic_flag_clear_explicit(&g_log_lock, memory_order_release);
}

static void get_monotonic_time(struct timespec *out_time)
{
#ifdef _WIN32
    (void)timespec_get(out_time, TIME_UTC);
#else
    (void)clock_gettime(CLOCK_MONOTONIC, out_time);
#endif
}

static bool make_directories(const char *directory)
{
    char path[STRIKE_LOG_PATH_CAP];
    size_t length;
    size_t i;
    struct stat info;
    if (directory == NULL || *directory == '\0') return false;
    length = strlen(directory);
    if (length >= sizeof(path)) return false;
    memcpy(path, directory, length + 1);

    while (length > 1 && (path[length - 1] == '/' || path[length - 1] == '\\')) {
        path[--length] = '\0';
    }
    for (i = 1; i < length; ++i) {
        if (path[i] == '/' || path[i] == '\\') {
            char saved = path[i];
            path[i] = '\0';
            if (*path != '\0' && STRIKE_MKDIR(path) != 0 && errno != EEXIST) return false;
            path[i] = saved;
        }
    }
    if (STRIKE_MKDIR(path) != 0 && errno != EEXIST) return false;
    if (stat(path, &info) != 0) return false;
#ifdef _WIN32
    return (info.st_mode & _S_IFDIR) != 0;
#else
    return S_ISDIR(info.st_mode);
#endif
}

static bool build_log_path(char *out, size_t capacity, const char *directory, const char *file_name)
{
    size_t length;
    int written;
    if (directory == NULL || file_name == NULL) return false;
    length = strlen(directory);
    if (length > 0 && (directory[length - 1] == '/' || directory[length - 1] == '\\'))
        written = snprintf(out, capacity, "%s%s", directory, file_name);
    else
        written = snprintf(out, capacity, "%s%c%s", directory, STRIKE_PATH_SEPARATOR, file_name);
    return written >= 0 && (size_t)written < capacity;
}

static double elapsed_seconds(void)
{
    struct timespec now;
    double seconds;
    get_monotonic_time(&now);
    seconds = (double)(now.tv_sec - g_log_start.tv_sec);
    seconds += (double)(now.tv_nsec - g_log_start.tv_nsec) / 1000000000.0;
    return seconds < 0.0 ? 0.0 : seconds;
}

void strike_log_init(const char *directory, int keep_files)
{
    char old_path[STRIKE_LOG_PATH_CAP];
    char new_path[STRIKE_LOG_PATH_CAP];
    int i;
    if (directory == NULL || *directory == '\0') return;
    if (keep_files < 1) keep_files = 1;
    if (keep_files > STRIKE_LOG_KEEP_MAX) keep_files = STRIKE_LOG_KEEP_MAX;
    if (!make_directories(directory)) return;
    if (!build_log_path(g_log_path, sizeof(g_log_path), directory, "game.log")) return;

    lock_log();
    if (g_log_file != NULL) {
        (void)fclose(g_log_file);
        g_log_file = NULL;
    }

    if (keep_files > 1) {
        if (build_log_path(old_path, sizeof(old_path), directory, "game.log")) {
            int written = snprintf(new_path, sizeof(new_path), "%s.%d", old_path, keep_files - 1);
            if (written >= 0 && (size_t)written < sizeof(new_path)) (void)remove(new_path);
        }
        for (i = keep_files - 2; i >= 1; --i) {
            char source[STRIKE_LOG_PATH_CAP];
            char destination[STRIKE_LOG_PATH_CAP];
            int a, b;
            if (!build_log_path(old_path, sizeof(old_path), directory, "game.log")) break;
            a = snprintf(source, sizeof(source), "%s.%d", old_path, i);
            b = snprintf(destination, sizeof(destination), "%s.%d", old_path, i + 1);
            if (a >= 0 && b >= 0 && (size_t)a < sizeof(source) && (size_t)b < sizeof(destination))
                (void)rename(source, destination);
        }
        if (build_log_path(old_path, sizeof(old_path), directory, "game.log")) {
            int written = snprintf(new_path, sizeof(new_path), "%s.1", old_path);
            if (written >= 0 && (size_t)written < sizeof(new_path)) (void)rename(old_path, new_path);
        }
    }

    g_log_file = fopen(g_log_path, "w");
    get_monotonic_time(&g_log_start);
    unlock_log();
}

void strike_log_write(const char *level, const char *format, ...)
{
    char message[STRIKE_LOG_MESSAGE_CAP];
    char line[STRIKE_LOG_LINE_CAP];
    va_list args;
    double timestamp;
    int written;
    if (format == NULL) return;
    va_start(args, format);
    (void)vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    lock_log();
    timestamp = elapsed_seconds();
    written = snprintf(line, sizeof(line), "[%9.3f] %-5s %s\n", timestamp,
                       level != NULL ? level : "INFO", message);
    if (written >= 0) {
        (void)fputs(line, stderr);
        if (g_log_file != NULL) {
            (void)fputs(line, g_log_file);
            (void)fflush(g_log_file);
        }
    }
    unlock_log();
}

void strike_log_shutdown(void)
{
    lock_log();
    if (g_log_file != NULL) {
        (void)fflush(g_log_file);
        (void)fclose(g_log_file);
        g_log_file = NULL;
    }
    unlock_log();
}
