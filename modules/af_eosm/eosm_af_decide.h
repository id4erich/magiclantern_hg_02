/* eosm_af decision logic; no ML headers, so it also builds on the host for test_decide.c */
#ifndef EOSM_AF_DECIDE_H
#define EOSM_AF_DECIDE_H

enum eosm_af_action { EOSM_AF_PASS, EOSM_AF_X1_THEN_AF, EOSM_AF_BLOCK_MANUAL };

struct eosm_af_state {
    int recording;       /* RECORDING */
    int lv_zoom;         /* lv_dispsize: 1, 5, 10 */
    int manual_focus;    /* is_manual_focus() */
    int continuous_af;   /* is_continuous_af() */
    int movie_mode;      /* is_movie_mode() */
    int menu_shown;      /* gui_menu_shown() */
    int x1_switch;       /* menu: AF in crop (x1 switch) */
    int rec_af;          /* menu: AF while recording */
};

enum eosm_af_action eosm_af_decide_halfshutter(const struct eosm_af_state * s);
int eosm_af_can_drive(const struct eosm_af_state * s);  /* 1 = arrows may drive the lens */

#endif
