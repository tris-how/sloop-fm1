/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of EASY MODE (firmware/src/easy.c). Writes its screens to /tmp/e_N.rgb */
#include <stdint.h>
#include "../firmware/hal/fm1_flash_id.h"
#include "editor_host.c"
static int fails; 
#define CK(x) do{int o_=!!(x);printf("%s %s\n",o_?"ok  ":"FAIL",#x);fails+=!o_;}while(0)
static void fr(int n){while(n--)ui_frame();}
static void bt(int b,int hold){uint32_t m=1u<<panel.btn[b];fm1_in.buttons|=m;edges_btn|=m;fr(hold);fm1_in.buttons&=~m;fr(3);}
static void kn(int e,int s){encs[panel.enc[e]]=s*panel.dir[e];fr(2);}
static void key(int k,int hold){fm1_in.notes|=1u<<k;fr(hold);fm1_in.notes&=~(1u<<k);fr(4);notes_seen=fm1_in.notes;}
static void shot(const char*n){char p[99];snprintf(p,99,"/tmp/e_%s.rgb",n);FILE*f=fopen(p,"wb");for(int i=0;i<57600;i++){uint16_t q=swap16(screen[i]);uint8_t c[3]={(q>>11)*255/31,((q>>5)&63)*255/63,(q&31)*255/31};fwrite(c,1,3,f);}fclose(f);}
static int steps(int c){int n=0;for(int i=0;i<64;i++)n+=step_is_on(&trk[c],i)!=0;return n;}
int main(void){
  harness_init(); go_home(); fr(5); CK(easy_on); shot("1");
  int e0=trk[0].eng_req,p0=trk[0].preset; kn(EN_K2,1); CK(trk[0].eng_req!=e0||trk[0].preset!=p0);
  uint32_t tot; preset_pos(&tot); printf("sounds %u\n",tot); int seen=0; uint32_t st=preset_pos(&tot);
  for(uint32_t i=0;i<tot;i++){kn(EN_K2,1);seen++;} CK(preset_pos(&tot)==st);
  kn(EN_K1,1); CK(song.sel==1); int lv=trk[1].p[P_LEVEL]; kn(EN_K3,-9); CK(trk[1].p[P_LEVEL]<lv); int bp=song.g[G_BPM]; kn(EN_K4,3); CK(song.g[G_BPM]>bp);
  bt(B_OCTUP,3); CK(song.octave==1); bt(B_OCTDN,3); CK(song.octave==0);
  for(int b=0;b<NB;b++) if(b!=B_PLAY&&b!=B_REC&&b!=B_OCTDN&&b!=B_OCTUP&&b!=B_SAVE){bt(b,80);} CK(!ui.menu&&ui.layer==LY_PLAY&&easy_on&&!vis_on); fr(50);
  bt(B_REC,3); CK(rec_wait); fr(2); shot("2"); key(7,12); key(9,12); key(11,12); shot("3"); fr(20); printf("ft %d playing %d\n",ft_on,song.playing); bt(B_REC,3); fr(60); CK(song.playing); CK(steps(1)>=3); shot("4");
  bt(B_PLAY,3); fr(10); CK(!song.playing); fr(50);
  kn(EN_K1,1);kn(EN_K1,1); CK(song.sel==3); int k=TDRUM->p[P_E0]; kn(EN_K2,1); CK(TDRUM->p[P_E0]!=k);
  bt(B_PLAY,3); fr(10); CK(song.playing); bt(B_REC,3); key(0,6); fr(12); key(4,6); fr(12); key(0,6); CK(steps(3)>=2); shot("5"); bt(B_REC,3); int n=steps(3);
  fr(50); bt(B_REC,40+0); fr(1); /* short of a full hold? */
  fm1_in.buttons|=1u<<panel.btn[B_REC];edges_btn|=1u<<panel.btn[B_REC];fr(60);shot("6");fr(200);fm1_in.buttons=0;fr(4); CK(steps(3)==0); shot("7"); bt(B_SAVE,3); CK(steps(3)==n); fr(60); bt(B_PLAY,3);
  /* a user sample appears in the list */
  { smp_user_hdr_t*h=(smp_user_hdr_t*)(nor+SMP_USER_OFF(1)); memset(h,0,480); h->magic=SMP_USER_MAGIC;h->version=1;h->nz=1;memcpy(h->name,"DOG BARK",8);h->data_len=2048;h->zone[0].n=4096;h->zone[0].le=4095;h->zone[0].rate=32768;h->zone[0].root16=960;h->zone[0].hi=127; memset((uint8_t*)h+512,0x37,2048); smp_user_scan(1); }
  printf("zones %d\n",usr_nz[1]); kn(EN_K1,-1);kn(EN_K1,-1);kn(EN_K1,-1); CK(song.sel==0); int found=0; for(uint32_t i=0;i<tot+2;i++){kn(EN_K2,1); if(easy_usr_of(TSEL)==1){found=1;break;}} CK(found); shot("8"); kn(EN_K2,1); CK(easy_usr_of(TSEL)<0); kn(EN_K2,-1); CK(easy_usr_of(TSEL)==1);
  uint32_t o=(1u<<panel.btn[B_OCTDN])|(1u<<panel.btn[B_OCTUP]); fm1_in.buttons|=o;edges_btn|=o;fr(400);fm1_in.buttons=0;fr(4);CK(easy_on);uint32_t m=(1u<<panel.btn[B_HOME])|(1u<<panel.btn[B_SAVE]); fm1_in.buttons|=m;edges_btn|=m;fr(205);fm1_in.buttons=0;fr(4); CK(!easy_on); CK(!ui.menu&&ui.layer==LY_PLAY&&!on_song_page()); fr(60); shot("9"); bt(B_ENV,3); fr(5); CK(!ui.home&&cur_page()->fam==FAM_ENV);
  fm1_in.buttons|=m;edges_btn|=m;fr(205);fm1_in.buttons=0;fr(4); CK(easy_on); fr(50); shot("10");
  char why[200]; CK(params_check(why,200)); 
  srand(5); for(int i=0;i<30000;i++){ if(rand()%4==0)encs[rand()%7]+=rand()%7-3; if(rand()%9==0){uint32_t b=1u<<(rand()%14);fm1_in.buttons^=b;if(fm1_in.buttons&b)edges_btn|=b;} if(rand()%5==0)fm1_in.notes^=1u<<(rand()%27); ui_frame(); if(!params_check(why,200)){puts(why);break;} } CK(params_check(why,200)); CK(!fl_bad&&!audio_bad);
  printf("fails %d\n",fails); return fails; }
