#ifndef STRIKE_RATING_H
#define STRIKE_RATING_H
#include <stdbool.h>

typedef struct {
    int points,opponent,delta;
    bool active,settled,invalid,save_error;
} strike_rating;

int strike_elo(int points,int opponent,float score);
void strike_rating_load(strike_rating *r,const char *path);
bool strike_rating_finish(strike_rating *r,const char *path,float score);
#endif
