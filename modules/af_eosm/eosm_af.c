/**
 * EOS M AF: one-shot AF in crop_rec presets (x5 preview), arrow-key focus drive while recording.
 * See docs/superpowers/specs/2026-10-30-eosm-af-design.md
 *
 * Module name is af_eosm on purpose: modules get keys in alphabetical order, and crop_rec
 * swallows unassigned arrows while recording in x5, so we must see them first.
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
#include "eosm_af_decide.h"

/* crop_rec may not be loaded; ret_0 then */
extern WEAK_FUNC(ret_0) int crop_rec_is_enabled();

static CONFIG_INT("eosm_af.enabled", eosm_af_enabled, 0);
static CONFIG_INT("eosm_af.keys",    eosm_af_keys, 1);       // 0 = OFF, 1 = Left/Right, 2 = Up/Down
static CONFIG_INT("eosm_af.x1",      eosm_af_x1, 1);
static CONFIG_INT("eosm_af.timeout", eosm_af_timeout, 30);   // 0.1 s units
static CONFIG_INT("eosm_af.steps",   eosm_af_steps, 1);      // lens steps per arrow press
static CONFIG_INT("eosm_af.debug",   eosm_af_debug, 0);      // show received keys and state on screen

static volatile int af_busy = 0;
static volatile int af_result = -1;  // -1 = pending, 0 = focused, other = failed

/* sent at the end of a LiveView AF operation; FOCUS_CONFIRMATION only works outside LiveView */
PROP_HANDLER(PROP_LV_AF_RESULT)
{
    af_result = buf[0];
}

static void eosm_af_task(void * unused)
{
    int old_zoom = lv_dispsize;
    set_lv_zoom(1);
    if (eosm_af_debug) NotifyBox(2000, "AF task: zoom %d -> %d", old_zoom, lv_dispsize);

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
    if (eosm_af_debug) NotifyBox(3000, "AF task: result %d, zoom now %d", af_result, lv_dispsize);

    if (!recording)
    {
        if (af_result != 0)
            NotifyBox(2000, "AF failed - use arrows to focus");

        /* crop_rec snaps back to x5 by itself; without it, restore the zoom ourselves */
        if (!crop_rec_is_enabled() && lv_dispsize != old_zoom)
            set_lv_zoom(old_zoom);
    }

    af_busy = 0;
}

static int arrow_dir(unsigned int key)
{
    if (eosm_af_keys == 1)
    {
        if (key == MODULE_KEY_PRESS_LEFT)  return -1;
        if (key == MODULE_KEY_PRESS_RIGHT) return  1;
    }
    else if (eosm_af_keys == 2)
    {
        if (key == MODULE_KEY_PRESS_DOWN)  return -1;
        if (key == MODULE_KEY_PRESS_UP)    return  1;
    }
    return 0;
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
    };

    /* only the keys we care about, otherwise unpress events overwrite the message */
    if (eosm_af_debug && (key == MODULE_KEY_PRESS_HALFSHUTTER || arrow_dir(key)))
        NotifyBox(3000, "key %d z%d mf%d caf%d mov%d menu%d rec%d busy%d",
            key, s.lv_zoom, s.manual_focus, s.continuous_af, s.movie_mode, s.menu_shown, s.recording, af_busy);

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
                NotifyBox(1500, "Manual focus: use arrows");
                return 0;
            default:
                return 1;
        }
    }

    int dir = arrow_dir(key);
    if (dir && eosm_af_can_drive(&s))
    {
        /* don't fight Canon's AF for the lens motor */
        if (af_busy) return 0;

        lens_focus_enqueue_step(dir * eosm_af_steps);

        /* focus_pos is the position before this move; it must change between presses */
        if (eosm_af_debug)
            NotifyBox(3000, "key %d: focus %d, pos %d, job %d, mirror %d, z%d rec%d",
                key, dir * eosm_af_steps, lens_info.focus_pos, lens_info.job_state, mirror_down, s.lv_zoom, s.recording);
        else
            NotifyBox(1000, "Focus %s%d (pos %d)", dir > 0 ? "+" : "", dir * eosm_af_steps, lens_info.focus_pos);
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
                .max     = 2,
                .choices = CHOICES("OFF", "Left/Right", "Up/Down"),
                .help    = "Drive the lens with the arrows (also while recording).",
            },
            {
                .name    = "Steps per press",
                .priv    = &eosm_af_steps,
                .min     = 1,
                .max     = 20,
                .help    = "Lens steps per arrow press. One step may be too small to see.",
            },
            {
                .name    = "AF in crop (x1 switch)",
                .priv    = &eosm_af_x1,
                .max     = 1,
                .help    = "In x5 crop presets, half-shutter switches to x1, runs one-shot AF,",
                .help2   = "then crop_rec returns to x5. Before recording only.",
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
                .help    = "Show each key the module receives and its state (for bug reports).",
                .help2   = "key: 1=half-press, 12=up, 15=right, 16=left, 19=down.",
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
MODULE_PROPHANDLERS_END()

MODULE_CBRS_START()
    MODULE_CBR(CBR_KEYPRESS, eosm_af_keypress_cbr, 0)
MODULE_CBRS_END()

MODULE_CONFIGS_START()
    MODULE_CONFIG(eosm_af_enabled)
    MODULE_CONFIG(eosm_af_keys)
    MODULE_CONFIG(eosm_af_x1)
    MODULE_CONFIG(eosm_af_timeout)
    MODULE_CONFIG(eosm_af_steps)
    MODULE_CONFIG(eosm_af_debug)
MODULE_CONFIGS_END()
