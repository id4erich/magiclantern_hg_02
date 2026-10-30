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
static CONFIG_INT("eosm_af.timeout", eosm_af_timeout, 15);   // 0.1 s units
static CONFIG_INT("eosm_af.debug",   eosm_af_debug, 0);      // show received keys and state on screen

static volatile int af_busy = 0;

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

    SW1(1, 0);

    int confirmed = 0;
    int recording = 0;
    for (int t = 0; t < eosm_af_timeout * 100; t += 20)
    {
        if (RECORDING) { recording = 1; break; }
        if (get_focus_confirmation()) { confirmed = 1; break; }
        msleep(20);
    }
    SW1(0, 0);
    if (eosm_af_debug) NotifyBox(3000, "AF task: confirmed %d, zoom now %d", confirmed, lv_dispsize);

    if (!recording)
    {
        if (!confirmed)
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

    if (eosm_af_debug && key)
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
        lens_focus_enqueue_step(dir);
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
                .help    = "Drive the lens one step per press (also while recording).",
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
                .help    = "How long to wait for focus confirmation in x1.",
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

MODULE_CBRS_START()
    MODULE_CBR(CBR_KEYPRESS, eosm_af_keypress_cbr, 0)
MODULE_CBRS_END()

MODULE_CONFIGS_START()
    MODULE_CONFIG(eosm_af_enabled)
    MODULE_CONFIG(eosm_af_keys)
    MODULE_CONFIG(eosm_af_x1)
    MODULE_CONFIG(eosm_af_timeout)
    MODULE_CONFIG(eosm_af_debug)
MODULE_CONFIGS_END()
