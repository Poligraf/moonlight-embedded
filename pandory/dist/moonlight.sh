#!/bin/sh
# Moonlight launcher for Pandory DX: streams your PC (Sunshine / GeForce Experience) to the cabinet.
# Lives in <card>/roms_pandory/scripts/; the game is in <card>/pandory/moonlight/.
# What it does: loads the USB-Ethernet drivers (pandory/mods or pandory/drivers), gets an IP by DHCP, switches the sound to
# the USB headphones when an adapter is plugged in (otherwise the stock card, AUDIODEV=internal), then starts the stream. Everything is logged to moonlight.log.
BIN_NAME="moonlight"
GAME_DIR=""
CARD=""
for DIR in \
    "/media/usb0/pandory/moonlight" \
    "/media/sdcard/pandory/moonlight" \
    "/mnt/sdcard/pandory/moonlight" \
    "/media/mmcblk1p1/pandory/moonlight"
do
    if [ -x "${DIR}/${BIN_NAME}" ]; then GAME_DIR="$DIR"; CARD="${DIR%/pandory/moonlight}"; break; fi
done
if [ -z "$GAME_DIR" ]; then echo "ERROR: Could not find ${BIN_NAME}" >&2; exit 1; fi
cd "$GAME_DIR" || exit 1
for GOV in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    echo performance > "$GOV" 2>/dev/null
done
LOG="${GAME_DIR}/moonlight.log"
echo "run: $(date)" > "$LOG"
echo "governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)" >> "$LOG"
echo "stack limit: $(ulimit -s), $(grep -E 'MemAvailable|MemFree' /proc/meminfo 2>/dev/null | head -1)" >> "$LOG"
echo "volume: mixer at $(amixer cget name='Master Playback Volume' 2>/dev/null | sed -n 's/.*: values=//p')" >> "$LOG"

# --- 1. network: USB-Ethernet drivers + DHCP (skipped when an interface already has an address) ---
has_ip() { ifconfig 2>/dev/null | grep -A1 -E '^(eth|usb|enx|wlan)' | grep -q 'inet addr'; }
if has_ip; then
    echo "network: already up" >> "$LOG"
else
    MODS=""
    for D in "${CARD}/pandory/mods" "${CARD}/pandory/drivers"; do
        if ls "$D"/usbnet.ko >/dev/null 2>&1; then MODS="$D"; break; fi
    done
    if [ -z "$MODS" ]; then
        echo "network: no usbnet.ko in ${CARD}/pandory/mods or /drivers" >> "$LOG"
    else
        for m in mii libphy usbnet cdc_ether rndis_host asix ax88179_178a r8152 dm9601 sr9700 mcs7830 pegasus rtl8150 smsc95xx; do
            [ -f "$MODS/$m.ko" ] || continue
            if lsmod | grep -q "^$m "; then continue; fi
            insmod "$MODS/$m.ko" >> "$LOG" 2>&1 || echo "network: insmod $m failed" >> "$LOG"
        done
        sleep 2
        for I in $(ls /sys/class/net | grep -E '^(eth|usb|enx)'); do
            ifconfig "$I" up >> "$LOG" 2>&1
            sleep 3
            udhcpc -i "$I" -n -q -t 5 >> "$LOG" 2>&1
        done
    fi
    echo "network interfaces:" >> "$LOG"
    ifconfig 2>&1 | grep -E '^[a-z]|inet addr' >> "$LOG"
fi

# --- 2. sound: USB headphones as default when a USB audio adapter is plugged in (the drivers package) ---
if ! grep -q ' /etc/asound.conf ' /proc/mounts && [ -x "${CARD}/roms_pandory/scripts/usb_audio_default.sh" ]; then
    if cat /sys/bus/usb/devices/*:*/bInterfaceClass 2>/dev/null | grep -q '^01$'; then
        echo "audio: starting usb_audio_default" >> "$LOG"
        sh "${CARD}/roms_pandory/scripts/usb_audio_default.sh" >> "$LOG" 2>&1
        USB_AUDIO=1
    fi
fi
if [ -z "$USB_AUDIO" ]; then
    # no USB audio: play on the stock card (SDL's "default" can be busy: confirmed on the device)
    [ -x /usr/bin/av_config_hp.sh ] && /usr/bin/av_config_hp.sh --set-playback internal >/dev/null 2>&1
    amixer cset name='Playback Path' 'HP' >/dev/null 2>&1
    AUDIODEV=internal; export AUDIODEV
fi
HOLD=""; for P in $(fuser /dev/snd/pcmC*p 2>/dev/null); do case "$P" in *[!0-9]*) continue;; esac; HOLD="$HOLD $P($(cat /proc/$P/comm 2>/dev/null))"; done
echo "audio: /tmp/alsa_device.cfg = $(cat /tmp/alsa_device.cfg 2>/dev/null), AUDIODEV=${AUDIODEV:-unset}, card held by:${HOLD:- nobody}" >> "$LOG"

# --- 2b. diagnostics: is a bad picture the network, the adapter or the cabinet CPU? (all written to the log) ---
udpstats() { awk '/^Udp:/{ if(!h){split($0,n," ");h=1}else{split($0,v," "); for(i=2;i<=NF;i++) if(n[i]~/^(InDatagrams|InErrors|RcvbufErrors)$/) printf "udp %s=%s ", n[i], v[i]; print ""}}' /proc/net/snmp; }
ethstats() { for I in $(ls /sys/class/net | grep -E '^(eth|usb|enx)'); do printf "%s:" "$I"; for C in rx_packets rx_errors rx_dropped rx_fifo_errors rx_crc_errors rx_over_errors rx_missed_errors; do printf " %s=%s" "$C" "$(cat /sys/class/net/$I/statistics/$C 2>/dev/null)"; done; echo; done; }
# a bigger kernel limit for the receive buffer of the video socket (moonlight asks for more than the default allows)
echo "rmem_max before: $(cat /proc/sys/net/core/rmem_max)" >> "$LOG"
echo 2097152 > /proc/sys/net/core/rmem_max 2>/dev/null
echo "rmem_max now: $(cat /proc/sys/net/core/rmem_max)" >> "$LOG"
echo "[diag] before: $(udpstats)" >> "$LOG"; ethstats | sed 's/^/[diag] before /' >> "$LOG"
cpu_sampler() {
    set -- $(sed -n 's/^cpu *//p' /proc/stat | head -1); P_IDLE=$4; P_TOT=0; for V in "$@"; do P_TOT=$((P_TOT+V)); done
    while sleep 5; do
        set -- $(sed -n 's/^cpu *//p' /proc/stat | head -1); IDLE=$4; TOT=0; for V in "$@"; do TOT=$((TOT+V)); done
        D=$((TOT-P_TOT)); [ "$D" -gt 0 ] && echo "[diag] cpu busy $((100*(D-(IDLE-P_IDLE))/D))% (all 4 cores)" >> "$LOG"
        P_IDLE=$IDLE; P_TOT=$TOT
    done
}
cpu_sampler &
SAMPLER=$!

# --- 3. the stream ---
ADDR=$(sed -n 's/^address *= *\([^ ]*\).*/\1/p' moonlight.conf | head -1)
if [ -z "$ADDR" ]; then
    echo "ERROR: no host address. Edit ${GAME_DIR}/moonlight.conf and set: address = <IP of your PC>" | tee -a "$LOG" >&2
    exit 2
fi
mkdir -p keys

# --- link diagnostics (so a bad network can be told apart from a slow cabinet) ---
IF=$(ls /sys/class/net | grep -E '^(eth|usb|enx)' | head -1)
{
echo "--- link check: $IF -> $ADDR ---"
echo "usb speed (Mbit): $(cat /sys/class/net/$IF/device/../speed 2>/dev/null)  link speed: $(cat /sys/class/net/$IF/speed 2>/dev/null)  duplex: $(cat /sys/class/net/$IF/duplex 2>/dev/null)"
echo "rmem_max: $(cat /proc/sys/net/core/rmem_max 2>/dev/null)"
ping -c 5 -q "$ADDR" 2>&1 | tail -3
} >> "$LOG"
net_stats() { { echo "--- $1: $IF counters ---"; ifconfig "$IF" 2>/dev/null | grep -E 'RX packets|TX packets|collisions'; grep '^Udp:' /proc/net/snmp; } >> "$LOG"; }
net_stats before
# export SDL_GAMECONTROLLERCONFIG="<GUID>,<name>,a:b0,b:b1,...,platform:Linux,"   # if a USB pad is not a known controller
# MOONLIGHT_SCALE=fit|integer|stretch picks how the stream fills the screen (CRT / VGA 640x480 / 720p; default fit).
# MOONLIGHT_PROFILE=1 logs the shown/skipped frame rate every 5 s (set for this test build; remove the line to stop).
set -- ./"$BIN_NAME" stream -config moonlight.conf "$@"
HOME="$GAME_DIR" \
MOONLIGHT_PROFILE=1 \
    "$@" >> "$LOG" 2>&1
EXIT_CODE=$?
kill $SAMPLER 2>/dev/null
echo "[diag] after:  $(udpstats)" >> "$LOG"; ethstats | sed 's/^/[diag] after  /' >> "$LOG"
net_stats after   # UDP "RcvbufErrors" growing = the cabinet could not keep up; RX errors/dropped growing = the cable/adapter
echo "${BIN_NAME} exit code: $EXIT_CODE (128 + n: killed by signal n)" >> "$LOG"
unset BIN_NAME GAME_DIR DIR GOV LOG CARD MODS I D ADDR
exit "$EXIT_CODE"
