// SPDX-License-Identifier: GPL-2.0-only
// Keep the original game files read-only. Native saves use separate names.
#include "board.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <fcntl.h>
#ifdef _MSC_VER
#define strcasecmp _stricmp
#else
#include <strings.h>
#endif
#ifndef WOLF_HOST_TEST
#include "esp_heap_caps.h"
#endif
static const char root[]=GAME_DIR;
struct Asset {const char* name;uint8_t* data=nullptr;int size=0;};
#ifdef UPLOAD
#define EXT ".WL1"
#else
#define EXT ".WL6"
#endif
static Asset assets[]={{"AUDIOHED" EXT},{"AUDIOT" EXT},{"GAMEMAPS" EXT},{"MAPHEAD" EXT},
 {"VGADICT" EXT},{"VGAGRAPH" EXT},{"VGAHEAD" EXT},{"VSWAP" EXT}};
static const char *base(const char *p){const char *b=strrchr(p,'/');return b?b+1:p;}
static Asset *find_asset(const char *p){
    for(auto &a:assets)if(!strcasecmp(base(p),a.name))return &a;
    return nullptr;
}
const uint8_t *wolf_audio_bank(int &size){size=assets[1].size;return assets[1].data;}
bool wolf_load(){
    for (auto &a : assets) {
        char path[64];
        snprintf(path, sizeof path, "%s%s", root, a.name);
        FILE *file = fopen(path, "rb");
        if (!file) { printf("Missing %s\n", path); return false; }
        bool ok = fseek(file, 0, SEEK_END)==0;
        long size = ftell(file);
        ok = ok && size>0 && size<=3*1024*1024 && fseek(file, 0, SEEK_SET)==0;
        if (ok) {
            a.data = (uint8_t*)heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            ok = a.data && fread(a.data, 1, size, file)==(size_t)size;
        }
        fclose(file);
        if (!ok) { printf("Cannot load %s (%ld bytes)\n", path, size); return false; }
        a.size = size;
    }
    // Wolf4SDL expects a fixed audio index and a six-byte VSWAP page header.
    // Reject short and obviously mismatched files before starting the engine.
    if (assets[0].size < 289*4 || assets[3].size < 42 ||
        assets[4].size < 255*4 || assets[6].size < 3 || assets[7].size < 6) {
        puts("Incomplete Wolf3D data");
        return false;
    }
    uint32_t end;
    memcpy(&end,assets[0].data+288*4,sizeof(end));
    if (end > (uint32_t)assets[1].size) {
        puts("AUDIOHED and AUDIOT do not match");
        return false;
    }
    printf("Loaded eight " EXT " files\n");
    return true;
}
struct WolfFile{Asset *a;FILE *f;int pos;};
static WolfFile fd[24];
static bool savepath(char *out,const char *p){
    const char *n=base(p);
    if(!*n||strlen(n)>28||strpbrk(n,"\\:")||strstr(n,".."))return false;
    snprintf(out,64,"%sw3-%s",root,n);
    return true;
}
extern "C" {
int wolf_open(const char *p,int flags,...){
    for(int i=1;i<24;i++)if(!fd[i].a&&!fd[i].f){
        Asset *a=find_asset(p);
        if(a){if(flags&(O_WRONLY|O_RDWR|O_CREAT))return -1;fd[i]={a,nullptr,0};return i;}
        char path[64];
        if(!savepath(path,p))return -1;
        FILE *f=fopen(path,flags&(O_TRUNC|O_CREAT|O_WRONLY)?"wb+":flags&O_RDWR?"rb+":"rb");
        if(!f)return -1;
        fd[i]={nullptr,f,0};return i;
    }
    return -1;
}
int wolf_close(int i){
    if(i<=0||i>=24)return -1;
    auto f=fd[i].f;fd[i]={};return f?fclose(f):0;
}
int32_t wolf_read(int i,void*b,size_t n){
    if(i<=0||i>=24)return -1;
    auto &d=fd[i];
    if(d.f)return fread(b,1,n,d.f);
    if(!d.a)return -1;
    if(n>size_t(d.a->size-d.pos))n=d.a->size-d.pos;
    memcpy(b,d.a->data+d.pos,n);d.pos+=n;return n;
}
int32_t wolf_write(int i,const void*b,size_t n){
    if(i<=0||i>=24||!fd[i].f)return -1;
    return fwrite(b,1,n,fd[i].f);
}
int32_t wolf_lseek(int i,int32_t off,int how){
    if(i<=0||i>=24)return -1;
    auto &d=fd[i];
    if(d.f)return fseek(d.f,off,how)?-1:ftell(d.f);
    if(!d.a)return -1;
    int64_t pos=int64_t(off)+(how==SEEK_END?d.a->size:how==SEEK_CUR?d.pos:0);
    if(pos<0||pos>d.a->size)return -1;
    return d.pos=pos;
}
int wolf_stat(const char*p,void*){int i=wolf_open(p,O_RDONLY);return wolf_close(i);}
int wolf_mkdir(const char*,int){return 0;}
int wolf_unlink(const char*p){char path[64];return savepath(path,p)?remove(path):-1;}
WolfFile *wolf_fopen(const char*p,const char*m){
    int i=wolf_open(p,*m=='w'?O_CREAT|O_WRONLY:strchr(m,'+')?O_RDWR:O_RDONLY);
    return i<0?nullptr:&fd[i];
}
int wolf_fclose(WolfFile*d){return wolf_close(d-fd);}
size_t wolf_fread(void*b,size_t s,size_t n,WolfFile*d){return s?wolf_read(d-fd,b,s*n)/s:0;}
size_t wolf_fwrite(const void*b,size_t s,size_t n,WolfFile*d){return s?wolf_write(d-fd,b,s*n)/s:0;}
int wolf_fseek(WolfFile*d,long o,int w){return wolf_lseek(d-fd,o,w)<0?-1:0;}
long wolf_ftell(WolfFile*d){return wolf_lseek(d-fd,0,SEEK_CUR);}
int wolf_feof(WolfFile*d){return d->f?feof(d->f):d->pos>=d->a->size;}
}
