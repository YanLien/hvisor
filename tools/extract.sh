#!/bin/sh

set -e

# first find hvisor src dir by searching for README.md
# find in current dir and parent dir
HVISOR_SRC_DIR=.
while [ ! -f "$HVISOR_SRC_DIR/README.md" ]; do
  if [ "$HVISOR_SRC_DIR" = "/" ]; then
    echo "Error: Could not find hvisor source directory."
    exit 1
  fi
  HVISOR_SRC_DIR="$HVISOR_SRC_DIR/.."
done

INPUT_FILE="$HVISOR_SRC_DIR/flash.img.partial"

if [ ! -f "$INPUT_FILE" ]; then
  echo "Error: File $INPUT_FILE does not exist."
  exit 1
fi

OUTPUT_FILE="flash.img"
TARGET_SIZE=$((64 * 1024 * 1024))

CURRENT_SIZE=$(wc -c < "$INPUT_FILE")
if [ "$CURRENT_SIZE" -gt "$TARGET_SIZE" ]; then
  echo "Error: $INPUT_FILE is larger than the target size of 64 MiB." >&2
  exit 1
fi

tmp_image=$(mktemp "./flash.img.XXXXXX")
trap 'rm -f "$tmp_image"' EXIT
cat "$INPUT_FILE" > "$tmp_image"
dd if=/dev/null of="$tmp_image" bs=1 seek="$TARGET_SIZE" count=0
mv -f "$tmp_image" "$OUTPUT_FILE"
echo "Successfully padded $INPUT_FILE to 64 MiB."
