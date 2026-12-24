#define _POSIX_C_SOURCE 200809L
#include "Engine/profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *names[SL_FILES]={"settings.cfg","inventory.cfg","rating.cfg"};
static char paths[SL_FILES][480];

const char *sl_profile_path(sl_file file)
{
    return paths[file][0]?paths[file]:names[file];
}

#ifdef __linux__
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
    char source[4096];
    struct timespec time;
    int priority;
} candidate;

static bool directory(const char *path)
{
    if(mkdir(path,0700)==0)return true;
    struct stat st;
    return errno==EEXIST && !stat(path,&st) && S_ISDIR(st.st_mode);
}

/* В архиве старых версий лежит стандартный settings.cfg. После первого
   сохранения клиент добавляет остальные привязки, включая key_fire. */
static int priority(sl_file file,const char *data)
{
    if(file==SL_SETTINGS){
        if(!strstr(data,"sensitivity=") || !strstr(data,"res_w="))return 0;
        return strstr(data,"key_fire=")?2:1;
    }
    if(file==SL_INVENTORY)return !strncmp(data,"gloves ",7) && strstr(data,"\nak47 ")?2:0;
    int points;
    char extra;
    return sscanf(data,"SL1 %5d %c",&points,&extra)==1 && points>=0 && points<=3500?2:0;
}

static size_t read_cfg(const char *path,char *data,struct timespec *time)
{
    int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return 0;
    struct stat st;
    size_t size=0;
    if(!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_uid==getuid() &&
       st.st_size>0 && st.st_size<=65536 && read(fd,data,(size_t)st.st_size)==st.st_size){
        size=(size_t)st.st_size;
        data[size]=0;
        if(memchr(data,0,size))size=0;
        *time=st.st_mtim;
    }
    close(fd);
    return size;
}

static void consider(candidate best[],const char *dir,bool local)
{
    char path[4096],data[65537];
    struct stat st;
    if(lstat(dir,&st) || !S_ISDIR(st.st_mode))return;
    if(!local){
        if(snprintf(path,sizeof path,"%s/strike_lite",dir)>=(int)sizeof path ||
           lstat(path,&st) || !S_ISREG(st.st_mode))return;
    }
    for(int i=0;i<SL_FILES;i++){
        struct timespec t;
        if(snprintf(path,sizeof path,"%s/%s",dir,names[i])>=(int)sizeof path ||
           !read_cfg(path,data,&t))continue;
        int rank=priority((sl_file)i,data);
        if(!rank || (!local && rank==1))continue;
        candidate *b=&best[i];
        if(rank>b->priority || (rank==b->priority && (t.tv_sec>b->time.tv_sec ||
           (t.tv_sec==b->time.tv_sec && t.tv_nsec>b->time.tv_nsec)))){
            b->priority=rank;
            b->time=t;
            strcpy(b->source,path);
        }
    }
}

static void scan(candidate best[],const char *root)
{
    DIR *d=opendir(root);
    if(!d)return;
    struct dirent *e;
    while((e=readdir(d))){
        if(strncmp(e->d_name,"StrikeLite-",11) && strcmp(e->d_name,"strike_lite_c11"))continue;
        char dir[4096];
        if(snprintf(dir,sizeof dir,"%s/%s",root,e->d_name)<(int)sizeof dir)
            consider(best,dir,false);
    }
    closedir(d);
}

/* Публикуем только полностью записанную копию. Существующий профиль
   остаётся приоритетным даже при одновременном запуске двух клиентов. */
static bool import_file(const candidate *src,sl_file file)
{
    struct stat st;
    if(!lstat(paths[file],&st))return S_ISREG(st.st_mode);
    if(errno!=ENOENT)return false;
    if(!src->priority)return true;
    char data[65537],tmp[512];
    struct timespec t;
    size_t n=read_cfg(src->source,data,&t);
    if(!n || !priority(file,data))return false;
    int len=snprintf(tmp,sizeof tmp,"%s.XXXXXX",paths[file]);
    if(len<0 || (size_t)len>=sizeof tmp)return false;
    int fd=mkstemp(tmp);
    if(fd<0)return false;
    bool ok=write(fd,data,n)==(ssize_t)n && fsync(fd)==0;
    if(close(fd))ok=false;
    if(ok && link(tmp,paths[file]))ok=errno==EEXIST;
    unlink(tmp);
    if(ok)fprintf(stderr,"Профиль: %s -> %s\n",src->source,paths[file]);
    return ok;
}
#endif

bool sl_profile_init(void)
{
#ifdef __linux__
    const char *home=getenv("HOME"),*xdg=getenv("XDG_CONFIG_HOME");
    char base[4096],dir[4096],done[4096];
    if(xdg && *xdg=='/'){
        if(strlen(xdg)>=sizeof base)return false;
        strcpy(base,xdg);
    }else if(!home || *home!='/' || snprintf(base,sizeof base,"%s/.config",home)>=(int)sizeof base)return false;
    for(char *p=base+1;*p;p++){
        if(*p!='/')continue;
        *p=0;
        if(!directory(base))return false;
        *p='/';
    }
    if(!directory(base) || snprintf(dir,sizeof dir,"%s/strike-lite",base)>=(int)sizeof dir ||
       !directory(dir))return false;
    for(int i=0;i<SL_FILES;i++){
        if(snprintf(paths[i],sizeof paths[i],"%s/%s",dir,names[i])>=(int)sizeof paths[i])return false;
        struct stat st;
        if(!lstat(paths[i],&st) && !S_ISREG(st.st_mode))return false;
    }
    if(snprintf(done,sizeof done,"%s/.imported-v1",dir)>=(int)sizeof done)return false;
    if(access(done,F_OK)==0)return true;
    candidate best[SL_FILES]={0};
    consider(best,".",true);
    scan(best,"..");
    if(home && *home=='/'){
        const char *folders[]={"Downloads","Загрузки","Games"};
        for(size_t i=0;i<sizeof folders/sizeof *folders;i++){
            char root[4096];
            if(snprintf(root,sizeof root,"%s/%s",home,folders[i])<(int)sizeof root)scan(best,root);
        }
    }
    const char *explicit_dir=getenv("STRIKE_IMPORT_DIR");
    if(explicit_dir && *explicit_dir){
        candidate selected[SL_FILES]={0};
        consider(selected,explicit_dir,true);
        bool found=false;
        for(int i=0;i<SL_FILES;i++)if(selected[i].priority){
            best[i]=selected[i];
            found=true;
        }
        if(!found)return false;
    }
    for(int i=0;i<SL_FILES;i++)if(!import_file(&best[i],(sl_file)i))return false;
    int fd=open(done,O_WRONLY|O_CREAT|O_EXCL,0600);
    if(fd<0)return errno==EEXIST;
    return close(fd)==0;
#else
    return true;
#endif
}
