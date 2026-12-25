#ifndef STRIKE_PROFILE_H
#define STRIKE_PROFILE_H
#include <stdbool.h>

typedef enum { SL_SETTINGS, SL_INVENTORY, SL_RATING, SL_FILES } sl_file;
/* Инициализировать до чтения настроек клиента. До вызова пути локальные. */
bool sl_profile_init(void);
const char *sl_profile_path(sl_file file);
#endif
