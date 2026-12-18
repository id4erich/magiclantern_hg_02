/**
 * EOS M AF: one-shot AF in crop_rec presets (x5 preview), Up/Down focus drive while recording.
 * See docs/superpowers/specs/2026-10-30-eosm-af-design.md
 *
 * Module name is af_eosm on purpose: modules get keys in alphabetical order, and crop_rec
 * has its own use for Up/Down, so we must see them first.
 */

#include <module.h>
#include <dryos.h>
#include <property.h>
#include <menu.h>
#include <config.h>
#include <lens.h>
#include <shoot.h>
#include <focus.h>
#include <propvalues.h>
#include <notify_box.h>
#include <bmp.h>
#include "eosm_af_decide.h"

/* crop_rec may not be loaded; ret_0 then */
extern WEAK_FUNC(ret_0) int crop_rec_is_enabled();

static CONFIG_INT("eosm_af.enabled", eosm_af_enabled, 0);
static CONFIG_INT("eosm_af.keys",    eosm_af_keys, 1);       // KEYS_*
static CONFIG_INT("eosm_af.x1",      eosm_af_x1, 0);
static CONFIG_INT("eosm_af.rec",     eosm_af_rec, 0);
static CONFIG_INT("eosm_af.timeout", eosm_af_timeout, 30);   // 0.1 s units
static CONFIG_INT("eosm_af.steps",   eosm_af_steps, 1);      // lens steps per key press / dial click
static CONFIG_INT("eosm_af.debug",   eosm_af_debug, 0);      // show received keys and state on screen

/* called by mlv_lite and crop_rec: 1 = keep Canon AF working while recording (slower, but AF needs it) */
int eosm_af_rec_active()
{
    return eosm_af_enabled && eosm_af_rec && !is_manual_focus();
}

enum { KEYS_OFF, KEYS_UP_DOWN_REC, KEYS_UP_DOWN, KEYS_DIAL };

static volatile int af_busy = 0;
static volatile int af_result = -1;  // -1 = pending, 0 = focused, other = failed

/* debug: last few things that happened, oldest first, so one message can't hide another */
#define DBG_TOKENS 9
static char dbg[DBG_TOKENS][10];

static void dbg_add(const char * fmt, int value)
{
    if (!eosm_af_debug) return;

    for (int i = 0; i < DBG_TOKENS - 1; i++)
        memcpy(dbg[i], dbg[i+1], sizeof(dbg[0]));
    snprintf(dbg[DBG_TOKENS-1], sizeof(dbg[0]), fmt, value);

    char msg[DBG_TOKENS * 11 + 1];
    int len = 0;
    for (int i = 0; i < DBG_TOKENS; i++)
        len += snprintf(msg + len, sizeof(msg) - len, "%s ", dbg[i]);
    NotifyBox(10000, "%s", msg);
}

/* user hints; the debug log replaces them */
#define HINT(...) do { if (!eosm_af_debug) NotifyBox(__VA_ARGS__); } while (0)

/* sent at the end of a LiveView AF operation; FOCUS_CONFIRMATION only works outside LiveView */
PROP_HANDLER(PROP_LV_AF_RESULT)
{
    af_result = buf[0];
    dbg_add("AF=%d", af_result);

    /* crop_rec hides Canon's focus box, so tell the user how it went */
    if (eosm_af_enabled && lv && is_movie_mode() && !gui_menu_shown())
        HINT(1000, af_result ? "AF failed - focus manually" : "AF OK");
}

static void eosm_af_task(void * unused)
{
    /* start only if the shutter is really held (the AE lock key also reports it as held, can't tell them apart) */
    int held = 0;
    for (int t = 0; t < 100 && !held; t += 10)
    {
        held = get_halfshutter_pressed();
        if (!held) msleep(10);
    }
    if (!held)
    {
        dbg_add("noHS", 0);
        af_busy = 0;
        return;
    }

    int old_zoom = lv_dispsize;
    set_lv_zoom(1);
    dbg_add("z%d", lv_dispsize);

    /* set_lv_zoom sleeps; recording may have started meanwhile - never half-press in x5 while recording */
    if (RECORDING || !lv)
    {
        af_busy = 0;
        return;
    }

    af_result = -1;
    SW1(1, 0);

    int recording = 0;
    for (int t = 0; t < eosm_af_timeout * 100; t += 20)
    {
        if (RECORDING) { recording = 1; break; }
        if (af_result >= 0) break;
        msleep(20);
    }
    SW1(0, 0);

    if (!recording)
    {
        if (af_result < 0)
        {
            dbg_add("timeout", 0);
            HINT(2000, "AF: no result - focus manually");
        }

        /* crop_rec snaps back to x5 by itself; without it, restore the zoom ourselves */
        if (!crop_rec_is_enabled() && lv_dispsize != old_zoom)
            set_lv_zoom(old_zoom);
    }

    af_busy = 0;
}

/* Left and Right can't be used: in LiveView, EOS M sends them as half-shutter (AE lock) and 0x54 (generic) */
static int focus_dir(unsigned int key)
{
    /* a short press on Down arrives here on release; holding it still opens the ML menu */
    if (eosm_af_keys == KEYS_UP_DOWN || (eosm_af_keys == KEYS_UP_DOWN_REC && RECORDING))
    {
        if (key == MODULE_KEY_PRESS_DOWN)  return -1;
        if (key == MODULE_KEY_PRESS_UP)    return  1;
    }
    else if (eosm_af_keys == KEYS_DIAL)
    {
        if (key == MODULE_KEY_WHEEL_LEFT)  return -1;
        if (key == MODULE_KEY_WHEEL_RIGHT) return  1;
    }
    return 0;
}

/* sent all the time by Canon code; GMT_OLC_INFO_CHANGED from platform/EOSM.202/gui.h */
#define GMT_OLC_INFO_CHANGED_EOSM 105

/* debug only: log what the camera really sends, before translation */
static unsigned int eosm_af_raw_cbr(unsigned int ctx)
{
    struct event * event = (struct event *) ctx;
    int code = event->param;
    if (eosm_af_enabled && eosm_af_debug && lv && !gui_menu_shown() && code >= 0 && code != GMT_OLC_INFO_CHANGED_EOSM)
        dbg_add(get_halfshutter_pressed() ? "%x*" : "%x", code);
    return 1;
}

static unsigned int eosm_af_keypress_cbr(unsigned int key)
{
    if (!eosm_af_enabled || !lv) return 1;

    struct eosm_af_state s = {
        .recording     = RECORDING,
        .lv_zoom       = lv_dispsize,
        .manual_focus  = is_manual_focus(),
        .continuous_af = is_continuous_af(),
        .movie_mode    = is_movie_mode(),
        .menu_shown    = gui_menu_shown(),
        .x1_switch     = eosm_af_x1,
        .rec_af        = eosm_af_rec,
    };

    if (key == MODULE_KEY_PRESS_HALFSHUTTER)
    {
        /* our own SW1 press comes back here; let it through */
        if (af_busy) return 1;

        switch (eosm_af_decide_halfshutter(&s))
        {
            case EOSM_AF_X1_THEN_AF:
                af_busy = 1;
                task_create("eosm_af_task", 0x1c, 0x1000, eosm_af_task, 0);
                return 0;
            case EOSM_AF_BLOCK_MANUAL:
                HINT(1500, eosm_af_keys == KEYS_DIAL ? "Manual focus: turn the dial" : eosm_af_keys ? "Manual focus: use Up/Down" : "AF is blocked while recording");
                return 0;
            default:
                return 1;
        }
    }

    int dir = focus_dir(key);
    if (dir && eosm_af_can_drive(&s))
    {
        /* don't fight Canon's AF for the lens motor */
        if (af_busy) return 0;

        lens_focus_enqueue_step(dir * eosm_af_steps);

        /* focus_pos is the position before this move; it must change between presses */
        dbg_add("F%d", dir * eosm_af_steps);
        dbg_add("pos%d", lens_info.focus_pos);
        if (mirror_down || lens_info.job_state) dbg_add("busy%d", lens_info.job_state);
        HINT(1000, "Focus %s%d (pos %d)", dir > 0 ? "+" : "", dir * eosm_af_steps, lens_info.focus_pos);
        return 0;
    }

    return 1;
}

static MENU_UPDATE_FUNC(eosm_af_update)
{
    if (is_manual_focus())
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Set lens/camera to AF for ML focus drive");
    else if (is_continuous_af())
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Disable Movie Servo AF");
}

static MENU_UPDATE_FUNC(eosm_af_timeout_update)
{
    MENU_SET_VALUE("%d.%ds", eosm_af_timeout / 10, eosm_af_timeout % 10);
}

/* Lens test: tries every way we have to move the lens and shows which bytes of PROP_LV_LENS react.
 * The EOS M layout of that property is a guess in lens.h, so focus_pos can't be trusted. */
#define LENS_RAW_LEN 61     /* sizeof(struct prop_lv_lens) on EOS M */
static uint8_t lens_raw[LENS_RAW_LEN];
static uint8_t lens_base[LENS_RAW_LEN];
static volatile uint8_t lens_moved[LENS_RAW_LEN];
static volatile int focus_done_count = 0;
static volatile int focus_done_value = 0;
static volatile int lens_test_running = 0;

PROP_HANDLER(PROP_LV_LENS)
{
    if (!lens_test_running) return;
    memcpy(lens_raw, buf, MIN(len, LENS_RAW_LEN));
    for (int i = 0; i < LENS_RAW_LEN; i++)
        if (lens_raw[i] != lens_base[i]) lens_moved[i] = 1;
}

PROP_HANDLER(PROP_LV_FOCUS_DONE)
{
    focus_done_count++;
    focus_done_value = buf[0];
}

enum { TEST_IDLE, TEST_AF, TEST_NEAR, TEST_FAR, TEST_DIRECT, TEST_COUNT };
static const char * const lens_test_names[TEST_COUNT] = { "idle", "AF", "+3", "-3", "direct" };

static int lens_test_step(int step)
{
    switch (step)
    {
        case TEST_AF:
            af_result = -1;
            SW1(1, 0);
            for (int t = 0; t < 3000 && af_result < 0; t += 20) msleep(20);
            SW1(0, 0);
            return af_result;

        case TEST_NEAR: return lens_focus( 5, 3, 1, 0);
        case TEST_FAR:  return lens_focus(-5, 3, 1, 0);

        case TEST_DIRECT:
            /* same command, without the mirror / job state checks from lens_focus */
            for (int i = 0; i < 5; i++)
            {
                int cmd = 3;
                prop_request_change_wait(PROP_LV_LENS_DRIVE_REMOTE, &cmd, 4, 1000);
                msleep(100);
            }
            return 0;
    }
    return 0;
}

static void lens_test_task()
{
    static char lines[TEST_COUNT + 1][60];
    char log[256];

    msleep(1000);
    if (!lv || RECORDING || af_busy)
    {
        NotifyBox(3000, "Lens test: LiveView, not recording");
        return;
    }

    af_busy = 1;    /* our half-press must not be handled as a user request */
    lens_test_running = 1;
    msleep(500);

    FILE * f = FIO_CreateFile("ML/LOGS/LENSTEST.LOG");
    snprintf(lines[0], sizeof(lines[0]), "mirror %d job %d status %d af %x caf %d",
        mirror_down, lens_info.job_state, lv_focus_status, af_mode, is_continuous_af());

    for (int step = 0; step < TEST_COUNT; step++)
    {
        NotifyBox(5000, "Lens test: %s", lens_test_names[step]);
        memcpy(lens_base, lens_raw, LENS_RAW_LEN);
        for (int i = 0; i < LENS_RAW_LEN; i++) lens_moved[i] = 0;
        focus_done_count = 0;
        focus_done_value = 0;

        int ret = lens_test_step(step);
        msleep(1000);

        char * line = lines[step + 1];
        int len = snprintf(line, sizeof(lines[0]), "%s: %d done %d/%x |",
            lens_test_names[step], ret, focus_done_count, focus_done_value);
        for (int i = 0; i < LENS_RAW_LEN && len < (int) sizeof(lines[0]) - 4; i++)
            if (lens_moved[i]) len += snprintf(line + len, sizeof(lines[0]) - len, " %x", i);

        if (f)
        {
            int n = snprintf(log, sizeof(log), "%s\n  ", line);
            for (int i = 0; i < LENS_RAW_LEN; i++)
                n += snprintf(log + n, sizeof(log) - n, "%02x", lens_raw[i]);
            n += snprintf(log + n, sizeof(log) - n, "\n");
            FIO_WriteFile(f, log, n);
        }
    }

    if (f)
    {
        FIO_WriteFile(f, lines[0], strlen(lines[0]));
        FIO_CloseFile(f);
    }

    lens_test_running = 0;
    af_busy = 0;
    NotifyBoxHide();

    /* keep it on screen long enough to take a picture */
    for (int t = 0; t < 200 && !gui_menu_shown(); t++)
    {
        for (int i = 0; i <= TEST_COUNT; i++)
            bmp_printf(FONT_MED, 20, 60 + i * 25, "%s", lines[i]);
        msleep(100);
    }
    redraw();
}

static MENU_SELECT_FUNC(lens_test_select)
{
    gui_stop_menu();
    run_in_separate_task(lens_test_task, 0);
}

static struct menu_entry eosm_af_menu[] =
{
    {
        .name       = "EOS M AF",
        .priv       = &eosm_af_enabled,
        .max        = 1,
        .update     = eosm_af_update,
        .depends_on = DEP_LIVEVIEW | DEP_MOVIE_MODE,
        .help       = "Keys used here override crop_rec Customize buttons.",
        .help2      = "Don't combine with mlv_lite Rec trigger = Half-shutter.",
        .children   = (struct menu_entry[])
        {
            {
                .name    = "Manual focus keys",
                .priv    = &eosm_af_keys,
                .max     = 3,
                .choices = CHOICES("OFF", "Up/Down (REC only)", "Up/Down", "Dial"),
                .help    = "Drive the lens with these keys instead of their normal function.",
            },
            {
                .name    = "Steps per press",
                .priv    = &eosm_af_steps,
                .min     = 1,
                .max     = 20,
                .help    = "Lens steps per key press or dial click. One may be too small to see.",
            },
            {
                .name    = "AF while recording",
                .priv    = &eosm_af_rec,
                .max     = 1,
                .help    = "Let half-shutter run Canon AF while recording in x5.",
                .help2   = "Overrides Small hacks and Brighten LV method; slower card writes.",
            },
            {
                .name    = "AF in crop (x1 switch)",
                .priv    = &eosm_af_x1,
                .max     = 1,
                .help    = "In x5 crop presets, half-shutter switches to x1, runs one-shot AF,",
                .help2   = "then crop_rec returns to x5. Try it only if AF fails in x5.",
            },
            {
                .name    = "AF timeout",
                .priv    = &eosm_af_timeout,
                .min     = 5,
                .max     = 30,
                .update  = eosm_af_timeout_update,
                .help    = "How long to wait for the AF result in x1.",
            },
            {
                .name    = "Debug keys",
                .priv    = &eosm_af_debug,
                .max     = 1,
                .help    = "Show raw button codes, AF result and lens position (bug reports).",
                .help2   = "50=half-press/left 54=right 2a=up 2c=down 2/3=dial, *=shutter held.",
            },
            {
                .name    = "Lens test",
                .select  = lens_test_select,
                .help    = "Try to move the lens in several ways and show the results.",
                .help2   = "Takes 15 seconds. Also saved as ML/LOGS/LENSTEST.LOG.",
            },
            MENU_EOL
        },
    },
};

static unsigned int eosm_af_init()
{
    menu_add("Focus", eosm_af_menu, COUNT(eosm_af_menu));
    return 0;
}

static unsigned int eosm_af_deinit()
{
    return 0;
}

MODULE_INFO_START()
    MODULE_INIT(eosm_af_init)
    MODULE_DEINIT(eosm_af_deinit)
MODULE_INFO_END()

MODULE_PROPHANDLERS_START()
    MODULE_PROPHANDLER(PROP_LV_AF_RESULT)
    MODULE_PROPHANDLER(PROP_LV_LENS)
    MODULE_PROPHANDLER(PROP_LV_FOCUS_DONE)
MODULE_PROPHANDLERS_END()

MODULE_CBRS_START()
    MODULE_CBR(CBR_KEYPRESS_RAW, eosm_af_raw_cbr, 0)
    MODULE_CBR(CBR_KEYPRESS, eosm_af_keypress_cbr, 0)
MODULE_CBRS_END()

MODULE_CONFIGS_START()
    MODULE_CONFIG(eosm_af_enabled)
    MODULE_CONFIG(eosm_af_keys)
    MODULE_CONFIG(eosm_af_x1)
    MODULE_CONFIG(eosm_af_rec)
    MODULE_CONFIG(eosm_af_timeout)
    MODULE_CONFIG(eosm_af_steps)
    MODULE_CONFIG(eosm_af_debug)
MODULE_CONFIGS_END()
