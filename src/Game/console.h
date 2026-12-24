#ifndef STRIKE_CONSOLE_H
#define STRIKE_CONSOLE_H
#include "Game/game_loop.h"

/* Команды локальной тренировки. Вывод принадлежит вызывающему коду. */
bool strike_command(strike_game_loop *game,const char *line,char *out,size_t cap);
#endif
