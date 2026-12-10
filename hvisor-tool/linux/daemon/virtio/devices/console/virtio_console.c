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
#define _GNU_SOURCE

#include "virtio_console.h"
#include "log.h"
#include "virtio.h"
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <termios.h>

static ConsoleDev *init_console_dev() {
    ConsoleDev *dev = calloc(1, sizeof(*dev));
    if (!dev)
        return NULL;
    if (pthread_mutex_init(&dev->queue_lock, NULL) != 0) {
        free(dev);
        return NULL;
    }
    dev->config.cols = 80;
    dev->config.rows = 25;
    dev->master_fd = -1;
    dev->slave_keepalive_fd = -1;
    return dev;
}

static void console_rx(ConsoleDev *dev, VirtQueue *vq, int epoll_type) {
    int fd = dev->master_fd;
    bool completed = false;
    // Bound one callback so queue stop can acquire queue_lock under load.
    for (unsigned int left = vq->num; left && !virtqueue_is_empty(vq); left--) {
        struct iovec *iov = NULL;
        uint16_t idx;
        int n = process_descriptor_chain(vq, &idx, &iov, NULL, 0, false);
        if (n < 1) {
            log_error("process_descriptor_chain failed");
            free(iov);
            dev->rx_ready = false;
            break;
        }
        ssize_t len;
        do {
            len = readv(fd, iov, n);
        } while (len < 0 && errno == EINTR);
        // A zero-capacity chain completes without consuming any PTY input.
        if (len == 0) {
            while (n > 0 && iov[n - 1].iov_len == 0)
                n--;
        }
        if (len < 0 || (len == 0 && n > 0)) {
            if (len == 0) {
                log_warn("Console PTY read returned no data");
                dev->rx_ready = false;
            } else if ((errno != EAGAIN && errno != EWOULDBLOCK) ||
                       (epoll_type & (EPOLLERR | EPOLLHUP))) {
                log_warn("Failed to read from console, errno is %d", errno);
                dev->rx_ready = false;
            }
            vq->last_avail_idx--;
            free(iov);
            break;
        }
        update_used_ring(vq, idx, len);
        completed = true;
        free(iov);
    }
    if (completed)
        virtio_inject_irq(vq);
    if (virtqueue_is_empty(vq))
        dev->rx_ready = false;
}

static void console_tx(ConsoleDev *dev, VirtQueue *vq) {
    bool completed = false;
    for (unsigned int left = vq->num; left > 0; left--) {
        if (!dev->tx_iov) {
            if (virtqueue_is_empty(vq))
                break;
            dev->tx_count = process_descriptor_chain(
                vq, &dev->tx_idx, &dev->tx_iov, NULL, 0, false);
            dev->tx_pos = 0;
            if (dev->tx_count < 1) {
                free(dev->tx_iov);
                dev->tx_iov = NULL;
                break;
            }
        }

        while (dev->tx_pos < dev->tx_count) {
            struct iovec *iov = &dev->tx_iov[dev->tx_pos];
            if (!iov->iov_len) {
                dev->tx_pos++;
                continue;
            }
            ssize_t n = writev(dev->master_fd, iov, dev->tx_count - dev->tx_pos);
            if (n < 0 && errno == EINTR)
                continue;
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
                goto out;
            if (n <= 0) {
                log_error("Console PTY write failed: %zd", n);
                break;
            }
            size_t sent = (size_t)n;
            while (dev->tx_pos < dev->tx_count && sent >= iov->iov_len) {
                sent -= iov->iov_len;
                dev->tx_pos++;
                iov++;
            }
            if (sent) {
                iov->iov_base = (char *)iov->iov_base + sent;
                iov->iov_len -= sent;
            }
        }
        update_used_ring(vq, dev->tx_idx, 0);
        completed = true;
        free(dev->tx_iov);
        dev->tx_iov = NULL;
    }
out:
    dev->tx_ready = dev->tx_iov || !virtqueue_is_empty(vq);
    if (completed)
        virtio_inject_irq(vq);
}

// RX and TX share one one-shot registration on the PTY master.
static int console_rearm(ConsoleDev *dev) {
    int events = (dev->rx_ready ? EPOLLIN : 0) | (dev->tx_ready ? EPOLLOUT : 0);
    if (!events)
        return 0;
    dev->event->epoll_type = events | EPOLLONESHOT;
    return rearm_event(dev->event);
}

static void virtio_console_event_handler(int fd, int events, void *param) {
    VirtIODevice *vdev = param;
    ConsoleDev *dev = vdev->dev;
    pthread_mutex_lock(&dev->queue_lock);
    if (fd == dev->master_fd) {
        if (dev->rx_ready && (events & (EPOLLIN | EPOLLERR | EPOLLHUP)))
            console_rx(dev, &vdev->vqs[CONSOLE_QUEUE_RX], events);
        if (dev->tx_ready && (events & (EPOLLOUT | EPOLLERR | EPOLLHUP)))
            console_tx(dev, &vdev->vqs[CONSOLE_QUEUE_TX]);
        console_rearm(dev);
    }
    pthread_mutex_unlock(&dev->queue_lock);
}

static int virtio_console_init(VirtIODevice *vdev) {
    ConsoleDev *dev = (ConsoleDev *)vdev->dev;
    int master_fd, slave_fd;
    char *slave_name;
    struct termios term_io;

    master_fd = posix_openpt(O_RDWR | O_NOCTTY);
    if (master_fd < 0) {
        log_error("Failed to open master pty, errno is %d", errno);
        return -1;
    }
    if (grantpt(master_fd) < 0) {
        log_error("Failed to grant pty, errno is %d", errno);
        close(master_fd);
        return -1;
    }
    if (unlockpt(master_fd) < 0) {
        log_error("Failed to unlock pty, errno is %d", errno);
        close(master_fd);
        return -1;
    }
    slave_name = ptsname(master_fd);
    if (slave_name == NULL) {
        log_error("Failed to get slave name, errno is %d", errno);
        close(master_fd);
        return -1;
    }
    log_info("char device redirected to %s", slave_name);
    // Open and keep a slave fd in this process. Without a slave peer,
    // master poll/epoll keeps reporting EPOLLHUP and can cause busy loops.
    slave_fd = open(slave_name, O_RDWR);
    if (slave_fd < 0) {
        log_error("Failed to open slave pty, errno is %d", errno);
        close(master_fd);
        return -1;
    }

    // Disable line discipline to prevent the TTY
    // from echoing the characters sent from the master back to the master.
    dev->master_fd = master_fd;
    dev->slave_keepalive_fd = slave_fd;
    if (tcgetattr(slave_fd, &term_io) < 0) {
        log_error("Failed to read console PTY settings, errno is %d", errno);
        return -1;
    }
    cfmakeraw(&term_io);
    term_io.c_oflag |= ONLCR;
    if (tcsetattr(slave_fd, TCSAFLUSH, &term_io) < 0) {
        log_error("Failed to configure console PTY, errno is %d", errno);
        return -1;
    }

    if (set_nonblocking(dev->master_fd) < 0) {
        log_error("Failed to set nonblocking mode");
        return -1;
    }

    dev->event = add_event(dev->master_fd, EPOLLIN | EPOLLONESHOT,
                           virtio_console_event_handler, vdev);

    if (dev->event == NULL) {
        log_error("Can't register console event");
        return -1;
    }

    return 0;
}

static int virtio_console_rxq_notify_handler(VirtIODevice *vdev,
                                             VirtQueue *vq) {
    log_debug("%s", __func__);
    ConsoleDev *dev = (ConsoleDev *)vdev->dev;
    pthread_mutex_lock(&dev->queue_lock);
    dev->rx_ready = vq->ready && !virtqueue_is_empty(vq);
    int ret = console_rearm(dev);
    pthread_mutex_unlock(&dev->queue_lock);
    return ret;
}

static int virtio_console_txq_notify_handler(VirtIODevice *vdev,
                                             VirtQueue *vq) {
    ConsoleDev *dev = vdev->dev;
    pthread_mutex_lock(&dev->queue_lock);
    if (vq->ready)
        console_tx(dev, vq);
    int ret = console_rearm(dev);
    pthread_mutex_unlock(&dev->queue_lock);
    return ret;
}

static void virtio_console_set_queue_ready(VirtIODevice *vdev, VirtQueue *vq,
                                           uint8_t ready) {
    ConsoleDev *dev = vdev->dev;
    pthread_mutex_lock(&dev->queue_lock);
    vq->ready = ready;
    if (!ready) {
        if (vq->vq_idx == CONSOLE_QUEUE_RX) {
            dev->rx_ready = false;
        } else {
            dev->tx_ready = false;
            free(dev->tx_iov);
            dev->tx_iov = NULL;
        }
    }
    pthread_mutex_unlock(&dev->queue_lock);
}

static void virtio_console_reset(VirtIODevice *vdev) {
    virtio_console_set_queue_ready(vdev, &vdev->vqs[CONSOLE_QUEUE_RX], 0);
    virtio_console_set_queue_ready(vdev, &vdev->vqs[CONSOLE_QUEUE_TX], 0);
}

static void virtio_console_close(VirtIODevice *vdev) {
    if (!vdev)
        return;

    ConsoleDev *dev = vdev->dev;
    if (dev) {
        /* Unregister before closing the fd so epoll cannot dispatch it. */
        if (dev->event) {
            remove_event(dev->event);
            free(dev->event);
            dev->event = NULL;
        }
        if (dev->master_fd >= 0)
            close(dev->master_fd);
        if (dev->slave_keepalive_fd >= 0)
            close(dev->slave_keepalive_fd);
        free(dev->tx_iov);
        pthread_mutex_destroy(&dev->queue_lock);
        free(dev);
        vdev->dev = NULL;
    }
    free(vdev->vqs);
    vdev->vqs = NULL;
    free(vdev);
}

static int virtio_console_do_init(VirtIODevice *vdev,
                                  const VirtioDeviceParams *params) {
    (void)params;
    vdev->dev = init_console_dev();
    if (!vdev->dev)
        return -ENOMEM;
    return virtio_console_init(vdev);
}

const struct virtio_device_ops virtio_console_ops = {
    .type = VirtioTConsole,
    .features = CONSOLE_SUPPORTED_FEATURES,
    .num_queues = CONSOLE_MAX_QUEUES,
    .queue_max_size = VIRTQUEUE_CONSOLE_MAX_SIZE,
    .init = virtio_console_do_init,
    .close = virtio_console_close,
    .reset = virtio_console_reset,
    .set_queue_ready = virtio_console_set_queue_ready,
    .notify_handlers =
        {
            [CONSOLE_QUEUE_RX] = virtio_console_rxq_notify_handler,
            [CONSOLE_QUEUE_TX] = virtio_console_txq_notify_handler,
        },
};

static int virtio_console_parse_params(const cJSON *json,
                                       VirtioDeviceParams *out) {
    (void)json;
    memset(out, 0, sizeof(*out));
    return 0;
}

static void virtio_console_free_params(VirtioDeviceParams *params) {
    (void)params;
}

const struct virtio_config_ops virtio_console_config_ops = {
    .parse = virtio_console_parse_params,
    .free = virtio_console_free_params,
};
