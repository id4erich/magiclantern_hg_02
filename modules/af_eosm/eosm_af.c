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

/* Lens test: tries every way we have to move the lens and shows how the lens position reacts.
 *
 * PROP_LV_LENS_DRIVE_REMOTE (lens_focus) is acknowledged on EOS M, but doesn't move EF-M lenses.
 * Canon code turns it into PROP_LV_FOCUS { 1, step_hi, step_lo, 0xFF, 0xFF } with a step of only 1..3;
 * the property itself takes 16 bits. Addresses are for firmware 2.0.2. */
#define CANON_PROP_REQUEST_CHANGE   0xFF11FB04
#define CANON_PROP_REQUEST_CHANGE_0 0xE92D43F8  /* first instruction, to make sure it's the right firmware */

#define LENS_RAW_LEN 61     /* sizeof(struct prop_lv_lens) on EOS M */
static volatile uint8_t lens_raw[LENS_RAW_LEN];
static volatile int focus_done_count = 0;
static volatile int focus_done_value = 0;

PROP_HANDLER(PROP_LV_LENS)
{
    for (int i = 0; i < MIN((int) len, LENS_RAW_LEN); i++)
        lens_raw[i] = ((uint8_t *) buf)[i];
}

PROP_HANDLER(PROP_LV_FOCUS_DONE)
{
    focus_done_count++;
    focus_done_value = buf[0];
}

/* offsets checked on camera: these change when Canon's AF moves the lens */
static int lens_pos()  { return (lens_raw[0x20] << 8) | lens_raw[0x21]; }
static int lens_dist() { return (lens_raw[0x30] << 8) | lens_raw[0x31]; }

/* step: > 0 and < 0 are opposite directions; mode: 0xFF = same as Canon's remote drive, 7 = early ML */
static void lens_drive_raw(int step, int mode)
{
    void (*canon_prop_request_change)(unsigned, const void *, unsigned) = (void *) CANON_PROP_REQUEST_CHANGE;
    uint8_t cmd[5] = { 1, (step >> 8) & 0xFF, step & 0xFF, mode, mode == 0xFF ? 0xFF : 0 };
    canon_prop_request_change(PROP_LV_FOCUS, cmd, sizeof(cmd));
}

static const struct { const char * name; int step; int mode; } lens_tests[] = {
    { "AF",     0,    0    },
    { "C+16",   16,   0xFF }, { "C-16",  -16,  0xFF },
    { "C+64",   64,   0xFF }, { "C-64",  -64,  0xFF },
    { "C+256",  256,  0xFF }, { "C-256", -256, 0xFF },
    { "M+64",   64,   7    }, { "M-64",  -64,  7    },
    { "M+256",  256,  7    }, { "M-256", -256, 7    },
};

static void lens_test_task()
{
    static char lines[COUNT(lens_tests) + 1][60];
    char log[256];

    msleep(1000);
    if (!lv || RECORDING || af_busy || is_manual_focus() || MEM(CANON_PROP_REQUEST_CHANGE) != CANON_PROP_REQUEST_CHANGE_0)
    {
        NotifyBox(3000, "Lens test: LiveView, AF mode, not recording");
        return;
    }

    af_busy = 1;    /* our half-press must not be handled as a user request */

    FILE * f = FIO_CreateFile("ML/LOGS/LENSTEST.LOG");
    int works = -1;

    for (int i = 0; i < COUNT(lens_tests) && lv && !RECORDING; i++)
    {
        NotifyBox(5000, "Lens test: %s", lens_tests[i].name);
        int pos = lens_pos();
        int dist = lens_dist();
        focus_done_count = 0;
        focus_done_value = 0;
        af_result = -1;

        if (lens_tests[i].step == 0)
        {
            SW1(1, 0);
            for (int t = 0; t < 3000 && af_result < 0; t += 20) msleep(20);
            SW1(0, 0);
        }
        else
        {
            lens_drive_raw(lens_tests[i].step, lens_tests[i].mode);
        }

        /* let it finish; big moves may take a while */
        msleep(1000);

        int moved = lens_pos() - pos;
        if (moved && lens_tests[i].step && works < 0) works = i;

        snprintf(lines[i + 1], sizeof(lines[0]), "%s: pos %d>%d (%d) %d>%dcm done %d/%x",
            lens_tests[i].name, pos, lens_pos(), moved, dist, lens_dist(), focus_done_count, focus_done_value);

        if (f)
        {
            int n = snprintf(log, sizeof(log), "%s\n  ", lines[i + 1]);
            for (int j = 0; j < LENS_RAW_LEN; j++)
                n += snprintf(log + n, sizeof(log) - n, "%02x", lens_raw[j]);
            n += snprintf(log + n, sizeof(log) - n, "\n");
            FIO_WriteFile(f, log, n);
        }
    }

    snprintf(lines[0], sizeof(lines[0]), "RESULT: %s", works < 0 ? "lens did not move" : lens_tests[works].name);
    if (f)
    {
        FIO_WriteFile(f, lines[0], strlen(lines[0]));
        FIO_CloseFile(f);
    }

    af_busy = 0;
    NotifyBoxHide();

    /* keep it on screen long enough to take a picture */
    for (int t = 0; t < 200 && !gui_menu_shown(); t++)
    {
        for (int i = 0; i < COUNT(lines); i++)
            bmp_printf(FONT_MED, 20, 50 + i * 25, "%s", lines[i]);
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
