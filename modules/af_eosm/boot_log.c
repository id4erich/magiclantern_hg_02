#include <dryos.h>
#include <property.h>
#include <propvalues.h>
#include <lens.h>
#include <vram.h>
#include <gui-common.h>
#include "boot_log.h"

#define BOOT_LOG_FILE "ML/LOGS/BOOTLOG.TXT"
#define BOOT_LOG_SECONDS 60

extern int ml_shutdown_requested;
extern int kill_canon_gui_mode;
extern int canon_gui_front_buffer_disabled();

/* from crop_rec; 0 if not loaded */
extern WEAK_FUNC(ret_0) int crop_rec_is_enabled();
extern WEAK_FUNC(ret_0) int crop_rec_lv_startup_delay();

static volatile int running = 0;
static volatile int frames = 0;

/* written by the GUI task, read by ours */
static volatile int keys[16];
static volatile int keys_head = 0;

static char buf[2048];
static int buf_len = 0;

void boot_log_frame()
{
    frames++;
}

void boot_log_key(int code)
{
    if (!running) return;
    keys[keys_head % COUNT(keys)] = code;
    keys_head++;
}

static void flush()
{
    if (!buf_len) return;
    FILE * f = FIO_CreateFileOrAppend(BOOT_LOG_FILE);
    if (!f) return;
    FIO_WriteFile(f, buf, buf_len);
    FIO_CloseFile(f);
    buf_len = 0;
}

static void add(const char * line)
{
    int len = strlen(line);
    if (buf_len + len > (int) sizeof(buf)) return;
    memcpy(buf + buf_len, line, len);
    buf_len += len;
}

/* average brightness of the picture sent to the screen: tells a black picture from a display that is off */
static int picture_brightness()
{
    struct vram_info * vram = get_yuv422_vram();
    if (!lv || !vram || !vram->vram || vram->width <= 0 || vram->height <= 0) return -1;

    uint8_t * p = (uint8_t *) UNCACHEABLE(vram->vram);
    int sum = 0, count = 0;
    for (int y = vram->height / 8; y < vram->height; y += vram->height / 8)
        for (int x = 16; x < vram->width; x += 32, count++)
            sum += p[y * vram->pitch + x * 2 + 1];   /* UYVY */
    return count ? sum / count : -1;
}

static void boot_log_task(void * unused)
{
    char line[160];
    struct tm now;
    LoadCalendarFromRTC(&now);

    int start = get_ms_clock();
    snprintf(line, sizeof(line), "\n== boot %04d-%02d-%02d %02d:%02d:%02d, log starts at %d ms, crop_rec %d, startup delay %d, kill gui %d\n",
        now.tm_year + 1900, now.tm_mon + 1, now.tm_mday, now.tm_hour, now.tm_min, now.tm_sec,
        start, crop_rec_is_enabled(), crop_rec_lv_startup_delay(), kill_canon_gui_mode);
    add(line);
    flush();    /* something must be left even if the camera hangs right away */

    char state[100];
    char old_state[100] = "";
    int keys_tail = 0;
    int last_second = start;
    int last_flush = start;
    int last_frames = frames;

    while (get_ms_clock() - start < BOOT_LOG_SECONDS * 1000 && !ml_shutdown_requested && !RECORDING)
    {
        int t = get_ms_clock();

        snprintf(state, sizeof(state), "lv%d paused%d zoom%d movie%d gui%d display%d canongui_off%d lens%d job%d hs%d",
            lv, lv_paused, lv_dispsize, is_movie_mode(), gui_state, display_is_on(),
            canon_gui_front_buffer_disabled(), lens_info.lens_exists, lens_info.job_state, get_halfshutter_pressed());

        int changed = !streq(state, old_state);
        if (changed || t - last_second >= 1000)
        {
            int f = frames;
            snprintf(line, sizeof(line), "%6d %s frames+%d Y%d\n", t, changed ? state : "  same", f - last_frames, picture_brightness());
            add(line);
            memcpy(old_state, state, sizeof(old_state));
            last_frames = f;
            last_second = t;
        }

        for (; keys_tail < keys_head; keys_tail++)
        {
            snprintf(line, sizeof(line), "%6d   key %x\n", t, keys[keys_tail % COUNT(keys)]);
            add(line);
        }

        if (t - last_flush >= 2000)
        {
            flush();
            last_flush = t;
        }
        msleep(50);
    }

    running = 0;
    add(ml_shutdown_requested ? "   end: power off\n" : RECORDING ? "   end: recording\n" : "   end: time is up\n");
    flush();
}

void boot_log_start()
{
    running = 1;
    task_create("boot_log_task", 0x1c, 0x1000, boot_log_task, 0);
}
