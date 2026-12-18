/* records what LiveView and the display do after power on, to find out why the screen sometimes stays black */
#ifndef BOOT_LOG_H
#define BOOT_LOG_H

void boot_log_start();          /* call from module init */
void boot_log_frame();          /* call for every LiveView frame */
void boot_log_key(int code);    /* raw button code */

#endif
