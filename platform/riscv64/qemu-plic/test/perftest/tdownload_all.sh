#!/bin/bash
set -eu

cd "${GITHUB_WORKSPACE:-$(pwd)}"
exec bash platform/riscv64/qemu-plic/test/systemtest/tdownload_all.sh
