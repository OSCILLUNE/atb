/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "hw.h"

#include <drm/drm.h>
#include <drm/drm_fourcc.h>
#include <sound/asound.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

enum { WIDTH = 320, HEIGHT = 240, MAX_CONNECTORS = 64, MAX_CRTCS = 32,
       MAX_MODES = 256, MAX_ENCODERS = 64 };
/* Value of connector_status_connected in Linux's enum drm_connector_status. */
enum { CONNECTED = 1 };

uint32_t *hw_fb;
int hw_stride;
int hw_screen_failed;
int hw_screen_retry_pending;

static int card = -1;
static uint32_t connector, handle, fb_id;
static struct drm_mode_crtc scanout, saved;
static uint32_t saved_connectors[MAX_CONNECTORS];
static size_t map_size;
static void *mapping = MAP_FAILED;
static int scanning, have_saved, use_modeset;
static unsigned transient_flushes;

static uint64_t address(void *p)
{
    return (uint64_t)(uintptr_t)p;
}

static int call(unsigned long request, void *arg)
{
    int rc;
    do {
        rc = ioctl(card, request, arg);
    } while (rc < 0 && errno == EINTR);
    return rc;
}

static int get_encoder(uint32_t id, struct drm_mode_get_encoder *enc)
{
    *enc = (struct drm_mode_get_encoder){ .encoder_id = id };
    return id && call(DRM_IOCTL_MODE_GETENCODER, enc) == 0;
}

/* Return the current compatible CRTC, otherwise prefer an idle one. */
static uint32_t pick_crtc(uint32_t ncrtcs, const uint32_t *crtcs,
                          uint32_t current, const uint32_t *encoders, uint32_t nenc)
{
    struct drm_mode_get_encoder enc;
    uint32_t compatible = 0, fallback = 0;
    if (get_encoder(current, &enc)) {
        compatible = enc.possible_crtcs;
        for (uint32_t i = 0; i < ncrtcs; ++i)
            if (crtcs[i] == enc.crtc_id && (compatible & (UINT32_C(1) << i)))
                return enc.crtc_id;
    }
    for (uint32_t i = 0; i < nenc; ++i)
        if (get_encoder(encoders[i], &enc))
            compatible |= enc.possible_crtcs;
    for (uint32_t i = 0; i < ncrtcs; ++i) {
        if (!(compatible & (UINT32_C(1) << i)))
            continue;
        struct drm_mode_crtc state = { .crtc_id = crtcs[i] };
        if (call(DRM_IOCTL_MODE_GETCRTC, &state) < 0)
            continue;
        if (!state.mode_valid)
            return crtcs[i];
        if (!fallback)
            fallback = crtcs[i];
    }
    return fallback;
}

static void save_crtc(uint32_t crtc_id, const uint32_t *connectors, uint32_t count)
{
    saved = (struct drm_mode_crtc){ .crtc_id = crtc_id };
    have_saved = call(DRM_IOCTL_MODE_GETCRTC, &saved) == 0;
    if (!have_saved || !saved.mode_valid)
        return;

    /* GETCRTC doesn't report connector IDs. Recover the routes via
       GETCONNECTOR -> current encoder -> CRTC. */
    saved.count_connectors = 0;
    for (uint32_t i = 0; i < count; ++i) {
        struct drm_mode_modeinfo ignored;
        struct drm_mode_get_connector route = {
            .connector_id = connectors[i],
            .count_modes = 1, .modes_ptr = address(&ignored),
        };
        struct drm_mode_get_encoder enc;
        if (call(DRM_IOCTL_MODE_GETCONNECTOR, &route) < 0 ||
            (route.encoder_id && !get_encoder(route.encoder_id, &enc))) {
            have_saved = 0;
            continue;
        }
        if (route.encoder_id && enc.crtc_id == crtc_id)
            saved_connectors[saved.count_connectors++] = connectors[i];
    }
    saved.set_connectors_ptr = address(saved_connectors);
    have_saved = have_saved && saved.count_connectors && saved.fb_id;
}

static int select_display(void)
{
    uint32_t crtcs[MAX_CRTCS], connectors[MAX_CONNECTORS];
    struct drm_mode_card_res res = {
        .crtc_id_ptr = address(crtcs), .count_crtcs = MAX_CRTCS,
        .connector_id_ptr = address(connectors), .count_connectors = MAX_CONNECTORS,
    };
    if (call(DRM_IOCTL_MODE_GETRESOURCES, &res) < 0)
        return -1;
    if (res.count_crtcs > MAX_CRTCS || res.count_connectors > MAX_CONNECTORS) {
        errno = EOVERFLOW;
        return -1;
    }
    for (uint32_t i = 0; i < res.count_connectors; ++i) {
        /* Zero count_modes intentionally probes the connector at startup. */
        struct drm_mode_get_connector probe = { .connector_id = connectors[i] };
        if (call(DRM_IOCTL_MODE_GETCONNECTOR, &probe) < 0 ||
            probe.connection != CONNECTED || !probe.count_modes)
            continue;

        struct drm_mode_modeinfo modes[MAX_MODES];
        uint32_t encoders[MAX_ENCODERS];
        struct drm_mode_get_connector c = {
            .connector_id = connectors[i],
            .modes_ptr = address(modes), .count_modes = MAX_MODES,
            .encoders_ptr = address(encoders), .count_encoders = MAX_ENCODERS,
        };
        if (call(DRM_IOCTL_MODE_GETCONNECTOR, &c) < 0 ||
            c.connection != CONNECTED || c.count_modes > MAX_MODES ||
            c.count_encoders > MAX_ENCODERS)
            continue;

        const struct drm_mode_modeinfo *mode = NULL;
        for (uint32_t j = 0; j < c.count_modes; ++j) {
            if (modes[j].hdisplay == WIDTH && modes[j].vdisplay == HEIGHT) {
                mode = &modes[j];
                if (mode->type & DRM_MODE_TYPE_PREFERRED)
                    break;
            }
        }
        if (!mode)
            continue;
        uint32_t crtc_id = pick_crtc(res.count_crtcs, crtcs, c.encoder_id,
                                     encoders, c.count_encoders);
        if (!crtc_id)
            continue;
        connector = c.connector_id;
        scanout = (struct drm_mode_crtc){
            .crtc_id = crtc_id, .mode_valid = 1, .mode = *mode,
            .count_connectors = 1, .set_connectors_ptr = address(&connector),
        };
        save_crtc(crtc_id, connectors, res.count_connectors);
        return 0;
    }
    errno = ENODEV;
    return -1;
}

int hw_screen_open(void)
{
    if (card >= 0)
        hw_screen_close();
    hw_screen_failed = 0;
    transient_flushes = 0;
    hw_screen_retry_pending = 0;
    card = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (card < 0)
        return -1;
    if (select_display() < 0)
        goto fail;

    struct drm_mode_create_dumb dumb = { .width = WIDTH, .height = HEIGHT, .bpp = 32 };
    if (call(DRM_IOCTL_MODE_CREATE_DUMB, &dumb) < 0)
        goto fail;
    handle = dumb.handle;
    if (dumb.pitch < WIDTH * sizeof(uint32_t) ||
        dumb.pitch % sizeof(uint32_t) != 0 ||
        dumb.size < (uint64_t)dumb.pitch * HEIGHT || dumb.size > SIZE_MAX) {
        errno = EOVERFLOW;
        goto fail;
    }
    map_size = (size_t)dumb.size;
    struct drm_mode_map_dumb map = { .handle = handle };
    if (call(DRM_IOCTL_MODE_MAP_DUMB, &map) < 0)
        goto fail;
    if (map.offset > INT64_MAX) {
        errno = EOVERFLOW;
        goto fail;
    }
    mapping = mmap(NULL, map_size, PROT_READ | PROT_WRITE, MAP_SHARED, card,
                   (off_t)map.offset);
    if (mapping == MAP_FAILED)
        goto fail;
    memset(mapping, 0, map_size);

    struct drm_mode_fb_cmd2 fb = {
        .width = WIDTH, .height = HEIGHT, .pixel_format = DRM_FORMAT_XRGB8888,
        .handles = { handle }, .pitches = { dumb.pitch },
    };
    if (call(DRM_IOCTL_MODE_ADDFB2, &fb) < 0)
        goto fail;
    fb_id = fb.fb_id;
    scanout.fb_id = fb_id;
    if (call(DRM_IOCTL_MODE_SETCRTC, &scanout) < 0)
        goto fail;
    scanning = 1;
    hw_stride = (int)(dumb.pitch / sizeof(uint32_t));
    hw_fb = mapping;
    return 0;

fail: {
        int error = errno;
        hw_screen_close();
        errno = error;
        return -1;
    }
}

static int clip(int value, int max)
{
    if (value < 0)
        return 0;
    return value > max ? max : value;
}

static void flush_error(int error)
{
    if ((error == EAGAIN || error == EBUSY) && ++transient_flushes <= 8) {
        hw_screen_retry_pending = 1;
        fprintf(stderr, "ATB DRM transient errno=%d count=%u\n", error,
                transient_flushes);
        return;
    }
    fprintf(stderr, "ATB DRM fatal errno=%d\n", error);
    hw_screen_failed = 1;
    hw_screen_retry_pending = 0;
}

void hw_screen_flush(int x0, int y0, int x1, int y1)
{
    if (!hw_fb || hw_screen_failed)
        return;
    x0 = clip(x0, WIDTH);
    y0 = clip(y0, HEIGHT);
    x1 = clip(x1, WIDTH);
    y1 = clip(y1, HEIGHT);
    if (x0 >= x1 || y0 >= y1)
        return;
    if (!use_modeset) {
        struct drm_clip_rect region = {
            .x1 = (uint16_t)x0, .y1 = (uint16_t)y0,
            .x2 = (uint16_t)x1, .y2 = (uint16_t)y1,
        };
        struct drm_mode_fb_dirty_cmd dirty = {
            .fb_id = fb_id, .num_clips = 1, .clips_ptr = address(&region),
        };
        if (call(DRM_IOCTL_MODE_DIRTYFB, &dirty) == 0) {
            transient_flushes = 0;
            hw_screen_retry_pending = 0;
            return;
        }
        /* Some SPI drivers expose no dirty callback. */
        if (errno != ENOSYS && errno != ENOTTY && errno != EOPNOTSUPP &&
            errno != EINVAL) {
            flush_error(errno);
            return;
        }
        use_modeset = 1;
    }
    if (call(DRM_IOCTL_MODE_SETCRTC, &scanout) < 0)
        flush_error(errno);
    else {
        transient_flushes = 0;
        hw_screen_retry_pending = 0;
    }
}

void hw_screen_close(void)
{
    hw_fb = NULL;
    hw_stride = 0;
    if (card < 0)
        return;
    if (scanning && have_saved)
        (void)call(DRM_IOCTL_MODE_SETCRTC, &saved);
    if (fb_id)
        (void)call(DRM_IOCTL_MODE_RMFB, &fb_id);
    if (mapping != MAP_FAILED)
        (void)munmap(mapping, map_size);
    if (handle) {
        struct drm_mode_destroy_dumb destroy = { .handle = handle };
        (void)call(DRM_IOCTL_MODE_DESTROY_DUMB, &destroy);
    }
    (void)close(card);
    card = -1;
    mapping = MAP_FAILED;
    map_size = 0;
    handle = fb_id = 0;
    scanning = have_saved = use_modeset = 0;
}

void hw_midi_close(int fd)
{
    if (fd < 0)
        return;
    /* Clear O_NONBLOCK and drain rawmidi TX (retrying across EINTR if another
     * shutdown signal arrives) so snd_serial_generic_tx_work finishes before
     * close() frees substream->runtime (avoids 6.12 kernel Oops / D-state hang). */
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0 && (flags & O_NONBLOCK))
        (void)fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);
    int stream = SNDRV_RAWMIDI_STREAM_OUTPUT;
    while (ioctl(fd, SNDRV_RAWMIDI_IOCTL_DRAIN, &stream) < 0 && errno == EINTR)
        ;
    struct timespec settle = { .tv_nsec = 50000000L };
    while (nanosleep(&settle, &settle) < 0 && errno == EINTR)
        ;
    (void)close(fd);
}

void hw_install_stop_signals(void (*handler)(int))
{
    /* Use sigaction without SA_RESETHAND so repeated SIGTERM signals during
     * systemd teardown cannot revert to SIG_DFL and kill the process mid-MIDI. */
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    (void)sigaction(SIGINT, &sa, NULL);
    (void)sigaction(SIGTERM, &sa, NULL);
}
