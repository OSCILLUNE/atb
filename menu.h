/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MILLER_MENU_H
#define MILLER_MENU_H
#define MENU_MAX 8
#define MENU_PATH_MAX 240
enum mode { STAY_STOCK, START_STOCK, STOP_STOCK };
struct row { char label[25], path[MENU_PATH_MAX+1]; enum mode mode; };
struct menu { int count, stock; struct row row[MENU_MAX]; };
int load_menu(const char *, struct menu *);
int resolve_row(const struct menu *, int, const char *);
int midi_event(int, int, int, const struct menu *, int *);
#endif
