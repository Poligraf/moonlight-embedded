/* Host test of the cabinet shift layer: gcc -w -DPANDORY -DHAVE_SDL -I<SDL-2.0.7>/include -I../src -I../src/input -I../third_party/moonlight-common-c/src test_cabinet_input.c -Wl,--unresolved-symbols=ignore-all */
#include <stdio.h>
#include <stdlib.h>
#include "../src/input/sdl.c"
static Uint32 fake_t = 1000;
Uint32 SDL_GetTicks(void) { return fake_t; }
static int lastbtn[2], lastlt[2], lastrt[2], lsx[2], lsy[2], sends;
int LiSendMultiControllerEvent(short c, short m, int b, unsigned char lt, unsigned char rt, short x, short y, short rx, short ry) {
  lastbtn[c]=b; lastlt[c]=lt; lastrt[c]=rt; lsx[c]=x; lsy[c]=y; sends++; return 0; }
#define K(sc,d) pandory_key(SDL_SCANCODE_##sc, d)
#define CK(c, msg) do { if(!(c)) { printf("FAIL: %s (line %d)\n", msg, __LINE__); exit(1);} } while(0)
int main(void) {
  pandory_init();
  /* plain */
  K(A,1); CK(lastbtn[0]==A_FLAG,"A"); K(A,0); CK(lastbtn[0]==0,"A up");
  K(LEFT,1); CK(lsx[0]==-32767,"left"); K(LEFT,0); CK(lsx[0]==0,"left up");
  K(K,1); CK(lastbtn[1]==A_FLAG,"P2 K"); K(K,0);
  K(PAGEUP,1); CK(lsy[1]==32767,"P2 up"); K(PAGEUP,0);
  K(I,1); CK(lastbtn[0]==BACK_FLAG,"Back"); K(I,0);
  /* Start tap */
  int s0=sends; K(1,1); CK(sends==s0,"Start down sends nothing"); K(1,0);
  CK(lastbtn[0]==PLAY_FLAG,"Start pulse on release");
  fake_t += 150; sdlinput_pandory_tick(); CK(lastbtn[0]==0,"pulse ends");
  /* shifted */
  K(1,1); K(A,1); CK(lastlt[0]==255,"Start+A = LT"); K(A,0); CK(lastlt[0]==0,"LT up");
  K(B,1); CK(lastrt[0]==255,"Start+B = RT"); K(B,0);
  K(C,1); CK(lastbtn[0]==LS_CLK_FLAG,"L3"); K(C,0);
  K(D,1); CK(lastbtn[0]==RS_CLK_FLAG,"R3"); K(D,0);
  K(E,1); CK(lastbtn[0]==BACK_FLAG,"Start+E back"); K(E,0);
  K(F,1); CK(lastbtn[0]==SPECIAL_FLAG,"Guide"); K(F,0);
  K(UP,1); CK(lastbtn[0]==UP_FLAG && lsy[0]==0,"Start+Up dpad"); K(UP,0);
  K(1,0); CK(lastbtn[0]==0,"no Start after combo"); fake_t+=150; sdlinput_pandory_tick(); CK(lastbtn[0]==0,"still none");
  /* release order: Start released first while shifted key held */
  K(1,1); K(A,1); K(1,0); CK(lastlt[0]==255,"LT still held"); K(A,0); CK(lastlt[0]==0,"LT released");
  CK(lastbtn[0]==0,"no Start");
  /* per-player independence */
  K(2,1); K(A,1); CK(lastbtn[0]==A_FLAG && lastlt[0]==0,"P1 A unshifted while P2 Start"); K(A,0); K(2,0); fake_t+=150; sdlinput_pandory_tick();
  /* chord quit */
  K(1,1); K(2,1); fake_t+=1000; CK(!sdlinput_pandory_tick(),"not yet"); fake_t+=600; CK(sdlinput_pandory_tick(),"quit after 1.5s");
  K(1,0); K(2,0); CK(!sdlinput_pandory_tick(),"chord cleared");
  /* short chord: no quit */
  K(1,1); K(2,1); fake_t+=500; K(1,0); K(2,0); fake_t+=2000; CK(!sdlinput_pandory_tick(),"short chord no quit"); CK(lastbtn[0]==0 && lastbtn[1]==0,"short chord sends no Start");
  printf("ALL PASS\n"); return 0; }
