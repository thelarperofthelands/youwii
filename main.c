#include <gccore.h>
#include <wiiuse/wpad.h>
#include <malloc.h>
#include <string.h>
#include <stdio.h>
#include "assets.h"

static GXTexObj tl,tm,tr,th,tf,tt;
static void load(GXTexObj *t,u8 *p,int w,int h){
  DCFlushRange(p,w*h*4);
  GX_InitTexObj(t,p,w,h,GX_TF_RGBA8,GX_CLAMP,GX_CLAMP,GX_FALSE);
}
#define LOAD(t,n) load(&t,n##_px,n##_W,n##_H)

static void quad(GXTexObj *t,float x,float y,float w,float h,float u0,float v0,float u1,float v1,u32 c){
  GX_LoadTexObj(t,GX_TEXMAP0);
  GX_Begin(GX_QUADS,GX_VTXFMT0,4);
  GX_Position2f32(x,y);     GX_Color1u32(c); GX_TexCoord2f32(u0,v0);
  GX_Position2f32(x+w,y);   GX_Color1u32(c); GX_TexCoord2f32(u1,v0);
  GX_Position2f32(x+w,y+h); GX_Color1u32(c); GX_TexCoord2f32(u1,v1);
  GX_Position2f32(x,y+h);   GX_Color1u32(c); GX_TexCoord2f32(u0,v1);
  GX_End();
}
static int textw(const char *s){int w=0;for(;*s;s++)w+=font_wid[*s-32];return w;}
static void text(float x,float y,const char *s,u32 c){
  for(;*s;s++){int k=*s-32;float u=(k%16)*16/256.f,v=(k/16)*24/144.f;
    quad(&tt,x,y,16,24,u,v,u+16/256.f,v+24/144.f,c);x+=font_wid[k];}
}
/* your three-slice button: caps keep their shape, the middle stretches */
static int button(float x,float y,float w,const char *s,u32 bg,u32 fg,float px,float py){
  int over=px>=x&&px<x+w&&py>=y&&py<y+36;
  if(over){x-=2;y-=2;}
  float h=over?40:36,fw=over?w+4:w,cap=h/2;
  quad(&tl,x,y,cap,h,0,0,38.f/left_W,1,bg);
  quad(&tm,x+cap,y,fw-2*cap,h,.25f,0,.75f,1,bg);
  quad(&tr,x+fw-cap,y,cap,h,0,0,38.f/right_W,1,bg);
  text(x+(fw-textw(s))/2,y+h/2-12,s,fg);
  return over;
}

int main(void){
  VIDEO_Init(); WPAD_Init();
  GXRModeObj *m=VIDEO_GetPreferredMode(NULL);
  void *xfb[2]; int fb=0;
  for(int i=0;i<2;i++)xfb[i]=MEM_K0_TO_K1(SYS_AllocateFramebuffer(m));
  VIDEO_Configure(m);VIDEO_SetNextFramebuffer(xfb[0]);VIDEO_SetBlack(FALSE);VIDEO_Flush();VIDEO_WaitVSync();
  WPAD_SetDataFormat(WPAD_CHAN_0,WPAD_FMT_BTNS_ACC_IR);
  WPAD_SetVRes(WPAD_CHAN_0,640,480);

  void *fifo=memalign(32,256*1024);memset(fifo,0,256*1024);
  GX_Init(fifo,256*1024);
  GX_SetCopyClear((GXColor){245,245,245,255},GX_MAX_Z24);
  GX_SetViewport(0,0,m->fbWidth,m->efbHeight,0,1);
  GX_SetScissor(0,0,m->fbWidth,m->efbHeight);
  GX_SetDispCopyYScale(GX_GetYScaleFactor(m->efbHeight,m->xfbHeight));
  GX_SetDispCopySrc(0,0,m->fbWidth,m->efbHeight);
  GX_SetDispCopyDst(m->fbWidth,m->xfbHeight);
  GX_SetCopyFilter(m->aa,m->sample_pattern,GX_TRUE,m->vfilter);
  GX_SetCullMode(GX_CULL_NONE);
  GX_ClearVtxDesc();
  GX_SetVtxDesc(GX_VA_POS,GX_DIRECT);GX_SetVtxDesc(GX_VA_CLR0,GX_DIRECT);GX_SetVtxDesc(GX_VA_TEX0,GX_DIRECT);
  GX_SetVtxAttrFmt(GX_VTXFMT0,GX_VA_POS,GX_POS_XY,GX_F32,0);
  GX_SetVtxAttrFmt(GX_VTXFMT0,GX_VA_CLR0,GX_CLR_RGBA,GX_RGBA8,0);
  GX_SetVtxAttrFmt(GX_VTXFMT0,GX_VA_TEX0,GX_TEX_ST,GX_F32,0);
  GX_SetNumChans(1);GX_SetNumTexGens(1);
  GX_SetTevOrder(GX_TEVSTAGE0,GX_TEXCOORD0,GX_TEXMAP0,GX_COLOR0A0);
  GX_SetTevOp(GX_TEVSTAGE0,GX_MODULATE);
  GX_SetBlendMode(GX_BM_BLEND,GX_BL_SRCALPHA,GX_BL_INVSRCALPHA,GX_LO_CLEAR);
  Mtx44 p;guOrtho(p,0,480,0,640,0,1);GX_LoadProjectionMtx(p,GX_ORTHOGRAPHIC);
  Mtx id;guMtxIdentity(id);GX_LoadPosMtxImm(id,GX_PNMTX0);
  LOAD(tl,left);LOAD(tm,mid);LOAD(tr,right);LOAD(th,hand);LOAD(tf,frame);LOAD(tt,font);

  const char *side[]={"Home","Shorts","Subs","You"};
  const char *chips[]={"All","Gaming","Music","Live","News","Sports","Podcasts","Recently uploaded"};
  int sel=0,first=0,page=0,like=0,sub=0,watch=-1,row=0;
  const u32 W=0xFFFFFFFF,DARK=0x404040FF,BLK=0x0F0F0FFF,BLUE=0x80C8FFFF,RED=0xFF5050FF;
  while(1){
    WPAD_ScanPads();
    u32 down=WPAD_ButtonsDown(0);
    if(down&WPAD_BUTTON_HOME)break;
    ir_t ir;WPAD_IR(0,&ir);
    float px=ir.valid?ir.x:-100,py=ir.valid?ir.y:-100;
    int a=(down&WPAD_BUTTON_A)!=0;
    GX_InvVtxCache();GX_InvalidateTexAll();

    for(int i=0;i<4;i++)
      if(button(20,84+i*48,116,side[i],page==i?DARK:W,page==i?W:BLK,px,py)&&a){page=i;watch=-1;}
    text(44,30,"YouWii",BLK);
    if(watch<0){
      if(down&WPAD_BUTTON_B)page=0;
    float x=156;
    for(int i=first;i<8;i++){
      float w=textw(chips[i])+32;
      if(x+w>568)break;
      if(button(x,24,w,chips[i],sel==i?DARK:W,sel==i?W:BLK,px,py)&&a)sel=i;
      x+=w+8;
    }
    if(button(576,24,44,">",W,BLK,px,py)&&a)first=(first+1)%8;

      if(page==0){
        if((down&WPAD_BUTTON_DOWN)&&row<4)row++;
        if((down&WPAD_BUTTON_UP)&&row>0)row--;
        for(int k=0;k<4;k++){
          int v=row*2+k;
          float cx=156+(k%2)*236,cy=72+(k/2)*180;
          int over=px>=cx&&px<cx+228&&py>=cy&&py<cy+165;
          float g=over?3:0;
          quad(&tm,cx+3,cy+3,222,123,.5f,.5f,.5f,.5f,0x000000FF);
          quad(&tf,cx-g,cy-g,228+2*g,129+2*g,0,0,1,1,0xF5F5F5FF);
          char t[24];snprintf(t,sizeof t,"Sample video %d",v+1);
          text(cx+4,cy+132,t,BLK);
          text(cx+4,cy+150,"Channel name",0x606060FF);
          if(over&&a){watch=v;like=0;sub=0;}
        }
        text(156,440,"Up/Down to scroll",0x606060FF);
      } else text(156,100,"Coming soon",0x606060FF);
    } else {
      if(down&WPAD_BUTTON_B)watch=-1;
      char title[24];snprintf(title,sizeof title,"Sample video %d",watch<0?1:watch+1);
    quad(&tm,162,78,452,249,.5f,.5f,.5f,.5f,0x000000FF); /* video area */
    quad(&tf,156,72,464,261,0,0,1,1,0xF5F5F5FF); /* border matches background */
    text(156,340,title,BLK);      /* plain text, no button */
    text(156,364,"Channel name",0x606060FF);
    if(button(156,396,100,"Like",like==1?BLUE:W,BLK,px,py)&&a)like=like==1?0:1;
    if(button(264,396,110,"Dislike",like==-1?BLUE:W,BLK,px,py)&&a)like=like==-1?0:-1;
    if(button(382,396,150,sub?"Subscribed":"Subscribe",sub?W:RED,BLK,px,py)&&a)sub=!sub;

    }

    if(ir.valid)quad(&th,px-26,py-2,64,64,0,0,1,1,W); /* fingertip at pointer */

    GX_DrawDone();fb^=1;
    GX_CopyDisp(xfb[fb],GX_TRUE);
    VIDEO_SetNextFramebuffer(xfb[fb]);VIDEO_Flush();VIDEO_WaitVSync();
  }
  return 0;
}
