/*
 * This file is part of Moonlight Embedded.
 *
 * Copyright (C) 2015-2017 Iwan Timmer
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

#include "sdl.h"
#include "../sdl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Limelight.h>

#define ACTION_MODIFIERS (MODIFIER_SHIFT|MODIFIER_ALT|MODIFIER_CTRL)
#define QUIT_KEY SDLK_q
#define QUIT_BUTTONS (PLAY_FLAG|BACK_FLAG|LB_FLAG|RB_FLAG)
#define FULLSCREEN_KEY SDLK_f
#define UNGRAB_KEY SDLK_z

static const int SDL_TO_LI_BUTTON_MAP[] = {
  A_FLAG, B_FLAG, X_FLAG, Y_FLAG,
  BACK_FLAG, SPECIAL_FLAG, PLAY_FLAG,
  LS_CLK_FLAG, RS_CLK_FLAG,
  LB_FLAG, RB_FLAG,
  UP_FLAG, DOWN_FLAG, LEFT_FLAG, RIGHT_FLAG,
  MISC_FLAG,
  PADDLE1_FLAG, PADDLE2_FLAG, PADDLE3_FLAG, PADDLE4_FLAG,
  TOUCHPAD_FLAG,
};

typedef struct _GAMEPAD_STATE {
  unsigned char leftTrigger, rightTrigger;
  short leftStickX, leftStickY;
  short rightStickX, rightStickY;
  int buttons;
  SDL_JoystickID sdl_id;
  SDL_GameController* controller;
#if !SDL_VERSION_ATLEAST(2, 0, 9)
  SDL_Haptic* haptic;
  int haptic_effect_id;
#endif
  short id;
  bool initialized;
} GAMEPAD_STATE, *PGAMEPAD_STATE;

// Limited by number of bits in activeGamepadMask
#define MAX_GAMEPADS 16

static GAMEPAD_STATE gamepads[MAX_GAMEPADS];
#ifdef PANDORY
static void pandory_init(void);
#endif

static int activeGamepadMask = 0;

int sdl_gamepads = 0;

#define VK_0 0x30
#define VK_A 0x41

// These are real Windows VK_* codes
#ifndef VK_F1
#define VK_F1 0x70
#define VK_F13 0x7C
#define VK_NUMPAD0 0x60
#endif

int vk_for_sdl_scancode(SDL_Scancode scancode) {
  // Set keycode. We explicitly use scancode here because GFE will try to correct
  // for AZERTY layouts on the host but it depends on receiving VK_ values matching
  // a QWERTY layout to work.
  if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9) {
    // SDL defines SDL_SCANCODE_0 > SDL_SCANCODE_9, so we need to handle that manually
    return (scancode - SDL_SCANCODE_1) + VK_0 + 1;
  }
  else if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z) {
    return (scancode - SDL_SCANCODE_A) + VK_A;
  }
  else if (scancode >= SDL_SCANCODE_F1 && scancode <= SDL_SCANCODE_F12) {
    return (scancode - SDL_SCANCODE_F1) + VK_F1;
  }
  else if (scancode >= SDL_SCANCODE_F13 && scancode <= SDL_SCANCODE_F24) {
    return (scancode - SDL_SCANCODE_F13) + VK_F13;
  }
  else if (scancode >= SDL_SCANCODE_KP_1 && scancode <= SDL_SCANCODE_KP_9) {
    // SDL defines SDL_SCANCODE_KP_0 > SDL_SCANCODE_KP_9, so we need to handle that manually
    return (scancode - SDL_SCANCODE_KP_1) + VK_NUMPAD0 + 1;
  }
  else {
    switch (scancode) {
    case SDL_SCANCODE_BACKSPACE:
        return 0x08;

    case SDL_SCANCODE_TAB:
        return 0x09;

    case SDL_SCANCODE_CLEAR:
        return 0x0C;

    case SDL_SCANCODE_KP_ENTER:
    case SDL_SCANCODE_RETURN:
        return 0x0D;

    case SDL_SCANCODE_PAUSE:
        return 0x13;

    case SDL_SCANCODE_CAPSLOCK:
        return 0x14;

    case SDL_SCANCODE_ESCAPE:
        return 0x1B;

    case SDL_SCANCODE_SPACE:
        return 0x20;

    case SDL_SCANCODE_PAGEUP:
        return 0x21;

    case SDL_SCANCODE_PAGEDOWN:
        return 0x22;

    case SDL_SCANCODE_END:
        return 0x23;

    case SDL_SCANCODE_HOME:
        return 0x24;

    case SDL_SCANCODE_LEFT:
        return 0x25;

    case SDL_SCANCODE_UP:
        return 0x26;

    case SDL_SCANCODE_RIGHT:
        return 0x27;

    case SDL_SCANCODE_DOWN:
        return 0x28;

    case SDL_SCANCODE_SELECT:
        return 0x29;

    case SDL_SCANCODE_EXECUTE:
        return 0x2B;

    case SDL_SCANCODE_PRINTSCREEN:
        return 0x2C;

    case SDL_SCANCODE_INSERT:
        return 0x2D;

    case SDL_SCANCODE_DELETE:
        return 0x2E;

    case SDL_SCANCODE_HELP:
        return 0x2F;

    case SDL_SCANCODE_KP_0:
        // See comment above about why we only handle SDL_SCANCODE_KP_0 here
        return VK_NUMPAD0;

    case SDL_SCANCODE_0:
        // See comment above about why we only handle SDL_SCANCODE_0 here
        return VK_0;

    case SDL_SCANCODE_KP_MULTIPLY:
        return 0x6A;

    case SDL_SCANCODE_KP_PLUS:
        return 0x6B;

    case SDL_SCANCODE_KP_COMMA:
        return 0x6C;

    case SDL_SCANCODE_KP_MINUS:
        return 0x6D;

    case SDL_SCANCODE_KP_PERIOD:
        return 0x6E;

    case SDL_SCANCODE_KP_DIVIDE:
        return 0x6F;

    case SDL_SCANCODE_NUMLOCKCLEAR:
        return 0x90;

    case SDL_SCANCODE_SCROLLLOCK:
        return 0x91;

    case SDL_SCANCODE_LSHIFT:
        return 0xA0;

    case SDL_SCANCODE_RSHIFT:
        return 0xA1;

    case SDL_SCANCODE_LCTRL:
        return 0xA2;

    case SDL_SCANCODE_RCTRL:
        return 0xA3;

    case SDL_SCANCODE_LALT:
        return 0xA4;

    case SDL_SCANCODE_RALT:
        return 0xA5;

    case SDL_SCANCODE_LGUI:
        return 0x5B;

    case SDL_SCANCODE_RGUI:
        return 0x5C;

    case SDL_SCANCODE_APPLICATION:
        return 0x5D;

    case SDL_SCANCODE_AC_BACK:
        return 0xA6;

    case SDL_SCANCODE_AC_FORWARD:
        return 0xA7;

    case SDL_SCANCODE_AC_REFRESH:
        return 0xA8;

    case SDL_SCANCODE_AC_STOP:
        return 0xA9;

    case SDL_SCANCODE_AC_SEARCH:
        return 0xAA;

    case SDL_SCANCODE_AC_BOOKMARKS:
        return 0xAB;

    case SDL_SCANCODE_AC_HOME:
        return 0xAC;

    case SDL_SCANCODE_SEMICOLON:
        return 0xBA;

    case SDL_SCANCODE_EQUALS:
        return 0xBB;

    case SDL_SCANCODE_COMMA:
        return 0xBC;

    case SDL_SCANCODE_MINUS:
        return 0xBD;

    case SDL_SCANCODE_PERIOD:
        return 0xBE;

    case SDL_SCANCODE_SLASH:
        return 0xBF;

    case SDL_SCANCODE_GRAVE:
        return 0xC0;

    case SDL_SCANCODE_LEFTBRACKET:
        return 0xDB;

    case SDL_SCANCODE_BACKSLASH:
        return 0xDC;

    case SDL_SCANCODE_RIGHTBRACKET:
        return 0xDD;

    case SDL_SCANCODE_APOSTROPHE:
        return 0xDE;

    case SDL_SCANCODE_NONUSBACKSLASH:
        return 0xE2;

    default:
        return 0;
    }
  }
}

static void send_controller_arrival(PGAMEPAD_STATE state) {
#if SDL_VERSION_ATLEAST(2, 0, 18)
  unsigned int supportedButtonFlags = 0;
  unsigned short capabilities = 0;
  unsigned char type = LI_CTYPE_UNKNOWN;

  for (int i = 0; i < SDL_arraysize(SDL_TO_LI_BUTTON_MAP); i++) {
    if (SDL_GameControllerHasButton(state->controller, (SDL_GameControllerButton)i)) {
        supportedButtonFlags |= SDL_TO_LI_BUTTON_MAP[i];
    }
  }

  if (SDL_GameControllerGetBindForAxis(state->controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT).bindType == SDL_CONTROLLER_BINDTYPE_AXIS ||
      SDL_GameControllerGetBindForAxis(state->controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT).bindType == SDL_CONTROLLER_BINDTYPE_AXIS)
    capabilities |= LI_CCAP_ANALOG_TRIGGERS;
  if (SDL_GameControllerHasRumble(state->controller))
    capabilities |= LI_CCAP_RUMBLE;
  if (SDL_GameControllerHasRumbleTriggers(state->controller))
    capabilities |= LI_CCAP_TRIGGER_RUMBLE;
  if (SDL_GameControllerGetNumTouchpads(state->controller) > 0)
    capabilities |= LI_CCAP_TOUCHPAD;
  if (SDL_GameControllerHasSensor(state->controller, SDL_SENSOR_ACCEL))
    capabilities |= LI_CCAP_ACCEL;
  if (SDL_GameControllerHasSensor(state->controller, SDL_SENSOR_GYRO))
    capabilities |= LI_CCAP_GYRO;
  if (SDL_GameControllerHasLED(state->controller))
    capabilities |= LI_CCAP_RGB_LED;

  switch (SDL_GameControllerGetType(state->controller)) {
  case SDL_CONTROLLER_TYPE_XBOX360:
  case SDL_CONTROLLER_TYPE_XBOXONE:
    type = LI_CTYPE_XBOX;
    break;
  case SDL_CONTROLLER_TYPE_PS3:
  case SDL_CONTROLLER_TYPE_PS4:
  case SDL_CONTROLLER_TYPE_PS5:
    type = LI_CTYPE_PS;
    break;
  case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
#if SDL_VERSION_ATLEAST(2, 24, 0)
  case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
  case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
  case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
#endif
    type = LI_CTYPE_NINTENDO;
    break;
  }

  LiSendControllerArrivalEvent(state->id, activeGamepadMask, type, supportedButtonFlags, capabilities);
#endif
}

static PGAMEPAD_STATE get_gamepad(SDL_JoystickID sdl_id, bool add) {
  // See if a gamepad already exists
  for (int i = 0;i<MAX_GAMEPADS;i++) {
    if (gamepads[i].initialized && gamepads[i].sdl_id == sdl_id)
      return &gamepads[i];
  }

  if (!add)
    return NULL;

  for (int i = 0;i<MAX_GAMEPADS;i++) {
    if (!gamepads[i].initialized) {
      gamepads[i].sdl_id = sdl_id;
      gamepads[i].id = i;
      gamepads[i].initialized = true;

      activeGamepadMask |= (1 << i);

      return &gamepads[i];
    }
  }

  return &gamepads[0];
}

static void add_gamepad(int joystick_index) {
  SDL_GameController* controller = SDL_GameControllerOpen(joystick_index);
  if (!controller) {
    fprintf(stderr, "Could not open gamecontroller %i: %s\n", joystick_index, SDL_GetError());
    return;
  }

  SDL_Joystick* joystick = SDL_GameControllerGetJoystick(controller);
  SDL_JoystickID joystick_id = SDL_JoystickInstanceID(joystick);

  // Check if we have already set up a state for this gamepad
  PGAMEPAD_STATE state = get_gamepad(joystick_id, false);
  if (state) {
    // This was probably a gamepad added during initialization, so we've already
    // got state set up. However, we still need to inform the host about it, since
    // we couldn't do that during initialization (since we weren't connected yet).
    send_controller_arrival(state);

    SDL_GameControllerClose(controller);
    return;
  }

  // Create a new gamepad state
  state = get_gamepad(joystick_id, true);
  state->controller = controller;

#if !SDL_VERSION_ATLEAST(2, 0, 9)
  state->haptic = SDL_HapticOpenFromJoystick(joystick);
  if (state->haptic && (SDL_HapticQuery(state->haptic) & SDL_HAPTIC_LEFTRIGHT) == 0) {
    SDL_HapticClose(state->haptic);
    state->haptic = NULL;
  }
  state->haptic_effect_id = -1;
#endif

  // Send the controller arrival event to the host
  send_controller_arrival(state);

  sdl_gamepads++;
}

static void remove_gamepad(SDL_JoystickID sdl_id) {
  for (int i = 0;i<MAX_GAMEPADS;i++) {
    if (gamepads[i].initialized && gamepads[i].sdl_id == sdl_id) {
#if !SDL_VERSION_ATLEAST(2, 0, 9)
      if (gamepads[i].haptic_effect_id >= 0) {
        SDL_HapticDestroyEffect(gamepads[i].haptic, gamepads[i].haptic_effect_id);
      }

      if (gamepads[i].haptic) {
        SDL_HapticClose(gamepads[i].haptic);
      }
#endif

      SDL_GameControllerClose(gamepads[i].controller);

      // This will cause disconnection of the virtual controller on the host PC
      activeGamepadMask &= ~(1 << i);
      LiSendMultiControllerEvent(i, activeGamepadMask, 0, 0, 0, 0, 0, 0, 0);

      memset(&gamepads[i], 0, sizeof(*gamepads));
      sdl_gamepads--;
      break;
    }
  }
}

void sdlinput_init(char* mappings) {
  memset(gamepads, 0, sizeof(gamepads));
#ifdef PANDORY
  pandory_init();
#endif

  SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
#if !SDL_VERSION_ATLEAST(2, 0, 9)
  SDL_InitSubSystem(SDL_INIT_HAPTIC);
#endif
  SDL_GameControllerAddMappingsFromFile(mappings);

  // Add game controllers here to ensure an accurate count
  // goes to the host when starting a new session.
  for (int i = 0; i < SDL_NumJoysticks(); ++i) {
    if (SDL_IsGameController(i))
      add_gamepad(i);
  }
}


#ifdef PANDORY
/* ---- Pandora DX cabinet: the keys act as TWO virtual Xbox pads (player 1 = pad 0, player 2 = pad 1) -------
 * Plain keys:  P1: arrows = left stick, A B C D E F = A B X Y LB RB, I = Back.
 *              P2: PgUp/PgDn/Home/End = left stick, K L M N O P = A B X Y LB RB, 9 = Back.
 * START is also a shift key (so a cabinet without Select reaches every button): hold your Start and press
 *   button 1 = left trigger, 2 = right trigger, 3 = left-stick click, 4 = right-stick click, 5 = Back, 6 = Guide,
 *   direction = D-pad.
 * A Start tap (pressed and released with no shifted key) is sent as a Start press on release (about 100 ms long).
 * Holding both Starts for 1.5 s quits the stream. */
#define PANDORY_QUIT_MS 1500
#define PANDORY_PAD_MS 100
#define PANDORY_PADS 2
enum { PK_NONE, PK_BTN, PK_STICK, PK_DPAD, PK_LT, PK_RT };
struct pandory_out { signed char n, kind; int val; };
static GAMEPAD_STATE* pandory_pad[PANDORY_PADS];
static bool pandory_dirs[PANDORY_PADS][4];   /* stick: up down left right */
static bool pandory_start[PANDORY_PADS];     /* Start key is down (shift layer) */
static bool pandory_combo[PANDORY_PADS];     /* a shifted key was used while Start was down */
static Uint32 pandory_pulse_end[PANDORY_PADS];
static struct pandory_out pandory_active[SDL_NUM_SCANCODES];
static Uint32 pandory_chord_since;

static void pandory_send(int n) {
  GAMEPAD_STATE* g = pandory_pad[n];
  if (!g) return;
  g->leftStickX = (pandory_dirs[n][3] ? 32767 : 0) - (pandory_dirs[n][2] ? 32767 : 0);
  g->leftStickY = (pandory_dirs[n][0] ? 32767 : 0) - (pandory_dirs[n][1] ? 32767 : 0);
  LiSendMultiControllerEvent(g->id, activeGamepadMask, g->buttons, g->leftTrigger, g->rightTrigger, g->leftStickX, g->leftStickY, g->rightStickX, g->rightStickY);
}

static void pandory_init(void) {
  /* Slots 0 and 1 are the cabinet's two players; real controllers plugged in later take the next slots. */
  for (int n = 0; n < PANDORY_PADS; n++) {
    gamepads[n].initialized = true;
    gamepads[n].sdl_id = -1000 - n;
    gamepads[n].id = n;
    activeGamepadMask |= (1 << n);
    sdl_gamepads++;
    pandory_pad[n] = &gamepads[n];
  }
  fprintf(stderr, "[pandory] cabinet keys act as gamepads 0 (player 1) and 1 (player 2); Start = shift layer\n");
}

/* plain mapping; slot = 0..5 for the six buttons, 0..3 for directions (up down left right) */
static bool pandory_lookup(SDL_Scancode sc, int* n, int* dir, int* slot, int* special) {
  static const int btn[6] = { A_FLAG, B_FLAG, X_FLAG, Y_FLAG, LB_FLAG, RB_FLAG };
  *n = -1; *dir = -1; *slot = -1; *special = 0;
  switch (sc) {
  case SDL_SCANCODE_UP: *n = 0; *dir = 0; return true;
  case SDL_SCANCODE_DOWN: *n = 0; *dir = 1; return true;
  case SDL_SCANCODE_LEFT: *n = 0; *dir = 2; return true;
  case SDL_SCANCODE_RIGHT: *n = 0; *dir = 3; return true;
  case SDL_SCANCODE_A: *n = 0; *slot = 0; return true;
  case SDL_SCANCODE_B: *n = 0; *slot = 1; return true;
  case SDL_SCANCODE_C: *n = 0; *slot = 2; return true;
  case SDL_SCANCODE_D: *n = 0; *slot = 3; return true;
  case SDL_SCANCODE_E: *n = 0; *slot = 4; return true;
  case SDL_SCANCODE_F: *n = 0; *slot = 5; return true;
  case SDL_SCANCODE_I: *n = 0; *special = BACK_FLAG; return true;
  case SDL_SCANCODE_1: *n = 0; *special = PLAY_FLAG; return true;
  case SDL_SCANCODE_PAGEUP: *n = 1; *dir = 0; return true;
  case SDL_SCANCODE_PAGEDOWN: *n = 1; *dir = 1; return true;
  case SDL_SCANCODE_HOME: *n = 1; *dir = 2; return true;
  case SDL_SCANCODE_END: *n = 1; *dir = 3; return true;
  case SDL_SCANCODE_K: *n = 1; *slot = 0; return true;
  case SDL_SCANCODE_L: *n = 1; *slot = 1; return true;
  case SDL_SCANCODE_M: *n = 1; *slot = 2; return true;
  case SDL_SCANCODE_N: *n = 1; *slot = 3; return true;
  case SDL_SCANCODE_O: *n = 1; *slot = 4; return true;
  case SDL_SCANCODE_P: *n = 1; *slot = 5; return true;
  case SDL_SCANCODE_9: *n = 1; *special = BACK_FLAG; return true;
  case SDL_SCANCODE_2: *n = 1; *special = PLAY_FLAG; return true;
  default: return false;
  }
}

static void pandory_apply(const struct pandory_out* o, bool down) {
  GAMEPAD_STATE* g = pandory_pad[o->n];
  switch (o->kind) {
  case PK_BTN: case PK_DPAD: if (down) g->buttons |= o->val; else g->buttons &= ~o->val; break;
  case PK_STICK: pandory_dirs[(int)o->n][o->val] = down; break;
  case PK_LT: g->leftTrigger = down ? 255 : 0; break;
  case PK_RT: g->rightTrigger = down ? 255 : 0; break;
  }
  pandory_send(o->n);
}

/* returns true when the key was a cabinet key (never forwarded to the host as a keyboard key) */
static bool pandory_key(SDL_Scancode sc, bool down) {
  static const int btn[6] = { A_FLAG, B_FLAG, X_FLAG, Y_FLAG, LB_FLAG, RB_FLAG };
  static const int dpad[4] = { UP_FLAG, DOWN_FLAG, LEFT_FLAG, RIGHT_FLAG };
  int n, dir, slot, special;
  if (!pandory_lookup(sc, &n, &dir, &slot, &special)) return false;

  if (!down) {                                   /* release: undo exactly what the press did */
    if (special == PLAY_FLAG) {
      bool tap = !pandory_combo[n];
      pandory_start[n] = false;
      pandory_chord_since = 0;
      if (tap) {                                   /* Start tap: press now, release after PANDORY_PAD_MS */
        pandory_pad[n]->buttons |= PLAY_FLAG;
        pandory_pulse_end[n] = SDL_GetTicks() + PANDORY_PAD_MS; if (!pandory_pulse_end[n]) pandory_pulse_end[n] = 1;
        pandory_send(n);
      }
    } else if (pandory_active[sc].kind != PK_NONE) {
      pandory_apply(&pandory_active[sc], false);
      pandory_active[sc].kind = PK_NONE;
    }
    return true;
  }

  struct pandory_out o;
  o.n = n; o.kind = PK_NONE; o.val = 0;
  if (special == PLAY_FLAG) {                    /* Start down: shift layer on, nothing sent yet */
    pandory_start[n] = true;
    pandory_combo[n] = false;
    if (pandory_start[0] && pandory_start[1]) {   /* the quit chord: neither Start is sent when let go */
      pandory_combo[0] = pandory_combo[1] = true;
      if (!pandory_chord_since) pandory_chord_since = SDL_GetTicks() | 1;
    }
    return true;
  }
  if (special) { o.kind = PK_BTN; o.val = special; }
  else if (pandory_start[n]) {                   /* shifted */
    pandory_combo[n] = true;
    if (dir >= 0) { o.kind = PK_DPAD; o.val = dpad[dir]; }
    else switch (slot) {
      case 0: o.kind = PK_LT; break;
      case 1: o.kind = PK_RT; break;
      case 2: o.kind = PK_BTN; o.val = LS_CLK_FLAG; break;
      case 3: o.kind = PK_BTN; o.val = RS_CLK_FLAG; break;
      case 4: o.kind = PK_BTN; o.val = BACK_FLAG; break;
      default: o.kind = PK_BTN; o.val = SPECIAL_FLAG; break;
    }
  } else if (dir >= 0) { o.kind = PK_STICK; o.val = dir; }
  else { o.kind = PK_BTN; o.val = btn[slot]; }
  pandory_active[sc] = o;
  pandory_apply(&o, true);
  return true;
}

/* called from the main loop about every 100 ms: ends Start pulses; true = leave the stream */
bool sdlinput_pandory_tick(void) {
  Uint32 now = SDL_GetTicks();
  for (int n = 0; n < PANDORY_PADS; n++)
    if (pandory_pulse_end[n] && (Sint32)(now - pandory_pulse_end[n]) >= 0) {
      pandory_pulse_end[n] = 0;
      pandory_pad[n]->buttons &= ~PLAY_FLAG;
      pandory_send(n);
    }
  return pandory_chord_since && (Uint32)(now - pandory_chord_since) >= PANDORY_QUIT_MS;
}
#endif /* PANDORY */

int sdlinput_handle_event(SDL_Window* window, SDL_Event* event) {
  int button = 0;
  unsigned char touchEventType;
  PGAMEPAD_STATE gamepad;
  switch (event->type) {
  case SDL_MOUSEMOTION:
    if (SDL_GetRelativeMouseMode())
      LiSendMouseMoveEvent(event->motion.xrel, event->motion.yrel);
    else {
      int w, h;
      SDL_GetWindowSize(window, &w, &h);
      LiSendMousePositionEvent(event->motion.x, event->motion.y, w, h);
    }
    break;
  case SDL_MOUSEWHEEL:
#if SDL_VERSION_ATLEAST(2, 0, 18)
    LiSendHighResHScrollEvent((short)(event->wheel.preciseX * 120)); // WHEEL_DELTA
    LiSendHighResScrollEvent((short)(event->wheel.preciseY * 120)); // WHEEL_DELTA
#else
    LiSendHScrollEvent(event->wheel.x);
    LiSendScrollEvent(event->wheel.y);
#endif
    break;
  case SDL_MOUSEBUTTONUP:
  case SDL_MOUSEBUTTONDOWN:
    switch (event->button.button) {
    case SDL_BUTTON_LEFT:
      button = BUTTON_LEFT;
      break;
    case SDL_BUTTON_MIDDLE:
      button = BUTTON_MIDDLE;
      break;
    case SDL_BUTTON_RIGHT:
      button = BUTTON_RIGHT;
      break;
    case SDL_BUTTON_X1:
      button = BUTTON_X1;
      break;
    case SDL_BUTTON_X2:
      button = BUTTON_X2;
      break;
    }

    if (button != 0)
      LiSendMouseButtonEvent(event->type==SDL_MOUSEBUTTONDOWN?BUTTON_ACTION_PRESS:BUTTON_ACTION_RELEASE, button);

    return 0;
  case SDL_KEYDOWN:
  case SDL_KEYUP:
#ifdef PANDORY
    if (event->key.repeat)
      return SDL_NOTHING;
    {
      bool used = pandory_key(event->key.keysym.scancode, event->type == SDL_KEYDOWN);
      if (getenv("MOONLIGHT_PROFILE"))
        fprintf(stderr, "[key] %s %s scancode=%d %s\n", event->type == SDL_KEYDOWN ? "down" : "up  ",
                SDL_GetScancodeName(event->key.keysym.scancode), (int)event->key.keysym.scancode, used ? "" : "(NOT MAPPED)");
    }
    return SDL_NOTHING; /* the cabinet has no keyboard: nothing is typed on the host */
#endif
    button = vk_for_sdl_scancode(event->key.keysym.scancode);

    int modifiers = 0;
    if (event->key.keysym.mod & KMOD_CTRL) {
      modifiers |= MODIFIER_CTRL;
    }
    if (event->key.keysym.mod & KMOD_ALT) {
      modifiers |= MODIFIER_ALT;
    }
    if (event->key.keysym.mod & KMOD_SHIFT) {
      modifiers |= MODIFIER_SHIFT;
    }
    if (event->key.keysym.mod & KMOD_GUI) {
      modifiers |= MODIFIER_META;
    }

    LiSendKeyboardEvent(0x80 << 8 | button, event->type==SDL_KEYDOWN?KEY_ACTION_DOWN:KEY_ACTION_UP, modifiers);

    // Quit the stream if all the required quit keys are down
    if ((modifiers & ACTION_MODIFIERS) == ACTION_MODIFIERS && event->key.keysym.sym == QUIT_KEY && event->type==SDL_KEYUP)
      return SDL_QUIT_APPLICATION;
    else if ((modifiers & ACTION_MODIFIERS) == ACTION_MODIFIERS && event->key.keysym.sym == FULLSCREEN_KEY && event->type==SDL_KEYUP)
      return SDL_TOGGLE_FULLSCREEN;
    else if ((modifiers & ACTION_MODIFIERS) == ACTION_MODIFIERS && event->key.keysym.sym == UNGRAB_KEY && event->type==SDL_KEYUP)
      return SDL_GetRelativeMouseMode() ? SDL_MOUSE_UNGRAB : SDL_MOUSE_GRAB;
    break;
  case SDL_FINGERDOWN:
  case SDL_FINGERMOTION:
  case SDL_FINGERUP:
    switch (event->type) {
    case SDL_FINGERDOWN:
        touchEventType = LI_TOUCH_EVENT_DOWN;
        break;
    case SDL_FINGERMOTION:
        touchEventType = LI_TOUCH_EVENT_MOVE;
        break;
    case SDL_FINGERUP:
        touchEventType = LI_TOUCH_EVENT_UP;
        break;
    default:
        return SDL_NOTHING;
    }

    // These are already window-relative normalized coordinates, so we just need to clamp them
    event->tfinger.x = SDL_max(SDL_min(1.0f, event->tfinger.x), 0.0f);
    event->tfinger.y = SDL_max(SDL_min(1.0f, event->tfinger.y), 0.0f);

    LiSendTouchEvent(touchEventType, event->tfinger.fingerId, event->tfinger.x, event->tfinger.y,
                     event->tfinger.pressure, 0.0f, 0.0f, LI_ROT_UNKNOWN);
    break;
  case SDL_CONTROLLERAXISMOTION:
    gamepad = get_gamepad(event->caxis.which, false);
    if (!gamepad)
      return SDL_NOTHING;
    switch (event->caxis.axis) {
    case SDL_CONTROLLER_AXIS_LEFTX:
      gamepad->leftStickX = event->caxis.value;
      break;
    case SDL_CONTROLLER_AXIS_LEFTY:
      gamepad->leftStickY = -SDL_max(event->caxis.value, (short)-32767);
      break;
    case SDL_CONTROLLER_AXIS_RIGHTX:
      gamepad->rightStickX = event->caxis.value;
      break;
    case SDL_CONTROLLER_AXIS_RIGHTY:
      gamepad->rightStickY = -SDL_max(event->caxis.value, (short)-32767);
      break;
    case SDL_CONTROLLER_AXIS_TRIGGERLEFT:
      gamepad->leftTrigger = (unsigned char)(event->caxis.value * 255UL / 32767);
      break;
    case SDL_CONTROLLER_AXIS_TRIGGERRIGHT:
      gamepad->rightTrigger = (unsigned char)(event->caxis.value * 255UL / 32767);
      break;
    default:
      return SDL_NOTHING;
    }
    LiSendMultiControllerEvent(gamepad->id, activeGamepadMask, gamepad->buttons, gamepad->leftTrigger, gamepad->rightTrigger, gamepad->leftStickX, gamepad->leftStickY, gamepad->rightStickX, gamepad->rightStickY);
    break;
  case SDL_CONTROLLERBUTTONDOWN:
  case SDL_CONTROLLERBUTTONUP:
    gamepad = get_gamepad(event->cbutton.which, false);
    if (!gamepad)
      return SDL_NOTHING;
    if (event->cbutton.button >= SDL_arraysize(SDL_TO_LI_BUTTON_MAP))
      return SDL_NOTHING;

    if (event->type == SDL_CONTROLLERBUTTONDOWN)
      gamepad->buttons |= SDL_TO_LI_BUTTON_MAP[event->cbutton.button];
    else
      gamepad->buttons &= ~SDL_TO_LI_BUTTON_MAP[event->cbutton.button];

    if ((gamepad->buttons & QUIT_BUTTONS) == QUIT_BUTTONS)
      return SDL_QUIT_APPLICATION;

    LiSendMultiControllerEvent(gamepad->id, activeGamepadMask, gamepad->buttons, gamepad->leftTrigger, gamepad->rightTrigger, gamepad->leftStickX, gamepad->leftStickY, gamepad->rightStickX, gamepad->rightStickY);
    break;
  case SDL_CONTROLLERDEVICEADDED:
    add_gamepad(event->cdevice.which);
    break;
  case SDL_CONTROLLERDEVICEREMOVED:
    remove_gamepad(event->cdevice.which);
    break;
#if SDL_VERSION_ATLEAST(2, 0, 14)
  case SDL_CONTROLLERSENSORUPDATE:
    gamepad = get_gamepad(event->csensor.which, false);
    if (!gamepad)
      return SDL_NOTHING;
    switch (event->csensor.sensor) {
    case SDL_SENSOR_ACCEL:
      LiSendControllerMotionEvent(gamepad->id, LI_MOTION_TYPE_ACCEL, event->csensor.data[0], event->csensor.data[1], event->csensor.data[2]);
      break;
    case SDL_SENSOR_GYRO:
      // Convert rad/s to deg/s
      LiSendControllerMotionEvent(gamepad->id, LI_MOTION_TYPE_GYRO,
                                  event->csensor.data[0] * 57.2957795f,
                                  event->csensor.data[1] * 57.2957795f,
                                  event->csensor.data[2] * 57.2957795f);
      break;
    }
    break;
  case SDL_CONTROLLERTOUCHPADDOWN:
  case SDL_CONTROLLERTOUCHPADUP:
  case SDL_CONTROLLERTOUCHPADMOTION:
    gamepad = get_gamepad(event->ctouchpad.which, false);
    if (!gamepad)
      return SDL_NOTHING;
    switch (event->type) {
    case SDL_CONTROLLERTOUCHPADDOWN:
      touchEventType = LI_TOUCH_EVENT_DOWN;
      break;
    case SDL_CONTROLLERTOUCHPADUP:
      touchEventType = LI_TOUCH_EVENT_UP;
      break;
    case SDL_CONTROLLERTOUCHPADMOTION:
      touchEventType = LI_TOUCH_EVENT_MOVE;
      break;
    default:
      return SDL_NOTHING;
    }
    LiSendControllerTouchEvent(gamepad->id, touchEventType, event->ctouchpad.finger,
                               event->ctouchpad.x, event->ctouchpad.y, event->ctouchpad.pressure);
    break;
#endif
  }

  return SDL_NOTHING;
}

void sdlinput_rumble(unsigned short controller_id, unsigned short low_freq_motor, unsigned short high_freq_motor) {
  if (controller_id >= MAX_GAMEPADS)
    return;

  PGAMEPAD_STATE state = &gamepads[controller_id];

  if (!state->initialized)
    return;

#if SDL_VERSION_ATLEAST(2, 0, 9)
  SDL_GameControllerRumble(state->controller, low_freq_motor, high_freq_motor, 30000);
#else
  SDL_Haptic* haptic = state->haptic;
  if (!haptic)
    return;

  if (state->haptic_effect_id >= 0)
    SDL_HapticDestroyEffect(haptic, state->haptic_effect_id);

  if (low_freq_motor == 0 && high_freq_motor == 0)
    return;

  SDL_HapticEffect effect;
  SDL_memset(&effect, 0, sizeof(effect));
  effect.type = SDL_HAPTIC_LEFTRIGHT;
  effect.leftright.length = SDL_HAPTIC_INFINITY;

  // SDL haptics range from 0-32767 but XInput uses 0-65535, so divide by 2 to correct for SDL's scaling
  effect.leftright.large_magnitude = low_freq_motor / 2;
  effect.leftright.small_magnitude = high_freq_motor / 2;

  state->haptic_effect_id = SDL_HapticNewEffect(haptic, &effect);
  if (state->haptic_effect_id >= 0)
    SDL_HapticRunEffect(haptic, state->haptic_effect_id, 1);
#endif
}

void sdlinput_rumble_triggers(unsigned short controller_id, unsigned short left_trigger, unsigned short right_trigger) {
  PGAMEPAD_STATE state = &gamepads[controller_id];

  if (!state->initialized)
    return;

#if SDL_VERSION_ATLEAST(2, 0, 14)
  SDL_GameControllerRumbleTriggers(state->controller, left_trigger, right_trigger, 30000);
#endif
}

void sdlinput_set_motion_event_state(unsigned short controller_id, unsigned char motion_type, unsigned short report_rate_hz) {
  PGAMEPAD_STATE state = &gamepads[controller_id];

  if (!state->initialized)
    return;

#if SDL_VERSION_ATLEAST(2, 0, 14)
  switch (motion_type) {
  case LI_MOTION_TYPE_ACCEL:
    SDL_GameControllerSetSensorEnabled(state->controller, SDL_SENSOR_ACCEL, report_rate_hz ? SDL_TRUE : SDL_FALSE);
    break;
  case LI_MOTION_TYPE_GYRO:
    SDL_GameControllerSetSensorEnabled(state->controller, SDL_SENSOR_GYRO, report_rate_hz ? SDL_TRUE : SDL_FALSE);
    break;
  }
#endif
}

void sdlinput_set_controller_led(unsigned short controller_id, unsigned char r, unsigned char g, unsigned char b) {
  PGAMEPAD_STATE state = &gamepads[controller_id];

  if (!state->initialized)
    return;

#if SDL_VERSION_ATLEAST(2, 0, 14)
  SDL_GameControllerSetLED(state->controller, r, g, b);
#endif
}