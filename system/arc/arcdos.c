/*
 * ARC - Archive utility - ARCDOS
 * 
 * Version 1.44, created on 07/25/86 at 14:17:38
 * 
 * (C) COPYRIGHT 1985-87 by System Enhancement Associates.
 * You may copy and distribute this program freely,
 * under the terms of the General Public License.
 * 
 * By:  Thom Henderson
 * 
 * Description: This file contains certain DOS level routines that assist in
 * doing fancy things with an archive, primarily reading and setting the date
 * and time last modified.
 * 
 * These are, by nature, system dependant functions.  But they are also, by
 * nature, very expendable.
 * 
 * Language: Computer Innovations Optimizing C86
 */
#include <stdio.h>
#include "arc.h"

#if	__MSDOS__
#include "fileio2.h"		/* needed for filehand */
#endif

#if	UNIX
#include <sys/types.h>
#include <sys/stat.h>
#if	BSD
#include <sys/time.h>
#else	
#include <time.h>		/* Sys V. Bleah. */
#if	NEED_TIMEVAL
struct	timeval {
	long	tv_sec;
	long	tv_usec;
};
#endif
#endif	/* BSD vs SYSV */
#endif

#if	GEMDOS
#include <osbind.h>
#endif

#if	__CPM86__
#include <time.h>
#include <cpm.h>
#include "util.h"

static long
clocknow()			/* packed DOS date/time from the BDOS clock */
{
	return (long) time((time_t *) 0);
}

/*
 * Open an FCB for name so that util.lib can read or write its stamps.
 * Returns 0 on success.
 */
static int
openfcb(name, fcb)
	char           *name;
	char           *fcb;
{
	int             i;

	for (i = 0; i < 36; i++)
		fcb[i] = 0;
	if (fcbinit(name, fcb) < 0)
		return (-1);
	return ((bdos(15, (int) fcb) & 0xff) == 0xff ? -1 : 0);
}
#endif

#include <string.h>
#ifndef	__STDC__
char	*malloc();
#endif

/*
 * Length of a file in bytes, or more: CP/M-86 counts records, the others do not
 * tell.  Seeking to the end of the open stream would also tell, but emu2 then
 * reads nothing more from it.
 */
long
file_size(name)
	char           *name;
{
#if	__CPM86__
	char            fcb[40];	/* the count has 3 bytes, at 33 */

	setmem(fcb, sizeof(fcb), 0);
	fcbinit(name, fcb);
	bdos(35, (int) fcb);
	return *(long *) &fcb[33] * 128L;
#else
	return 0x7fffffffL;
#endif
}

VOID
getstamp(f, date, time)		/* get a file's date/time stamp */
#if	!_MTS && !__CPM86__
	FILE           *f;	/* file to get stamp from */
#else
	char           *f;	/* filename "" "" */
#endif
	unsigned short   *date, *time;	/* storage for the stamp */
{
#if	__CPM86__
	/* update stamp via util.lib; any failure falls back to the clock */
	char		fcb[36];
	struct sysdt	dt;
	long		now;

	if (!openfcb(f, fcb)) {
		int	ok = !getfdatetime(fcb, &dt, 1);

		bdos(16, (int) fcb);
		if (ok) {
			if (dt.year < 1980) {	/* DOS packed dates start in 1980 */
				dt.year = 1980;
				dt.mon = dt.day = 1;
				dt.hour = dt.min = dt.sec = 0;
			}
			*date = ((dt.year - 1980) << 9) | (dt.mon << 5) | dt.day;
			*time = (dt.hour << 11) | (dt.min << 5) | (dt.sec >> 1);
			return;
		}
	}
	now = clocknow();	/* time_t is already DOS packed */
	*date = (unsigned short) (now >> 16);
	*time = (unsigned short) (now & 0xffff);
#endif
#if	__MSDOS__
	struct {
		int             ax, bx, cx, dx, si, di, ds, es;
	}               reg;

	reg.ax = 0x5700;	/* get date/time */
	reg.bx = filehand(f);	/* file handle */
	if (sysint21(&reg, &reg) & 1)	/* DOS call */
		printf("Get timestamp fail (%d)\n", reg.ax);

	*date = reg.dx;		/* save date/time */
	*time = reg.cx;
#endif
#if	GEMDOS
	int	fd, ret[2];

	fd = fileno(f);
	Fdatime(ret, fd, 0);
	*date = ret[1];
	*time = ret[0];
#endif
#if	UNIX
	struct stat	buf;
	struct tm	*localtime(), *t;

	fstat(fileno(f), &buf);
	t=localtime(&(buf.st_mtime));
	*date = (unsigned short) (((t->tm_year - 80) << 9) +
				((t->tm_mon + 1) << 5) + t->tm_mday);
	*time = (unsigned short) ((t->tm_hour << 11) +
				(t->tm_min << 5) + t->tm_sec / 2);
#endif
#if	_MTS
	fortran         timein(),
#if	USEGFINFO
	                gfinfo();
#else
	                fileinfo();
#endif
	int             stclk[2];
	char            name[24];
	struct bigtime {
		int             greg;
		int             year;
		int             mon;
		int             day;
		int             hour;
		int             min;
		int             sec;
		int             usec;
		int             week;
		int             toff;
		int             tzn1;
		int             tzn2;
	}               tvec;
#if	USEGFINFO
	static int      gfflag = 0x0009, gfdummy[2] = {
						       0, 0
	};
	int             gfcinfo[18];
#else
	static int      cattype = 2;
#endif

	strcpy(name, f);
	strcat(name, " ");
#if	USEGFINFO
	gfcinfo[0] = 18;
	gfinfo(name, name, &gfflag, gfcinfo, gfdummy, gfdummy);
	timein("*IBM MICROSECONDS*", &gfcinfo[16], &tvec);
#else
	fileinfo(name, &cattype, "CILCCT  ", stclk);
	timein("*IBM MICROSECONDS*", stclk, &tvec);
#endif

	*date = (unsigned short) (((tvec.year - 1980) << 9) + ((tvec.mon) << 5) + tvec.day);
	*time = (unsigned short) ((tvec.hour << 11) + (tvec.min << 5) + tvec.sec / 2);
#endif
}

VOID
setstamp(f, date, time)		/* set a file's date/time stamp */
	char           *f;	/* filename to stamp */
	unsigned short    date, time;	/* desired date, time */
{
#if	__CPM86__
	static int	warned = 0;
	char		fcb[36];
	struct sysdt	dt;
	int		ok = 0;

	dt.year = 1980 + (date >> 9);
	dt.mon = (date >> 5) & 15;
	dt.day = date & 31;
	dt.hour = time >> 11;
	dt.min = (time >> 5) & 63;
	dt.sec = (time & 31) << 1;
	if (!openfcb(f, fcb)) {
		int	rc = setfdatetime(fcb, (struct sysdt *) 0, &dt);

		ok = rc >= 0 && rc < 4;
		bdos(16, (int) fcb);
	}
	if (!ok && warn && !warned) {	/* failure is accepted, say it once */
		warned = 1;
		printf("WARNING: cannot set file date/time on this system\n");
	}
#endif
#if	__MSDOS__
	FILE	*ff;
	struct {
		int             ax, bx, cx, dx, si, di, ds, es;
	}               reg;

	ff = fopen(f, "w+");	/* How else can I get a handle? */

	reg.ax = 0x5701;	/* set date/time */
	reg.bx = filehand(f);	/* file handle */
	reg.cx = time;		/* desired time */
	reg.dx = date;		/* desired date */
	if (sysint21(&reg, &reg) & 1)	/* DOS call */
		printf("Set timestamp fail (%d)\n", reg.ax);
	fclose(ff);
#endif
#if	GEMDOS
	int	fd, set[2];

	fd = Fopen(f, 0);
	set[0] = time;
	set[1] = date;
	Fdatime(set, fd, 1);
	Fclose(fd);
#endif
#if	UNIX
	struct tm	tm;
	struct timeval  tvp[2];
	int	utimes();
	long	tmclock();
	tm.tm_sec = (time & 31) * 2;
	tm.tm_min = (time >> 5) & 63;
	tm.tm_hour = (time >> 11);
	tm.tm_mday = date & 31;
	tm.tm_mon = ((date >> 5) & 15) - 1;
	tm.tm_year = (date >> 9) + 80;
	tvp[0].tv_sec = tmclock(&tm);
	tvp[1].tv_sec = tvp[0].tv_sec;
	tvp[0].tv_usec = tvp[1].tv_usec = 0;
	utimes(f, tvp);
#endif
}

#if	__MSDOS__
int
filehand(stream)		/* find handle on a file */
	struct bufstr  *stream;	/* file to grab onto */
{
	return stream->bufhand;	/* return DOS 2.0 file handle */
}
#endif

#if	UNIX
int
izadir(filename)		/* Is filename a directory? */
	char           *filename;
{
	struct stat     buf;

	if (stat(filename, &buf) != 0)
		return (0);	/* Ignore if stat fails since */
	else
		return (buf.st_mode & S_IFDIR);	/* bad files trapped later */
}
#endif
