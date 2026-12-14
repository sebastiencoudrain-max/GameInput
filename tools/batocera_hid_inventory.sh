#!/bin/sh
# Optional read-only native Linux snapshot. No service changes, no device writes.
printf 'Batocera native joystick inventory\n'
date -Iseconds 2>/dev/null || date
uname -sr
if [ -r /usr/share/batocera/batocera.version ]; then
    printf 'Batocera: '; cat /usr/share/batocera/batocera.version
fi
printf '\nbluetooth_priority process candidates (not a service-state guarantee):\n'
ps | grep '[b]luetooth_priority' || true
printf '\nJoystick nodes:\n'
for js in /sys/class/input/js*; do
    [ -e "$js" ] || continue
    printf '%s -> %s\n' "/dev/input/${js##*/}" "$(readlink -f "$js/device")"
done
printf '\nGame controller event nodes:\n'
for e in /sys/class/input/event*; do
    [ -e "$e" ] || continue
    node="/dev/input/${e##*/}"
    props=$(udevadm info --query=property --name="$node" 2>/dev/null) || continue
    printf '%s\n' "$props" | grep -qx 'ID_INPUT_JOYSTICK=1' || continue
    printf '\n%s -> %s\n' "$node" "$(readlink -f "$e/device")"
    for attr in name phys uniq id/bustype id/vendor id/product id/version; do
        [ -r "$e/device/$attr" ] || continue
        printf '%s: ' "$attr"; cat "$e/device/$attr"
    done
    printf '%s\n' "$props" | grep -E '^(ID_BUS|ID_VENDOR_ID|ID_MODEL_ID|ID_SERIAL|ID_SERIAL_SHORT|ID_PATH|ID_INPUT_JOYSTICK|DEVLINKS)=' || true
done
printf '\nInput aliases (joystick links only):\n'
for link in /dev/input/by-id/*joystick* /dev/input/by-path/*joystick*; do
    [ -L "$link" ] || continue
    printf '%s -> %s\n' "$link" "$(readlink -f "$link")"
done
printf '\nEnd of read-only snapshot. IDs and paths may be identifying; redact before sharing if appropriate.\n'
