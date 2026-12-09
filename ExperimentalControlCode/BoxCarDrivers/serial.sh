#!/bin/bash

if [[ "$1" == "start" ]]; then
	echo "Connecting to serial port"
	picocom -b 115200 /dev/ttyUSB0

elif [[ "$1" == "kill" ]]; then
	echo "Disconnecting from serial port"
	fuser -k /dev/ttyUSB0

else
	echo "Unknown argument"
fi

