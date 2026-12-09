#!/bin/bash
set -eu

base_url="https://github.com/CHonghaohao/hvisor_env_img/releases/download/v2025.06.11"
image_dir=platform/riscv64/qemu-plic/image
disk_dir="$image_dir/virtdisk"
rootfs="$disk_dir/rootfs1.ext4"
second_disk="$disk_dir/rootfs2.ext4"
kernel="$image_dir/kernel/Image"

download_file() (
    local url=$1 output=$2 partial
    partial=$(mktemp "$output.XXXXXX")
    trap 'rm -f -- "$partial"' EXIT
    if command -v curl >/dev/null; then
        curl -fL --retry 2 --max-time 3600 -o "$partial" "$url"
    else
        wget --tries=3 --timeout=3600 -O "$partial" "$url"
    fi
    test -s "$partial"
    mv -f -- "$partial" "$output"
)

prepare_rootfs() (
    local staging
    staging=$(mktemp -d "$disk_dir/.extract.XXXXXX")
    trap 'rm -rf -- "$staging"' EXIT
    if [ ! -s rootfs1.zip ] || ! unzip -oq rootfs1.zip -d "$staging"; then
        download_file "$base_url/rootfs1.zip" rootfs1.zip
        unzip -oq rootfs1.zip -d "$staging"
    fi
    test -s "$staging/rootfs1.ext4"
    mv -- "$staging/rootfs1.ext4" "$rootfs"
)

prepare_second_disk() (
    local mnt partial
    partial=$(mktemp "$second_disk.XXXXXX")
    trap 'rm -f -- "$partial"' EXIT
    mnt=$(mktemp -d)
    trap 'rm -f -- "$partial"; rmdir "$mnt"' EXIT
    sudo mount -o loop,ro "$rootfs" "$mnt"
    trap 'sudo umount "$mnt" && rmdir "$mnt"; rm -f -- "$partial"' EXIT
    cp --sparse=always -- "$mnt/home/riscv64/riscv_rootfs2.img" "$partial"
    test -s "$partial"
    sudo umount "$mnt"
    trap 'rm -f -- "$partial"; rmdir "$mnt"' EXIT
    mv -- "$partial" "$second_disk"
)

mkdir -p "$disk_dir" "$image_dir/kernel"
if [ ! -s "$rootfs" ]; then
    prepare_rootfs
fi
if [ ! -s "$second_disk" ]; then
    prepare_second_disk
fi
if [ ! -s "$kernel" ]; then
    download_file "$base_url/Image" "$kernel"
fi
echo "Ready: $rootfs, $second_disk, $kernel"
