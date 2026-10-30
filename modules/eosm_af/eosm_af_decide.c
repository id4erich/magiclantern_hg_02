#include "eosm_af_decide.h"

/* ML can't drive the lens in MF or with continuous/servo AF; stay out of photo mode and menus */
int eosm_af_can_drive(const struct eosm_af_state * s)
{
    return !s->manual_focus && !s->continuous_af && s->movie_mode && !s->menu_shown;
}

enum eosm_af_action eosm_af_decide_halfshutter(const struct eosm_af_state * s)
{
    if (!eosm_af_can_drive(s) || s->lv_zoom <= 1)
        return EOSM_AF_PASS;

    /* zoomed (crop_rec presets run in x5): AF data is unreliable there */
    if (s->recording)
        return EOSM_AF_BLOCK_MANUAL;

    return s->x1_switch ? EOSM_AF_X1_THEN_AF : EOSM_AF_PASS;
}
