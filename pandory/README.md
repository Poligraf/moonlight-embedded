# Moonlight Embedded on the Pandora DX (Pandory)

Software H.264 decode (FFmpeg, 4 threads), SDL 2.0.7 with the **GLES2** renderer (YUV->RGB in the Mali shader), SDL audio
(follows `usb_audio_default`), input from the cabinet keys as two virtual Xbox pads. Everything but SDL2, expat, uuid and zlib
(the device's own) is linked statically.

## Build
```sh
git clone --depth 1 https://github.com/Poligraf/pandorydx-toolchain.git pdx
git clone --depth 1 -b release-2.0.7 https://github.com/libsdl-org/SDL sdl207
unzip moonlight-embedded-master.zip && cd moonlight-embedded-master
patch -p1 < moonlight-pandory.patch
# submodules (the zip has none): moonlight-common-c e44e4290ed19 (+ its enet aca87840b57f, nanors a9b1636f9c98), SDL_GameControllerDB cbfc87488e44
git clone https://github.com/moonlight-stream/moonlight-common-c third_party/moonlight-common-c
git -C third_party/moonlight-common-c checkout e44e4290ed19 && git -C third_party/moonlight-common-c submodule update --init --recursive
git clone https://github.com/gabomdq/SDL_GameControllerDB third_party/SDL_GameControllerDB && git -C third_party/SDL_GameControllerDB checkout cbfc87488e44
SDK=$PWD/../pdx sh pandory/build_deps.sh
make -C pandory SDK=$PWD/../pdx SDL_INC=$PWD/../sdl207/include DEPS=$PWD/deps-prefix     # -> build-pandory/moonlight
```
Changes to upstream (see the patch): avahi optional (no mDNS: the address is in `moonlight.conf`), evdev/udev replaced by no-op
stubs (input is SDL), `-DPANDORY` code in `src/input/sdl.c` (cabinet pad) and `src/sdl.c` (GLES2, no vsync, profile line,
1+2 quit), upstream fixes (`platform.c` label at end of block, `haptic` typo for SDL < 2.0.9).

## Controls (cabinet = two Xbox pads, Start = shift)
P1: arrows = left stick; A B C D E F = A B X Y LB RB; 1 = Start; I = Back. P2: PgUp/PgDn/Home/End; K L M N O P; 2 = Start; 9 = Back.
Hold your Start and press: button 1 = LT, 2 = RT, 3 = L3, 4 = R3, 5 = Back, 6 = Guide, direction = D-pad. A Start tap (no shifted
key) is sent as Start on release (100 ms). Both Starts held 1.5 s = leave the stream. Real USB pads become pads 3, 4, ...
Host test of the logic: `pandory/tests/test_cabinet_input.c`.

## Screens: CRT, VGA 640x480, 720p
The window is `FULLSCREEN_DESKTOP` (the output's own size, no mode switch). The stream (640x480 by default, set in `moonlight.conf`)
is scaled by the GPU, aspect kept, bars where the shape differs: 640x480 = 1:1; 1280x720 = 960x720 centred (pillarbox); a smaller
CRT output = shrunk to fit. `MOONLIGHT_SCALE=fit|integer|stretch` (default `fit`). The start of the log has a line such as
`display: 1280x720, stream 640x480, fit 1.50x (960x720)`. For a true 16:9 picture on 720p set `width = 1280`, `height = 720` in
`moonlight.conf` (the cabinet's CPU decode will probably not keep up: unmeasured). Host check: `pandory/tests/scale_test.c`.
Status: 640x480 / 1280x720 / 720x480 / 320x240 checked in a host build only; nothing tested on the device or a real CRT.

## Not done / not measured on the device
Hardware decode (Rockchip MPP: `src/video/rk.c` targets 64-bit boards with DRM atomic planes, not tried), real frame rate.
