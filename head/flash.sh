#!/bin/sh
# Flash the display over its own USB-C. Port by id, so the Pico is never hit by mistake.
P=$(ls /dev/serial/by-id/usb-Espressif_USB_JTAG* 2>/dev/null | head -1)
[ -n "$P" ] || { echo "display not found on USB"; exit 1; }
cd "$(dirname "$0")/build" && uvx esptool --chip esp32s3 --port "$P" --baud 921600 write-flash "@flash_args"
