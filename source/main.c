#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <ppu-types.h>
#include <sys/process.h>
#include <io/pad.h>
#include <rsx/rsx.h>
#include <sysutil/sysutil.h>
#include <sysutil/video.h>
#include "font5x7.h"

SYS_PROCESS_PARAM(1001, 0x100000);

#define FRAME_BUFFER_COUNT 2
#define DEFAULT_CB_SIZE 0x80000
#define HOST_ADDR_ALIGNMENT 1024*1024
#define HOSTBUFFER_SIZE (64*1024*1024)
#define GCM_LABEL_INDEX 255

static gcmContextData *context;
static u32 frame_index;
static u32 color_offset[FRAME_BUFFER_COUNT];
static u32 color_pitch;
static u32 depth_offset;
static u32 depth_pitch;
static u32 label_value = 1;
static u32 width = 1280, height = 720;
static volatile int quit;
static u32 *framebuffers[FRAME_BUFFER_COUNT];

static void draw_char(u32 x, u32 y, char c, u32 rgb)
{
    const u8 *glyph = font5x7_glyph((u8)c);
    for (u32 row = 0; row < 7; ++row) {
        u32 bits = glyph[row];
        for (u32 col = 0; col < 5; ++col) {
            if (bits & (1u << (4 - col))) {
                u32 px = x + col * 2;
                u32 py = y + row * 2;
                if (px < width && py < height)
                    framebuffers[frame_index][py * width + px] = rgb;
            }
        }
    }
}

static void draw_text(u32 x, u32 y, const char *text, u32 rgb)
{
    u32 cursor = x;
    for (; *text; ++text) {
        draw_char(cursor, y, *text, rgb);
        cursor += 14;
    }
}

static void draw_background(void)
{
    for (u32 y = 0; y < height; ++y) {
        u32 *row = framebuffers[frame_index] + y * width;
        for (u32 x = 0; x < width; ++x)
            row[x] = 0x00122536;
    }
}

static void draw_startup_screen(void)
{
    draw_background();
    draw_text(64, 64, "GSA RECOMP PS3", 0x00ffffff);
    draw_text(64, 96, "MILESTONE 2", 0x00ffffff);
    draw_text(64, 128, "TEXT OUTPUT OK", 0x0000ff88);
    draw_text(64, 160, "NO DISC OR GAME DATA", 0x00ffcc44);
    draw_text(8, 192, "EXIT: SELECT + START OR PS BUTTON", 0x00ffffff);
}

static void exit_cb(u64 state, u64 param, void *userdata)
{
    (void)param;
    (void)userdata;
    if (state == SYSUTIL_EXIT_GAME)
        quit = 1;
}

static void wait_finish(void)
{
    rsxSetWriteBackendLabel(context, GCM_LABEL_INDEX, label_value);
    rsxFlushBuffer(context);
    while (*(vu32 *)gcmGetLabelAddress(GCM_LABEL_INDEX) != label_value)
        usleep(30);
    ++label_value;
}

static void wait_rsx_idle(void)
{
    rsxSetWriteBackendLabel(context, GCM_LABEL_INDEX, label_value);
    rsxSetWaitLabel(context, GCM_LABEL_INDEX, label_value);
    ++label_value;
    wait_finish();
}

static void set_target(u32 index)
{
    gcmSurface surface;
    memset(&surface, 0, sizeof(surface));
    surface.colorFormat = GCM_SURFACE_X8R8G8B8;
    surface.colorTarget = GCM_SURFACE_TARGET_0;
    surface.colorLocation[0] = GCM_LOCATION_RSX;
    surface.colorOffset[0] = color_offset[index];
    surface.colorPitch[0] = color_pitch;
    surface.colorLocation[1] = GCM_LOCATION_RSX;
    surface.colorLocation[2] = GCM_LOCATION_RSX;
    surface.colorLocation[3] = GCM_LOCATION_RSX;
    surface.colorOffset[1] = 0;
    surface.colorOffset[2] = 0;
    surface.colorOffset[3] = 0;
    surface.colorPitch[1] = 64;
    surface.colorPitch[2] = 64;
    surface.colorPitch[3] = 64;
    surface.depthFormat = GCM_SURFACE_ZETA_Z24S8;
    surface.depthLocation = GCM_LOCATION_RSX;
    surface.depthOffset = depth_offset;
    surface.depthPitch = depth_pitch;
    surface.type = GCM_SURFACE_TYPE_LINEAR;
    surface.antiAlias = GCM_SURFACE_CENTER_1;
    surface.width = width;
    surface.height = height;
    rsxSetSurface(context, &surface);
    rsxSetColorMask(context, GCM_COLOR_MASK_B | GCM_COLOR_MASK_G |
                              GCM_COLOR_MASK_R | GCM_COLOR_MASK_A);
    rsxSetColorMaskMrt(context, 0);
    rsxSetScissor(context, 0, 0, (u16)width, (u16)height);
}

static void flip(void)
{
    if (gcmSetFlip(context, frame_index) == 0) {
        rsxFlushBuffer(context);
        gcmSetWaitFlip(context);
    }
    frame_index ^= 1;
    set_target(frame_index);
}

int main(void)
{
    void *host = memalign(HOST_ADDR_ALIGNMENT, HOSTBUFFER_SIZE);
    if (!host)
        return 1;
    if (rsxInit(&context, DEFAULT_CB_SIZE, HOSTBUFFER_SIZE, host) != 0)
        return 2;

    videoState state;
    videoResolution resolution;
    videoConfiguration config;
    static const u32 resolution_ids[] = {
        VIDEO_RESOLUTION_720, VIDEO_RESOLUTION_1080,
        VIDEO_RESOLUTION_480, VIDEO_RESOLUTION_576
    };
    u32 resolution_id = 0;
    int configured = 0;

    memset(&state, 0, sizeof(state));
    memset(&config, 0, sizeof(config));
    for (u32 i = 0; i < sizeof(resolution_ids) / sizeof(resolution_ids[0]); ++i) {
        if (videoGetResolutionAvailability(VIDEO_PRIMARY, resolution_ids[i],
                                           VIDEO_ASPECT_AUTO, 0) != 1)
            continue;
        if (videoGetResolution(resolution_ids[i], &resolution) != 0)
            continue;
        config.resolution = (u8)resolution_ids[i];
        config.format = VIDEO_BUFFER_FORMAT_XRGB;
        config.aspect = VIDEO_ASPECT_AUTO;
        config.pitch = (u32)resolution.width * 4;
        if (videoConfigure(VIDEO_PRIMARY, &config, NULL, 0) == 0) {
            resolution_id = resolution_ids[i];
            configured = 1;
            break;
        }
    }
    if (!configured)
        return 5;
    videoGetState(VIDEO_PRIMARY, 0, &state);
    if (videoGetResolution(resolution_id, &resolution) != 0)
        return 6;
    width = resolution.width;
    height = resolution.height;
    wait_rsx_idle();
    gcmSetFlipMode(GCM_FLIP_VSYNC);

    color_pitch = width * 4;
    depth_pitch = width * 4;

    for (u32 i = 0; i < FRAME_BUFFER_COUNT; ++i) {
        u32 *fb = (u32 *)rsxMemalign(64, height * color_pitch);
        if (!fb)
            return 3;
        memset(fb, 0, height * color_pitch);
        framebuffers[i] = fb;
        rsxAddressToOffset(fb, &color_offset[i]);
        gcmSetDisplayBuffer(i, color_offset[i], color_pitch, width, height);
    }

    u32 *depth = (u32 *)rsxMemalign(64, height * depth_pitch);
    if (!depth)
        return 4;
    rsxAddressToOffset(depth, &depth_offset);

    for (u32 i = 0; i < FRAME_BUFFER_COUNT; ++i) {
        frame_index = i;
        draw_startup_screen();
    }
    frame_index = 0;
    set_target(frame_index);
    sysUtilRegisterCallback(0, exit_cb, NULL);

    padInfo padinfo;
    padData paddata;

    while (!quit) {
        sysUtilCheckCallback();
        wait_finish();
        flip();

        ioPadGetInfo(&padinfo);
        for (int i = 0; i < MAX_PADS; ++i) {
            if (!padinfo.status[i])
                continue;
            if (ioPadGetData(i, &paddata) != 0)
                continue;
            if (paddata.len > 0 && paddata.BTN_START && paddata.BTN_SELECT)
                quit = 1;
        }
        usleep(16000);
    }
    return 0;
}
