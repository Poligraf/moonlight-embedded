/*
 * This file is part of Moonlight Embedded.
 *
 * Copyright (C) 2015 Iwan Timmer
 *
 * Moonlight is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * Moonlight is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Moonlight; if not, see <http://www.gnu.org/licenses/>.
 */

#ifdef HAVE_SDL

#include "sdl.h"
#include "input/sdl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Limelight.h>

static bool done;
static int fullscreen_flags;

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *bmp;

SDL_mutex *mutex;

int sdlCurrentFrame, sdlNextFrame;

void sdl_init(int width, int height, bool fullscreen) {
  sdlCurrentFrame = sdlNextFrame = 0;

  if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
    fprintf(stderr, "Could not initialize SDL - %s\n", SDL_GetError());
    exit(1);
  }

#ifdef PANDORY
  /* CRT / VGA 640x480 / 720p: take the output's own size (no mode switch); the GPU scales the stream below */
  fullscreen_flags = fullscreen?SDL_WINDOW_FULLSCREEN_DESKTOP:0;
#else
  fullscreen_flags = fullscreen?SDL_WINDOW_FULLSCREEN:0;
#endif
  window = SDL_CreateWindow("Moonlight", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, width, height, SDL_WINDOW_OPENGL | fullscreen_flags);
  if(!window) {
    fprintf(stderr, "SDL: could not create window - exiting\n");
    exit(1);
  }

#ifdef PANDORY
  /* Pandora DX: the Mali-400 does YUV->RGB in the GLES2 shader of SDL's renderer; no vsync wait */
  SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
  renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
#else
  renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
#endif
  if (!renderer) {
    printf("SDL_CreateRenderer failed: %s\n", SDL_GetError());
    exit(1);
  }
#ifdef PANDORY
  {
    SDL_RendererInfo ri;
    if (SDL_GetRendererInfo(renderer, &ri) == 0)
      fprintf(stderr, "[pandory] video driver=%s renderer=%s stream=%dx%d\n", SDL_GetCurrentVideoDriver(), ri.name, width, height);
    int ow = width, oh = height;
    SDL_GetRendererOutputSize(renderer, &ow, &oh);
    /* MOONLIGHT_SCALE=fit (default: whole picture, aspect kept, bars) | integer (whole factors only) | stretch (fill) */
    const char* sm = getenv("MOONLIGHT_SCALE");
    if (!sm || !*sm) sm = "fit";
    if (strcmp(sm, "stretch") != 0) {
      SDL_RenderSetLogicalSize(renderer, width, height);
      if (strcmp(sm, "integer") == 0 && ow >= width && oh >= height) SDL_RenderSetIntegerScale(renderer, SDL_TRUE);
    }
    if (ow >= width && oh >= height && !strcmp(sm, "integer")) {
      int n = ow / width < oh / height ? ow / width : oh / height;
      fprintf(stderr, "display: %dx%d, stream %dx%d, integer %dx (%dx%d)\n", ow, oh, width, height, n, n * width, n * height);
    } else {
      float f = (float)ow / width < (float)oh / height ? (float)ow / width : (float)oh / height;
      fprintf(stderr, "display: %dx%d, stream %dx%d, %s %.2fx (%dx%d)\n", ow, oh, width, height, strcmp(sm, "stretch") ? "fit" : "stretch", strcmp(sm, "stretch") ? f : 1.0f, strcmp(sm, "stretch") ? (int)(f * width) : ow, strcmp(sm, "stretch") ? (int)(f * height) : oh);
    }
  }
#endif

  bmp = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_YV12, SDL_TEXTUREACCESS_STREAMING, width, height);
  if (!bmp) {
    fprintf(stderr, "SDL: could not create texture - exiting\n");
    exit(1);
  }

  mutex = SDL_CreateMutex();
  if (!mutex) {
    fprintf(stderr, "Couldn't create mutex\n");
    exit(1);
  }
}

#ifdef PANDORY
/* profile line (MOONLIGHT_PROFILE=1): frames shown / skipped and the render time, every 5 s */
static int prof_on = -1;
static Uint32 prof_t0;
static int prof_shown, prof_skipped;
static Uint64 prof_render_us;
extern volatile long long pandory_dec_us, pandory_dec_max_us; extern volatile int pandory_dec_n;
static void pandory_profile(bool shown, Uint64 render_us) {
  if (prof_on < 0) { prof_on = getenv("MOONLIGHT_PROFILE") != NULL; prof_t0 = SDL_GetTicks(); }
  if (!prof_on) return;
  if (shown) { prof_shown++; prof_render_us += render_us; } else prof_skipped++;
  Uint32 now = SDL_GetTicks();
  if (now - prof_t0 >= 5000) {
    int dn = pandory_dec_n; long long dus = pandory_dec_us, dmax = pandory_dec_max_us;
    pandory_dec_n = 0; pandory_dec_us = 0; pandory_dec_max_us = 0;
    fprintf(stderr, "[profile] shown=%.1f fps skipped=%d render=%.1f ms/frame | decoded=%.1f/s decode avg=%.1f max=%.1f ms\n",
            prof_shown * 1000.0 / (now - prof_t0), prof_skipped, prof_shown ? prof_render_us / 1000.0 / prof_shown : 0.0,
            dn * 1000.0 / (now - prof_t0), dn ? dus / 1000.0 / dn : 0.0, dmax / 1000.0);
    prof_t0 = now; prof_shown = prof_skipped = 0; prof_render_us = 0;
  }
}
#endif

void sdl_loop() {
  SDL_Event event;

  SDL_SetRelativeMouseMode(SDL_TRUE);

  while(!done) {
#ifdef PANDORY
    if (!SDL_WaitEventTimeout(&event, 30)) {
      if (sdlinput_pandory_tick()) { fprintf(stderr, "[pandory] 1+2 held: leaving the stream\n"); done = true; }
      continue;
    }
    if (sdlinput_pandory_tick()) { fprintf(stderr, "[pandory] 1+2 held: leaving the stream\n"); done = true; }
#else
    if (!SDL_WaitEvent(&event)) break;
#endif
    switch (sdlinput_handle_event(window, &event)) {
    case SDL_QUIT_APPLICATION:
      done = true;
      break;
    case SDL_TOGGLE_FULLSCREEN:
      fullscreen_flags ^= SDL_WINDOW_FULLSCREEN;
      SDL_SetWindowFullscreen(window, fullscreen_flags);
      break;
    case SDL_MOUSE_GRAB:
      SDL_ShowCursor(SDL_ENABLE);
      SDL_SetRelativeMouseMode(SDL_TRUE);
      break;
    case SDL_MOUSE_UNGRAB:
      SDL_SetRelativeMouseMode(SDL_FALSE);
      SDL_ShowCursor(SDL_DISABLE);
      break;
    default:
      if (event.type == SDL_QUIT)
        done = true;
      else if (event.type == SDL_USEREVENT) {
        if (event.user.code == SDL_CODE_FRAME) {
          if (++sdlCurrentFrame <= sdlNextFrame - SDL_BUFFER_FRAMES) {
            //Skip frame
#ifdef PANDORY
            pandory_profile(false, 0);
#endif
          } else if (SDL_LockMutex(mutex) == 0) {
            Uint8** data = ((Uint8**) event.user.data1);
            int* linesize = ((int*) event.user.data2);
            SDL_UpdateYUVTexture(bmp, NULL, data[0], linesize[0], data[1], linesize[1], data[2], linesize[2]);
            SDL_UnlockMutex(mutex);
#ifdef PANDORY
            Uint64 t_us = SDL_GetPerformanceCounter();
#endif
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, bmp, NULL, NULL);
            SDL_RenderPresent(renderer);
#ifdef PANDORY
            pandory_profile(true, (SDL_GetPerformanceCounter() - t_us) * 1000000ULL / SDL_GetPerformanceFrequency());
#endif
          } else
            fprintf(stderr, "Couldn't lock mutex\n");
        }
      }
    }
  }

  SDL_DestroyWindow(window);
  SDL_Quit();
}

#endif /* HAVE_SDL */
