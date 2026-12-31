/*
 * This source herein may be modified and/or distributed by anybody who
 * so desires, with the following restrictions:
 *    1.)  No portion of this notice shall be removed.
 *    2.)  Credit shall not be taken for the creation of this source.
 *    3.)  This code is not to be traded, sold, or used for personal
 *         gain or profit.
 */
#include <string.h>
#include "rogue.h"

/* Overlay statics need an initializer: see tools/test-overlays.py. */
static unsigned int file_offset = 0;

static void
r_read(fd, buf, n)
        int fd;
        char *buf;
        int n;
{
	file_offset += n;
	if (read(fd, buf, n) != n) {
		clean_up("read() failed, don't know why");
	}
}

static void
read_dungeon(fd)
	int fd;
{
	int i, j;
	char buf[DCOLS];

	for (i = 0; i < DROWS; i++) {
		r_read(fd, (char *)dungeon[i], sizeof(dungeon[i]));
		r_read(fd, buf, DCOLS);
		for (j = 0; j < DCOLS; j++) {
			mvaddch(i, j, buf[j]);
		}
	}
}

static void
read_string(s, fd, capacity)
        char *s;
        int fd, capacity;
{
	short n;

	r_read(fd, (char *) &n, sizeof(short));
	if (n < 1 || n > capacity) clean_up("invalid saved string length");
	r_read(fd, s, n);
	xxxx(s, n);
	if (s[n-1] || strlen(s) != n-1) clean_up("invalid saved string");
}

static void
read_id(id_table, fd, n)
	struct id id_table[];
	int fd, n;
{
	int i;

	for (i = 0; i < n; i++) {
		r_read(fd, (char *)&id_table[i].value, sizeof(short));
		r_read(fd, (char *)&id_table[i].id_status, sizeof(unsigned short));
		read_string(id_table[i].title, fd, sizeof(id_table[i].title));
	}
}

static void
read_pack(pack, fd, is_rogue)
        object *pack;
        int fd;
        boolean is_rogue;
{
	object read_obj, *new_obj;
	int pack_is_monsters = pack == &level_monsters;

	for (;;) {
		r_read(fd, (char *) &read_obj, sizeof(object));
		if (read_obj.ichar == 0) {
			pack->next_object = (object *) 0;
			break;
		}
		new_obj = alloc_object();
		*new_obj = read_obj;
		new_obj->next_object = (object *)0;
		if (pack_is_monsters) {
			if (read_obj.m_char < 'A' || read_obj.m_char > 'Z')
				clean_up("invalid saved monster");
			new_obj->damage = mon_tab[read_obj.m_char-'A'].damage;
		} else if (read_obj.what_is == WEAPON) {
			if (read_obj.which_kind >= WEAPONS)
				clean_up("invalid saved weapon");
			new_obj->damage = weapon_dice[read_obj.which_kind];
			if (read_obj.which_kind == BOW && read_obj.damage == (char *)1)
				new_obj->damage = weapon_dice[ARROW];
		} else {
			new_obj->damage = weapon_dice[DART];
		}
		if (is_rogue) {
			if (new_obj->in_use_flags & BEING_WORN) {
					do_wear(new_obj);
			} else if (new_obj->in_use_flags & BEING_WIELDED) {
					do_wield(new_obj);
			} else if (new_obj->in_use_flags & (ON_EITHER_HAND)) {
				do_put_on(new_obj,
					((new_obj->in_use_flags & ON_LEFT_HAND) ? 1 : 0));
			}
		}
		pack->next_object = new_obj;
		pack = new_obj;
	}
}

static boolean
has_been_touched(saved_time, mod_time)
        struct rogue_time *saved_time, *mod_time;
{
	if (saved_time->year < mod_time->year) {
		return(1);
	} else if (saved_time->year > mod_time->year) {
		return(0);
	}
	if (saved_time->month < mod_time->month) {
		return(1);
	} else if (saved_time->month > mod_time->month) {
		return(0);
	}
	if (saved_time->day < mod_time->day) {
		return(1);
	} else if (saved_time->day > mod_time->day) {
		return(0);
	}
	if (saved_time->hour < mod_time->hour) {
		return(1);
	} else if (saved_time->hour > mod_time->hour) {
		return(0);
	}
	if (saved_time->minute < mod_time->minute) {
		return(1);
	} else if (saved_time->minute > mod_time->minute) {
		return(0);
	}
	if (saved_time->second < mod_time->second) {
		return(1);
	}
	return(0);
}

static void
real_restore(fname)
        char *fname;
{
	int fd;
	struct rogue_time saved_time, mod_time;
	char tail[128];
	int i, n, padding;
	char tbuf[40];
	int new_file_id, saved_file_id;

	file_offset = 0;
	new_file_id = md_get_file_id(fname);
	if (new_file_id == -1) {
		clean_up("no save file");
        }
        fd = open(fname, 0);
        if (fd < 0) {
		clean_up("cannot open file");
        }
	if (md_link_count(fname) > 1) {
		clean_up("file has link");
	}
	(void) xxx(1);
	r_read(fd, (char *) &detect_monster, sizeof(detect_monster));
	r_read(fd, (char *) &cur_level, sizeof(cur_level));
	r_read(fd, (char *) &max_level, sizeof(max_level));
	read_string(hunger_str, fd, sizeof(hunger_str));

	(void) strcpy(tbuf, login_name);
	read_string(login_name, fd, MAX_OPT_LEN);
	if (strcmp(tbuf, login_name)) {
		clean_up("you're not the original player");
	}

	r_read(fd, (char *) &party_room, sizeof(party_room));
	read_pack(&level_monsters, fd, 0);
	read_pack(&level_objects, fd, 0);
	r_read(fd, (char *) &saved_file_id, sizeof(saved_file_id));
	if (new_file_id != saved_file_id) {
		clean_up("sorry, saved game is not in the same file");
	}
	read_dungeon(fd);
	r_read(fd, (char *) &foods, sizeof(foods));
	r_read(fd, (char *) &rogue, sizeof(fighter));
	rogue.weapon = rogue.armor = rogue.left_ring = rogue.right_ring = (object *)0;
	read_pack(&rogue.pack, fd, 1);
	read_id(id_potions, fd, POTIONS);
	read_id(id_scrolls, fd, SCROLS);
	read_id(id_wands, fd, WANDS);
	read_id(id_rings, fd, RINGS);
	r_read(fd, (char *) traps, (MAX_TRAPS * sizeof(trap)));
	r_read(fd, is_wood, WANDS);
	{
		char unused[WANDS];
		r_read(fd, unused, WANDS);
	}
	r_read(fd, (char *) &cur_room, sizeof(cur_room));
	r_read(fd, (char *)rooms, MAXROOMS * sizeof(room));
	r_read(fd, (char *) &being_held, sizeof(being_held));
	r_read(fd, (char *) &bear_trap, sizeof(bear_trap));
	r_read(fd, (char *) &halluc, sizeof(halluc));
	r_read(fd, (char *) &blind, sizeof(blind));
	r_read(fd, (char *) &confused, sizeof(confused));
	r_read(fd, (char *) &levitate, sizeof(levitate));
	r_read(fd, (char *) &haste_self, sizeof(haste_self));
	r_read(fd, (char *) &see_invisible, sizeof(see_invisible));
	r_read(fd, (char *) &detect_monster, sizeof(detect_monster));
	r_read(fd, (char *) &score_only, sizeof(score_only));
	r_read(fd, (char *) &m_moves, sizeof(m_moves));
	r_read(fd, (char *) &saved_time, sizeof(saved_time));

	/* Aztec pads the last CP/M disk record with control-Z. Exact-byte
	 * files can end immediately. Reject extra records and other bytes. */
	padding = (128 - (file_offset & 127)) & 127;
	n = read(fd, tail, sizeof(tail));
	if (n < 0 || (n && n != padding)) clean_up("bad save file ending");
	for (i = 0; i < n; i++) {
		if (tail[i] == 0x1a) continue;
		clear();
		clean_up("extra characters in file");
	}

	md_gfmt(fname, &mod_time);	/* get file modification time */

	if (has_been_touched(&saved_time, &mod_time)) {
		clear();
		clean_up("sorry, file has been touched");
	}
	close(fd);
	if (!md_df(fname)) {
		clean_up("cannot delete file");
	}
	msg_cleared = 0;
	ring_stats(0);
}

int
ovmain(op, fname)
	int op;
	char *fname;
{
	real_restore(fname);
	return 0;
}
