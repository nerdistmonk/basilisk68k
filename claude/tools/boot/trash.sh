#!/bin/bash
# trash.sh <x> <y> [trash-y]: drag the desktop icon at x,y on :77 to the Trash (ejects a disc).
export DISPLAY=:77
t=${3:-292}
xdotool mousemove "$1" "$2" sleep 1 mousedown 1 sleep 1 mousemove "$1" $(($2 - 20)) sleep 0.3 mousemove 783 $((t + 28)) sleep 0.3 mousemove 783 "$t" sleep 1 mouseup 1
