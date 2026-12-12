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

#include <fcntl.h>
#include <ctype.h>

static void
r_write(fd, buf, n)
        int fd;
        char *buf;
        int n;
{
	if (!write_failed) {
		if (write(fd, buf, n) != n) {
			message("write() failed, don't know why", 0);
			sound_bell();
			write_failed = 1;
		}
	}
}

static void
write_string(s, fd)
        char *s;
        int fd;
{
	short n, count;
	char encoded[40];

	n = strlen(s) + 1;
	r_write(fd, (char *) &n, sizeof(short));
	while (n && !write_failed) {
		count = n > (short) sizeof(encoded) ? sizeof(encoded) : n;
		memcpy(encoded, s, count);
		xxxx(encoded, count);
		r_write(fd, encoded, count);
		s += count;
		n -= count;
	}
}

static void
write_pack(pack, fd)
        object *pack;
        int fd;
{
	object t;

	while ((pack = pack->next_object)) {
		t = *pack;
		/* Disk objects carry no usable addresses. Tag the starting bow,
		 * whose damage differs from a bow found in the dungeon. */
		t.damage = (char *)(pack->what_is == WEAPON &&
			pack->which_kind == BOW && pack->damage == weapon_dice[ARROW]);
		t.next_object = (object *)0;
		r_write(fd, (char *) &t, sizeof(t));
	}
	memset(&t, 0, sizeof(t));
	r_write(fd, (char *) &t, sizeof(object));
}

static void
write_dungeon(fd)
	int fd;
{
	int i, j;
	char buf[DCOLS];

	for (i = 0; i < DROWS; i++) {
		r_write(fd, (char *)dungeon[i], sizeof(dungeon[i]));
		for (j = 0; j < DCOLS; j++) {
			buf[j] = mvinch(i, j);
		}
		r_write(fd, buf, DCOLS);
	}
}

static void
write_id(id_table, fd, n)
	struct id id_table[];
	int fd, n;
{
	int i;

	for (i = 0; i < n; i++) {
		r_write(fd, (char *)&id_table[i].value, sizeof(short));
		r_write(fd, (char *)&id_table[i].id_status, sizeof(unsigned short));
		write_string(id_table[i].title, fd);
	}
}

static void
real_save_into_file(sfile)
        char *sfile;
{
	int fd;
	int file_id;
	char temporary[64], backup[64];
	char *dot, *base;
	struct rogue_time rt_buf;
	int exists;

	/* Use the destination's basename and drive. Reserve the scratch file
	 * exclusively, and never replace a backup left by an interrupted save. */
	if (strlen(sfile) >= sizeof(temporary)-4 || (strchr(sfile, '*') || strchr(sfile, '?'))) {
		message("invalid save file name", 0);
		return;
	}
	strcpy(temporary, sfile);
	base = strchr(temporary, ':');
	base = base ? base+1 : temporary;
	dot = strchr(base, '.');
	if (!dot) dot = base + strlen(base);
	if (dot == base || dot-base > 8 || strlen(dot) > 4) {
		message("use an 8.3 save file name", 0);
		return;
	}
	strcpy(backup, temporary);
	/* Both scratch names must also work when the requested save itself
	 * has a .BAK or .$$$ extension. */
	if (strlen(dot) == 4 && tolower(dot[1]) == 'b' &&
		tolower(dot[2]) == 'a' && tolower(dot[3]) == 'k') {
		strcpy(backup + (dot-temporary), ".bk1");
	} else {
		strcpy(backup + (dot-temporary), ".bak");
	}
	strcpy(dot, !strcmp(dot, ".$$$") ? ".$01" : ".$$$");
	fd = open(temporary, O_WRONLY | O_CREAT | O_EXCL, 0666);
	if (fd < 0) {
		message("cannot create temporary save", 0);
		return;
	}
	file_id = md_get_file_id(temporary);
	if (file_id == -1) {
		close(fd);
		unlink(temporary);
		message("cannot access temporary save", 0);
		return;
	}
	md_ignore_signals();
	write_failed = 0;
	(void) xxx(1);
	r_write(fd, (char *) &detect_monster, sizeof(detect_monster));
	r_write(fd, (char *) &cur_level, sizeof(cur_level));
	r_write(fd, (char *) &max_level, sizeof(max_level));
	write_string(hunger_str, fd);
	write_string(login_name, fd);
	r_write(fd, (char *) &party_room, sizeof(party_room));
	write_pack(&level_monsters, fd);
	write_pack(&level_objects, fd);
	r_write(fd, (char *) &file_id, sizeof(file_id));
	write_dungeon(fd);
	r_write(fd, (char *) &foods, sizeof(foods));
	r_write(fd, (char *) &rogue, sizeof(fighter));
	write_pack(&rogue.pack, fd);
	write_id(id_potions, fd, POTIONS);
	write_id(id_scrolls, fd, SCROLS);
	write_id(id_wands, fd, WANDS);
	write_id(id_rings, fd, RINGS);
	r_write(fd, (char *) traps, (MAX_TRAPS * sizeof(trap)));
	r_write(fd, is_wood, WANDS);
	/* Older files reserved one 16-bit boolean per byte of this table. */
	{
		char unused[WANDS];
		memset(unused, 0, WANDS);
		r_write(fd, unused, WANDS);
	}
	r_write(fd, (char *) &cur_room, sizeof(cur_room));
	r_write(fd, (char *)rooms, MAXROOMS * sizeof(room));
	r_write(fd, (char *) &being_held, sizeof(being_held));
	r_write(fd, (char *) &bear_trap, sizeof(bear_trap));
	r_write(fd, (char *) &halluc, sizeof(halluc));
	r_write(fd, (char *) &blind, sizeof(blind));
	r_write(fd, (char *) &confused, sizeof(confused));
	r_write(fd, (char *) &levitate, sizeof(levitate));
	r_write(fd, (char *) &haste_self, sizeof(haste_self));
	r_write(fd, (char *) &see_invisible, sizeof(see_invisible));
	r_write(fd, (char *) &detect_monster, sizeof(detect_monster));
	r_write(fd, (char *) &score_only, sizeof(score_only));
	r_write(fd, (char *) &m_moves, sizeof(m_moves));
	md_gct(&rt_buf);
	rt_buf.second += 10;		/* allow for some processing time */
	r_write(fd, (char *) &rt_buf, sizeof(rt_buf));
	if (close(fd) < 0 && !write_failed) {
		message("could not finish saving game", 0);
		write_failed = 1;
	}

	if (write_failed) {
		unlink(temporary);
		return;
	}
	exists = md_get_file_id(sfile) != -1;
	if (exists && (md_get_file_id(backup) != -1 || save_rename(sfile, backup))) {
		unlink(temporary);
		message("cannot back up existing save", 0);
		return;
	}
	if (save_rename(temporary, sfile)) {
		if (exists && save_rename(backup, sfile)) {
			message("previous save retained in .BAK", 0);
		} else {
			message("cannot install new save", 0);
		}
		unlink(temporary);
		return;
	}
	if (exists) unlink(backup);
	clean_up("");
}

static void
real_save_game()
{
	char fname[64];

	if (!get_input_line("file name?", save_file, fname, "game not saved",
			0, 1)) {
		return;
	}
	check_message();
	message(fname, 0);
	real_save_into_file(fname);
}

int
ovmain(op, arg)
        int op;
        void *arg;
{
	switch (op) {
	case 1:
		real_save_game();
		break;
	case 2:
		real_save_into_file((char *) arg);
		break;
	}
	return 0;
}
