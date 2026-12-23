#include "Engine/log.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define STRIKE_RMDIR(path) _rmdir(path)
#else
#include <unistd.h>
#define STRIKE_RMDIR(path) rmdir(path)
#endif

static bool file_contains(const char *path, const char *needle)
{
    char buffer[2048];
    FILE *file = fopen(path, "r");
    bool found = false;
    if (file == NULL) return false;
    while (fgets(buffer, sizeof(buffer), file) != NULL) {
        if (strstr(buffer, needle) != NULL) { found = true; break; }
    }
    (void)fclose(file);
    return found;
}

int main(void)
{
    const char *directory = "logger_test_output";
    const char *current = "logger_test_output/game.log";
    const char *previous = "logger_test_output/game.log.1";

    strike_log_init(directory, 2);
    strike_log_write("INFO", "logger test value=%d", 42);
    strike_log_write("WARN", "%s", "rotation is next");
    strike_log_shutdown();
    assert(file_contains(current, "logger test value=42"));
    assert(file_contains(current, "WARN  rotation is next"));

    strike_log_init(directory, 2);
    strike_log_write("INFO", "second session");
    strike_log_shutdown();
    assert(file_contains(current, "second session"));
    assert(file_contains(previous, "logger test value=42"));

    (void)remove(current);
    (void)remove(previous);
    (void)STRIKE_RMDIR(directory);
    puts("All logger tests passed.");
    return 0;
}
