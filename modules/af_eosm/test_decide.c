/* host test for eosm_af_decide.c:
 * gcc -Wall -Werror -o /tmp/test_decide test_decide.c eosm_af_decide.c && /tmp/test_decide */
#include <assert.h>
#include <stdio.h>
#include "eosm_af_decide.h"

static const struct eosm_af_state base = {
    .recording = 0, .lv_zoom = 1, .manual_focus = 0, .continuous_af = 0,
    .movie_mode = 1, .menu_shown = 0, .x1_switch = 1,
};

static void check(struct eosm_af_state s, enum eosm_af_action action, int drive)
{
    assert(eosm_af_decide_halfshutter(&s) == action);
    assert(eosm_af_can_drive(&s) == drive);
}

int main(void)
{
    struct eosm_af_state s;

    /* before recording, x1 */
    check(base, EOSM_AF_PASS, 1);

    /* before recording, x5 / x10 */
    s = base; s.lv_zoom = 5;  check(s, EOSM_AF_X1_THEN_AF, 1);
    s = base; s.lv_zoom = 10; check(s, EOSM_AF_X1_THEN_AF, 1);

    /* before recording, x5, x1 switch disabled */
    s = base; s.lv_zoom = 5; s.x1_switch = 0; check(s, EOSM_AF_PASS, 1);

    /* recording, x1 / x5 */
    s = base; s.recording = 1;                check(s, EOSM_AF_PASS, 1);
    s = base; s.recording = 1; s.lv_zoom = 5; check(s, EOSM_AF_BLOCK_MANUAL, 1);

    s = base; s.recording = 1; s.lv_zoom = 5; s.rec_af = 1; check(s, EOSM_AF_PASS, 1);

    /* not usable: lens MF, servo AF, photo mode, menu open */
    s = base; s.lv_zoom = 5; s.manual_focus = 1;  check(s, EOSM_AF_PASS, 0);
    s = base; s.lv_zoom = 5; s.continuous_af = 1; check(s, EOSM_AF_PASS, 0);
    s = base; s.lv_zoom = 5; s.movie_mode = 0;    check(s, EOSM_AF_PASS, 0);
    s = base; s.lv_zoom = 5; s.menu_shown = 1;    check(s, EOSM_AF_PASS, 0);

    printf("ok\n");
    return 0;
}
