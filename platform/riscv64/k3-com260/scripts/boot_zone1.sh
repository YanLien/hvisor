#!/bin/sh -e

insmod hvisor.ko
nohup ./hvisor virtio start virtio-backend.json &
./hvisor zone start zone1-linux-virtio.json
