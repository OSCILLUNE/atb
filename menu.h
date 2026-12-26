/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MILLER_MENU_H
#define MILLER_MENU_H
#define MENU_MAX 32
#define ATB_FIXED_ROWS 5
#define ATB_AUTO_ROWS 8
#define MENU_PATH_MAX 240
enum mode { STAY_STOCK, START_STOCK, STOP_STOCK };
struct row { char label[25], path[MENU_PATH_MAX+1]; enum mode mode; };
struct menu { int count, stock; struct row row[MENU_MAX]; };
int atb_safe_label(const char*);
int atb_safe_path(const char*);
int load_menu(const char *, struct menu *);
int load_menu_at(int,const char*,struct menu*);
int atb_target_available(const struct menu *,int,const char *);
int resolve_row(const struct menu *, int, const char *);
int midi_event(int, int, int, const struct menu *, int *);
int atb_page_rows(int fixed);
int atb_page_count(const struct menu *,int fixed);
int atb_page_start(const struct menu*,int fixed,int page);
int atb_page_size(const struct menu*,int fixed,int page);
int atb_page_for_cursor(const struct menu*,int fixed,int cursor);
int atb_page_event(int,int,int,const struct menu *,int *cursor,int fixed);
int atb_nested(const struct row *r);
#endif
