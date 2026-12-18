#include <dryos.h>
#include <property.h>
#include <propvalues.h>
#include <lens.h>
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
extern WEAK_FUNC(ret_0) int crop_rec_picture_brightness();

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

/* Canon keeps a copy of all image processing registers in RAM; shamem_read looks them up there,
 * using the lower 18 bits of the address. Save it to compare a black picture with a good one. */
static void dump_registers(const char * kind)
{
    static uint32_t chunk[1024];
    static volatile int busy = 0;
    if (busy) return;
    busy = 1;

    char name[40];
    struct tm now;
    LoadCalendarFromRTC(&now);
    snprintf(name, sizeof(name), "ML/LOGS/%s%02d%02d%02d.REG", kind, now.tm_hour, now.tm_min, now.tm_sec);

    FILE * f = FIO_CreateFile(name);
    if (f)
    {
        for (uint32_t offset = 0; offset < 0x40000; offset += sizeof(chunk))
        {
            for (int i = 0; i < COUNT(chunk); i++)
                chunk[i] = shamem_read(0xC0F00000 + offset + i * 4);
            FIO_WriteFile(f, chunk, sizeof(chunk));
        }
        FIO_CloseFile(f);
    }
    busy = 0;
}

static volatile int black_screens = 0;

/* called by crop_rec before it tries to recover */
int eosm_boot_log_black_screen()
{
    if (!running) return 0;
    if (!black_screens) dump_registers("B");
    black_screens++;
    return 1;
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
    int black_logged = 0;
    int good_saved = 0;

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
            snprintf(line, sizeof(line), "%6d %s frames+%d Y%d\n", t, changed ? state : "  same", f - last_frames, crop_rec_picture_brightness());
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

        if (black_screens != black_logged)
        {
            snprintf(line, sizeof(line), "%6d   black picture, switching again (%d)\n", t, black_screens);
            add(line);
            black_logged = black_screens;
        }

        /* reference: the same preset with a good picture */
        if (!good_saved && t - start >= 5000 && lv_dispsize == 5 && crop_rec_picture_brightness() > 0)
        {
            dump_registers("G");
            good_saved = 1;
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
