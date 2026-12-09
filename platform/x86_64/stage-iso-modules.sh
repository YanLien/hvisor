#!/bin/sh
set -eu

dest=$1
shift
mkdir -p "$dest"
for module do
    if [ -f "$module" ]; then
        cp "$module" "$dest/"
    else
        echo "Warning: $module not found, skipping"
        rm -f "$dest/${module##*/}"
    fi
done
