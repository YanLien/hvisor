#!/bin/bash
set -eu

base_url=https://github.com/CHonghaohao/hvisor_env_img/releases/download/v2025.04.11
image_dir=platform/aarch64/qemu-gicv3/image
kernel="$image_dir/kernel/Image"
disk_dir="$image_dir/virtdisk"
rootfs="$disk_dir/rootfs1.ext4"
archive="$disk_dir/rootfs1.zip"

download_file() (
    local url=$1 destination=$2 partial
    partial=$(mktemp "$destination.XXXXXX")
    trap 'rm -f -- "$partial"' EXIT
    if command -v curl >/dev/null; then
        curl -fL --retry 2 --max-time 3600 -o "$partial" "$url"
    else
        wget --tries=3 --timeout=3600 -O "$partial" "$url"
    fi
    test -s "$partial"
    mv -f -- "$partial" "$destination"
)

prepare_rootfs() (
    local staging
    staging=$(mktemp -d "$disk_dir/.extract.XXXXXX")
    trap 'rm -rf -- "$staging"' EXIT
    if [ ! -s "$archive" ] || ! unzip -oq "$archive" -d "$staging" || [ ! -s "$staging/rootfs1.ext4" ]; then
        rm -f -- "$staging/rootfs1.ext4"
        download_file "$base_url/rootfs1.zip" "$archive"
        unzip -oq "$archive" -d "$staging"
    fi
    test -s "$staging/rootfs1.ext4"
    mv -f -- "$staging/rootfs1.ext4" "$rootfs"
)

mkdir -p "$disk_dir" "$image_dir/kernel"
if [ ! -s "$rootfs" ]; then
    prepare_rootfs
fi
if [ ! -s "$kernel" ]; then
    download_file "$base_url/Image" "$kernel"
fi
echo "Ready: $rootfs, $kernel"
