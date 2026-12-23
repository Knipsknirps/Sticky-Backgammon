#!/usr/bin/env sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PIO=${PIO:-pio}
cd "$ROOT"

if [ "$#" -ne 0 ]; then
  echo "Usage: $0" >&2
  exit 1
fi

"$PIO" run -e sticky-ssd1677

ESPTOOL=$(find "${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/packages" -name esptool.py -print -quit 2>/dev/null || true)
if [ -z "$ESPTOOL" ]; then
  echo "PlatformIO esptool.py package not found" >&2
  exit 1
fi

BOOT_APP0=$(find "${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/packages" -path '*/tools/partitions/boot_app0.bin' -print -quit 2>/dev/null || true)
if [ -z "$BOOT_APP0" ]; then
  echo "PlatformIO boot_app0.bin not found" >&2
  exit 1
fi

mkdir -p "$ROOT/bin"
BUILD="$ROOT/.pio/build/sticky-ssd1677"
python3 "$ESPTOOL" --chip esp32s3 merge_bin --flash_mode dio --flash_size 32MB \
  --flash_freq 80m -o "$ROOT/bin/sticky_backgammon.bin" \
  0x0 "$BUILD/bootloader.bin" \
  0x8000 "$BUILD/partitions.bin" \
  0xe000 "$BOOT_APP0" \
  0x10000 "$BUILD/firmware.bin"
