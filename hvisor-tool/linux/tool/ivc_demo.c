// SPDX-License-Identifier: GPL-2.0-only
/**
 * Copyright (c) 2025 Syswonder
 *
 * Syswonder Website:
 *      https://www.syswonder.org
 *
 * Authors:
 *      Guowei Li <2401213322@stu.pku.edu.cn>
 */
#include "ivc.h"
#include <assert.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
volatile char *out, *in;
struct pollfd pfd;

static int open_dev() {
    int fd = open("/dev/hivc0", O_RDWR);
    if (fd < 0) {
        perror("open hvisor failed");
        exit(1);
    }
    return fd;
}

int main(int argc, char *argv[]) {
    printf("ivc_demo: starting\n");
    int fd, is_send = 0, ret;
    void *tb_virt;
    unsigned long long offset;
    size_t section_size;

    if (argc != 2) {
        printf("Usage: ivc_demo send|receive\n");
        return -1;
    }

    if (strcmp(argv[1], "send") == 0) {
        is_send = 1;
    } else if (strcmp(argv[1], "receive") == 0) {
        is_send = 0;
    } else {
        printf("Usage: ivc_demo send|receive\n");
        return -1;
    }

    fd = open_dev();

    pfd.fd = fd;
    pfd.events = POLLIN;
    tb_virt = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (tb_virt == MAP_FAILED) {
        perror("mmap control table");
        return EXIT_FAILURE;
    }

    ivc_cttable_t *tb = tb_virt;
    section_size = tb->out_sec_size;
    offset = 0x1000ULL + tb->rw_sec_size;
    printf("ivc_id: %d, max_peers: %d\n", tb->ivc_id, tb->max_peers);

    out = mmap(NULL, section_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
               is_send ? offset : offset + section_size);
    if (out == MAP_FAILED) {
        perror("mmap output section");
        return EXIT_FAILURE;
    }
    in = mmap(NULL, section_size, PROT_READ, MAP_SHARED, fd,
              is_send ? offset + section_size : offset);
    if (in == MAP_FAILED) {
        perror("mmap input section");
        return EXIT_FAILURE;
    }

    if (is_send) {
        char *msg = "hello zone1! I'm zone0.";
        strcpy((char *)out, msg);
        tb->ipi_invoke = 1;
        printf("ivc_demo: zone0 sent: %s\n", (char *)out);
        ret = poll(&pfd, 1, -1);
        if (pfd.revents & POLLIN)
            printf("ivc_demo: zone0 received: %s\n", in);
        else
            printf("ivc_demo: zone0 poll failed, ret is %d\n", ret);
    } else {
        ret = poll(&pfd, 1, -1);
        if (pfd.revents & POLLIN)
            printf("ivc_demo: zone1 received: %s\n", in);
        else
            printf("ivc_demo: zone1 poll failed, ret is %d\n", ret);
        strcpy((char *)out, "I'm zone1. hello zone0! ");
        tb->ipi_invoke = 0;
        printf("ivc_demo: zone1 sent: %s\n", (char *)out);
    }

    close(fd);
    munmap((void *)in, section_size);
    munmap((void *)out, section_size);
    munmap(tb_virt, 0x1000);
    return 0;
}
