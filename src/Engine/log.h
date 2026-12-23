#ifndef STRIKE_ENGINE_LOG_H
#define STRIKE_ENGINE_LOG_H

#ifdef __cplusplus
extern "C" {
#endif

/* Creates the log directory, rotates game.log files, then opens a fresh game.log. */
void strike_log_init(const char *directory, int keep_files);

#if defined(__GNUC__) || defined(__clang__)
void strike_log_write(const char *level, const char *format, ...)
    __attribute__((format(printf, 2, 3)));
#else
void strike_log_write(const char *level, const char *format, ...);
#endif

void strike_log_shutdown(void);

#ifdef __cplusplus
}
#endif
#endif
