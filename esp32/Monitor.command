#!/bin/zsh
set -eu
port=${1:-/dev/cu.usbmodem1301}
echo "21VOC · 0 off | 1 on | r raw frames | ? status | Ctrl+C exit"
exec "$HOME/.local/bin/arduino-cli" --config-file "$HOME/.local/share/arduino-cli/arduino-cli.yaml" monitor -p "$port" -c baudrate=115200
