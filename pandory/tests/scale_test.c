/* Host test of the stream fit used in src/sdl.c: gcc scale_test.c $(sdl2-config --cflags --libs) -o /tmp/scale_test && /tmp/scale_test
   For each output size the 640x480 stream must land centred, aspect kept, whole picture visible. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
static int test(int W, int H, int sw, int sh) {
  SDL_Window* w = SDL_CreateWindow("t", 0, 0, W, H, 0);
  SDL_Renderer* r = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
  SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, sw, sh);
  Uint32* px = malloc(sw * sh * 4); for (int i = 0; i < sw * sh; i++) px[i] = 0xFFFFFFFF;
  SDL_UpdateTexture(t, NULL, px, sw * 4);
  SDL_RenderSetLogicalSize(r, sw, sh);
  SDL_SetRenderDrawColor(r, 0, 0, 0, 255); SDL_RenderClear(r); SDL_RenderCopy(r, t, NULL, NULL);
  SDL_RenderSetLogicalSize(r, 0, 0);
  Uint32* out = malloc(W * H * 4); SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_ARGB8888, out, W * 4);
  int x0 = W, y0 = H, x1 = -1, y1 = -1;
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if ((out[y * W + x] & 0xFFFFFF) > 0x808080) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
  float f = (float)W / sw < (float)H / sh ? (float)W / sw : (float)H / sh;
  int ew = (int)(sw * f), eh = (int)(sh * f), bw = x1 - x0 + 1, bh = y1 - y0 + 1;
  int ok = abs(bw - ew) <= 2 && abs(bh - eh) <= 2 && abs((x0 + x1) - (W - 1)) <= 2 && abs((y0 + y1) - (H - 1)) <= 2;
  printf("%s output %dx%d stream %dx%d: picture %dx%d at (%d,%d), expected %dx%d centred\n", ok ? "PASS" : "FAIL", W, H, sw, sh, bw, bh, x0, y0, ew, eh);
  SDL_DestroyRenderer(r); SDL_DestroyWindow(w); free(px); free(out); return ok;
}
int main(void) {
  SDL_setenv("SDL_VIDEODRIVER", "offscreen", 1); SDL_Init(SDL_INIT_VIDEO);
  int ok = 1;
  ok &= test(640, 480, 640, 480); ok &= test(1280, 720, 640, 480); ok &= test(1280, 720, 1280, 720);
  ok &= test(720, 480, 640, 480); ok &= test(320, 240, 640, 480); ok &= test(1024, 768, 640, 480);
  puts(ok ? "ALL PASS" : "SOME FAILED"); return !ok; }
