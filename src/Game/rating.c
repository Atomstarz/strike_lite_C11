#include "Game/rating.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

int strike_elo(int points,int opponent,float score)
{
    float expected=1.f/(1.f+powf(10.f,((float)opponent-(float)points)/400.f));
    int next=points+(int)roundf(32.f*(score-expected));
    return next<0?0:next>3500?3500:next;
}

void strike_rating_load(strike_rating *r,const char *path)
{
    *r=(strike_rating){.points=1000};
    FILE *f=fopen(path,"r");
    if(!f){r->invalid=errno!=ENOENT;return;}
    int points;
    char extra;
    if(fscanf(f,"SL1 %5d %c",&points,&extra)!=1 || ferror(f) || points<0 || points>3500)
        r->invalid=true;
    else r->points=points;
    fclose(f);
}

bool strike_rating_finish(strike_rating *r,const char *path,float score)
{
    if(!r->active || r->settled || r->invalid ||
       !(score==0 || score==.5f || score==1))return false;
    r->settled=true;
    int next=strike_elo(r->points,r->opponent,score);
    char temp[512];
    int n=snprintf(temp,sizeof temp,"%s.tmp",path);
    r->save_error=true;
    if(n<0 || (size_t)n>=sizeof temp)return false;
    FILE *f=fopen(temp,"wx");
    if(!f)return false;
    bool ok=fprintf(f,"SL1 %d\n",next)>0;
    if(fclose(f)!=0 || !ok || rename(temp,path)!=0){
        remove(temp);
        return false;
    }
    r->delta=next-r->points;
    r->points=next;
    r->save_error=false;
    return true;
}
