#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define HOST
typedef uint16_t wchar;
#define CARD_DRIVE 'E'
enum { FS_READ_ONLY = 0x100, FS_SHARED = 0x200, FS_EMPTY = 0x20000, KEEP_FREE = 0x20000, OURS = 8 };
#define OURS_1 1
#define OURS_2 2
#define PHONE_NOTHING 0
static FILE *of; static uint8_t *data; static uint32_t dlen; static long limit=1<<30;
static int ren;
static int fs_open(const wchar *p, uint32_t f) { char b[80]; int i; for (i=0;(b[i]=p[i]);i++); if (f==FS_EMPTY){ if(of)fclose(of); of=fopen("/tmp/h2/out.jpg","wb"); return 5;} if(f&FS_READ_ONLY) return strstr(b,"ENH0")&&!ren?-1:7; return 5; }
static int fs_close(int h){return 0;} static int fs_seek(int h,int a,int b){fseek(of,a,0);return a;}
static int fs_write(int h,const void*d,uint32_t n,uint32_t*g){*g=fwrite(d,1,n,of);return 0;}
static int fs_rename(const wchar*a,const wchar*b){char t[80];int i;for(i=0;(t[i]=b[i]);i++);ren=1;return 0;} static int fs_delete(const wchar*a){printf("delete\n");return 0;}
static uint32_t *phone_alloc(uint32_t n,uint32_t t,uint32_t f){return malloc(n);} static void phone_free(void*p){free(p);} 
static uint32_t phone_largest(void){return 790000;} static int is_there(const uint32_t*b){return 1;}
#include "/tmp/v93/apps/enhance.c"
static int hw_x,hw_y,hw_w,hw_h,hx,hy; static uint8_t scr[320][240][3]; static int shot;
static void window(uint32_t x,uint32_t y,uint32_t w,uint32_t h){hw_x=x;hw_y=y;hw_w=w;hw_h=h;hx=hy=0;}
static void pix(uint32_t c){int x=hw_x+hx,y=hw_y+hy; if(x<240&&y<320){scr[y][x][0]=c>>8&0xf8;scr[y][x][1]=c>>3&0xfc;scr[y][x][2]=c<<3;} if(++hx==hw_w){hx=0;hy++;}}
static void box(uint32_t x,uint32_t y,uint32_t w,uint32_t h,int r,uint32_t c,uint32_t b){window(x,y,w,h);for(uint32_t i=0;i<w*h;i++)pix(c);}
static uint32_t putt(uint32_t f,uint32_t x,uint32_t y,const char*t,uint32_t c,uint32_t b){return x;} static uint32_t wid(uint32_t f,const char*t){return 8*strlen(t);}
static void waitt(uint32_t m){} static int keyy(void){return -1;} static uint32_t mss(void){static uint32_t t;return t+=100;}
static void save(const char*n){char f[90];sprintf(f,"/tmp/h2/%s.ppm",n);FILE*o=fopen(f,"wb");fprintf(o,"P6 240 320 255\n");fwrite(scr,1,sizeof scr,o);fclose(o);}
static int keys_[]={K_LSOFT,K_OK,K_LSOFT}; static int kn;
static int wk(void){char n[20];sprintf(n,"s%d",kn);save(n);return keys_[kn++];}
static int rd(struct nk_file*f,void*to){uint32_t n=f->left<512?f->left:512;if(!n)return 0;memset(to,0,512);memcpy(to,data+f->sector*512,n);f->sector++;f->left-=n;return n;}
static void skp(struct nk_file*f,uint32_t n){f->left=f->left>n<<9?f->left-(n<<9):0;f->sector+=n;}
static int lst(struct nk_file*f,uint32_t a,const char*e,uint32_t i){if(a==1&&i==0){memcpy(f->name,"DCIM    ",9);f->cluster=9;return 1;}return 0;}
static int fnd(struct nk_file*f,const char*a,const char*b,uint32_t i){return 0;}
int main(int c,char**v){if(c>2)style=atoi(v[2]);FILE*f=fopen(v[1],"rb");data=malloc(1<<25);dlen=fread(data,1,1<<25,f);
 static uint16_t look[8]; struct nk n; memset(&n,0,sizeof n); n.window=window;n.pixel=pix;n.box=box;n.put=putt;n.width=wid;n.wait=waitt;n.key=keyy;n.ms=mss;n.wait_key=wk;n.read=rd;n.skip=skp;n.list=lst;n.find=fnd;n.look=look;
 struct photo p={"IMG1    ",0x80000000u|9<<24,dlen,0}; int r=enhance(&n,&p,0); printf("result %d size %u near %d %d %dkeep_scale %u\n",r,p.size,0,0,0,keep_scale); if(of)fclose(of); return 0;}
