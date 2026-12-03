#!/bin/sh
# Special > Shut Down on a 640x480 Mac screen centred on a 1280x1024 Xvfb :99.
export DISPLAY=:99
for try in 1 2 3 4 5; do
	xdotool mousemove 550 283; sleep 0.3; xdotool mousemove 552 281; sleep 0.3
	xdotool mousedown 1; sleep 0.3; xdotool mousemove 553 282; sleep 1
	m=$(import -window root png:- | convert - -crop 120x110+530+300 -channel R -separate -format '%[fx:mean]' info:)
	if [ "$(echo "$m > 0.8" | bc)" = 1 ]; then
		for y in 300 340 380 400 411; do xdotool mousemove 568 $y; sleep 0.2; done
		sleep 0.5; xdotool mouseup 1; echo "Shut Down chosen (try $try)"; exit 0
	fi
	xdotool mouseup 1; sleep 1
done
echo "menu did not open"; exit 1
