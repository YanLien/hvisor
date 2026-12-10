#!/bin/bash
set -e -x  # Exit immediately if any command fails

make -C "$(dirname -- "$0")/../../image/dts" all
