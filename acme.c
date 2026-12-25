#include <u.h>
#include <libc.h>
#include <thread.h>
#include "acme.h"

static char acmefs[] = "/mnt/acme";
static Win *windows;
static Win *last;

static int
wfid(Win *w, char *name)
{
	int *fd;

	if(strcmp(name, "ctl") == 0)
		fd = &w->ctl;
	else if(strcmp(name, "body") == 0)
		fd = &w->body;
	else if(strcmp(name, "addr") == 0)
		fd = &w->addr;
	else if(strcmp(name, "tag") == 0)
		fd = &w->tag;
	else if(strcmp(name, "event") == 0)
		fd = &w->event;
	else if(strcmp(name, "data") == 0)
		fd = &w->data;
	else if(strcmp(name, "xdata") == 0)
		fd = &w->xdata;
	else
		sysfatal("bad window file name %s", name);
	if(*fd < 0){
		*fd = winopenfd(w, name, ORDWR);
		if(*fd < 0)
			sysfatal("open %s/%d/%s: %r", acmefs, w->id, name);
	}
	return *fd;
}

Win*
newwin(void)
{
	char buf[100];
	int fd, n, id;

	snprint(buf, sizeof buf, "%s/new/ctl", acmefs);
	fd = open(buf, ORDWR);
	if(fd < 0)
		sysfatal("open %s: %r", buf);
	n = read(fd, buf, sizeof buf-1);
	if(n <= 0)
		sysfatal("read %s: %r", acmefs);
	buf[n] = 0;
	id = atoi(buf);
	if(id == 0)
		sysfatal("read %s/new/ctl: malformed message: %s", acmefs, buf);

	return openwin(id, fd);
}

Win*
openwin(int id, int ctl)
{
	Win *w;

	w = emalloc(sizeof *w);
	w->id = id;
	w->ctl = ctl;
	w->tag = w->body = w->addr = -1;
	w->event = w->data = w->xdata = -1;
	if(ctl < 0)
		wfid(w, "ctl");
	w->prev = last;
	if(last != nil)
		last->next = w;
	else
		windows = w;
	last = w;
	return w;
}

void
winclosefiles(Win *w)
{
	if(w->ctl >= 0){
		close(w->ctl);
		w->ctl = -1;
	}
	if(w->body >= 0){
		close(w->body);
		w->body = -1;
	}
	if(w->addr >= 0){
		close(w->addr);
		w->addr = -1;
	}
	if(w->tag >= 0){
		close(w->tag);
		w->tag = -1;
	}
	if(w->event >= 0){
		close(w->event);
		w->event = -1;
	}
	if(w->data >= 0){
		close(w->data);
		w->data = -1;
	}
	if(w->xdata >= 0){
		close(w->xdata);
		w->xdata = -1;
	}
}

void
winfree(Win *w)
{
	winclosefiles(w);
	if(w->c != nil){
		chanfree(w->c);
		w->c = nil;
	}
	if(w->next != nil)
		w->next->prev = w->prev;
	else
		last = w->prev;
	if(w->prev != nil)
		w->prev->next = w->next;
	else
		windows = w->next;
	free(w);
}

void
windeleteall(void)
{
	Win *w;

	for(w=windows; w != nil; w=w->next)
		winctl(w, "delete");
}

int
winopenfd(Win *w, char *name, int mode)
{
	char buf[128];

	snprint(buf, sizeof buf, "%s/%d/%s", acmefs, w->id, name);
	return open(buf, mode);
}

int
winfd(Win *w, char *name, int mode)
{
	return winopenfd(w, name, mode);
}

int
winctl(Win *w, char *fmt, ...)
{
	char *s;
	va_list arg;
	int n;

	va_start(arg, fmt);
	s = evsmprint(fmt, arg);
	va_end(arg);

	n = strlen(s);
	if(n == 0 || s[n-1] != '\n')
		s[n++] = '\n';
	n = pwrite(wfid(w, "ctl"), s, n, 0);
	free(s);
	return n;
}

int
winname(Win *w, char *fmt, ...)
{
	char *s;
	va_list arg;
	int n;

	va_start(arg, fmt);
	s = evsmprint(fmt, arg);
	va_end(arg);

	n = winctl(w, "name %s\n", s);
	free(s);
	return n;
}

int
winprint(Win *w, char *name, char *fmt, ...)
{
	char *s;
	va_list arg;
	int n;

	va_start(arg, fmt);
	s = evsmprint(fmt, arg);
	va_end(arg);

	n = write(wfid(w, name), s, strlen(s));
	free(s);
	return n;
}

int
winaddr(Win *w, char *fmt, ...)
{
	char *s;
	va_list arg;
	int n;

	va_start(arg, fmt);
	s = evsmprint(fmt, arg);
	va_end(arg);

	n = pwrite(wfid(w, "addr"), s, strlen(s), 0);
	free(s);
	return n;
}

int
winclear(Win *w)
{
	if(winaddr(w, "0,$") < 0)
		return -1;
	return winwrite(w, "data", "", 0);
}

int
winreadaddr(Win *w, uint *q1)
{
	char buf[40], *p;
	uint q0;
	int n;

	n = pread(wfid(w, "addr"), buf, sizeof buf-1, 0);
	if(n <= 0)
		return -1;
	buf[n] = 0;
	q0 = strtoul(buf, &p, 10);
	if(q1 != nil)
		*q1 = strtoul(p, nil, 10);
	return q0;
}

int
winread(Win *w, char *file, void *a, int n)
{
	return read(wfid(w, file), a, n);
}

int
winwrite(Win *w, char *file, void *a, int n)
{
	return write(wfid(w, file), a, n);
}

char*
winmread(Win *w, char *file)
{
	char *buf;
	int fd, n, tot, m;

	fd = wfid(w, file);
	if(seek(fd, 0, 0) < 0)
		return nil;
	m = 128;
	buf = emalloc(m+1);
	tot = 0;
	while((n = read(fd, buf+tot, m-tot)) > 0){
		tot += n;
		if(m-tot < UTFmax){
			m += 128;
			buf = erealloc(buf, m+1);
		}
	}
	if(n < 0){
		free(buf);
		return nil;
	}
	buf[tot] = 0;
	return buf;
}

int
winseek(Win *w, char *file, int n, int off)
{
	return seek(wfid(w, file), n, off);
}

int
winwriteevent(Win *w, Event *e)
{
	char buf[100];

	snprint(buf, sizeof buf, "%c%c%d %d \n", e->c1, e->c2, e->q0, e->q1);
	return write(wfid(w, "event"), buf, strlen(buf));
}

int
windel(Win *w, int sure)
{
	return winctl(w, sure ? "delete" : "del");
}

static void
error(Win *w, char *msg)
{
	if(msg == nil)
		longjmp(w->jmp, 1);
	fprint(2, "%s: win%d: %s\n", argv0, w->id, msg);
	longjmp(w->jmp, 2);
}

static int
getec(Win *w, int efd)
{
	if(w->nbuf <= 0){
		w->nbuf = read(efd, w->buf, sizeof w->buf);
		if(w->nbuf <= 0)
			error(w, nil);
		w->bufp = w->buf;
	}
	--w->nbuf;
	return (uchar)*w->bufp++;
}

static int
geten(Win *w, int efd)
{
	int n, c;

	n = 0;
	while('0' <= (c=getec(w, efd)) && c <= '9')
		n = n*10+(c-'0');
	if(c != ' ')
		error(w, "event number syntax");
	return n;
}

static int
geter(Win *w, int efd, char *buf, int *nb)
{
	Rune r;
	int n;

	r = getec(w, efd);
	buf[0] = r;
	n = 1;
	if(r < Runeself)
		goto Return;
	while(!fullrune(buf, n))
		buf[n++] = getec(w, efd);
	chartorune(&r, buf);
    Return:
	*nb = n;
	return r;
}

static void
gete(Win *w, int efd, Event *e)
{
	int i, nb;

	e->c1 = getec(w, efd);
	e->c2 = getec(w, efd);
	e->q0 = geten(w, efd);
	e->q1 = geten(w, efd);
	e->flag = geten(w, efd);
	e->nr = geten(w, efd);
	if(e->nr > EVENTSIZE)
		error(w, "event string too long");
	e->nb = 0;
	for(i=0; i<e->nr; i++){
		/* e->r[i] = */ geter(w, efd, e->text+e->nb, &nb);
		e->nb += nb;
	}
/* 	e->r[e->nr] = 0; */
	e->text[e->nb] = 0;
	if(getec(w, efd) != '\n')
		error(w, "event syntax 2");
}

int
winreadevent(Win *w, Event *e)
{
	int efd, r;

	if((r = setjmp(w->jmp)) != 0){
		if(r == 1)
			return 0;
		return -1;
	}
	efd = wfid(w, "event");
	gete(w, efd, e);
	e->oq0 = e->q0;
	e->oq1 = e->q1;

	/* expansion */
	if(e->flag&2){
		gete(w, efd, &w->e2);
		if(e->q0 == e->q1){
			w->e2.oq0 = e->q0;
			w->e2.oq1 = e->q1;
			w->e2.flag = e->flag;
			*e = w->e2;
		}
	}

	/* chorded argument */
	if(e->flag&8){
		gete(w, efd, &w->e3);	/* arg */
		gete(w, efd, &w->e4);	/* location */
		strcpy(e->arg, w->e3.text);
		strcpy(e->loc, w->e4.text);
	}

	return 1;
}

int
eventfmt(struct Fmt *fmt)
{
	Event *e;

	e = va_arg(fmt->args, Event*);
	return fmtprint(fmt, "%c%c %d %d %d %d %q", e->c1, e->c2, e->q0, e->q1, e->flag, e->nr, e->text);
}

void*
emalloc(uint n)
{
	void *v;

	v = mallocz(n, 1);
	if(v == nil)
		sysfatal("out of memory");
	return v;
}

void*
erealloc(void *v, uint n)
{
	v = realloc(v, n);
	if(v == nil)
		sysfatal("out of memory");
	return v;
}

char*
estrdup(char *s)
{
	s = strdup(s);
	if(s == nil)
		sysfatal("out of memory");
	return s;
}

char*
evsmprint(char *s, va_list v)
{
	s = vsmprint(s, v);
	if(s == nil)
		sysfatal("out of memory");
	return s;
}

/*
int
pipewinto(Win *w, char *name, int errto, char *cmd, ...)
{
	va_list arg;
	char *p;
	int fd[3], pid;

	va_start(arg, cmd);
	p = evsmprint(cmd, arg);
	va_end(arg);
	fd[0] = winfd(w, name, OREAD);
	fd[1] = dup(errto, -1);
	fd[2] = dup(errto, -1);
	pid = threadspawnl(fd, "rc", "rc", "-c", p, 0);
	free(p);
	return pid;
}

int
pipetowin(Win *w, char *name, int errto, char *cmd, ...)
{
	va_list arg;
	char *p;
	int fd[3], pid;

	va_start(arg, cmd);
	p = evsmprint(cmd, arg);
	va_end(arg);
	fd[0] = open("/dev/null", OREAD);
	fd[1] = winfd(w, name, OWRITE);
	if(errto == 0)
		fd[2] = dup(fd[1], -1);
	else
		fd[2] = dup(errto, -1);
	pid = threadspawnl(fd, "rc", "rc", "-c", p, 0);
	free(p);
	return pid;
}

char*
sysrun(char *fmt, ...)
{
	static char buf[1025];
	char *cmd;
	va_list arg;
	int n, fd[3], p[2], tot;

#undef pipe
	if(pipe(p) < 0)
		sysfatal("pipe: %r");
	fd[0] = open("/dev/null", OREAD);
	fd[1] = p[1];
	fd[2] = dup(p[1], -1);

	va_start(arg, fmt);
	cmd = evsmprint(fmt, arg);
	va_end(arg);
	threadspawnl(fd, "rc", "rc", "-Ic", cmd, 0);

	tot = 0;
	while((n = read(p[0], buf+tot, sizeof buf-tot)) > 0)
		tot += n;
	close(p[0]);
	if(n < 0)
		return nil;
	free(cmd);
	if(tot == sizeof buf)
		tot--;
	buf[tot] = 0;
	while(tot > 0 && isspace(buf[tot-1]))
		tot--;
	buf[tot] = 0;
	if(tot == 0){
		werrstr("no output");
		return nil;
	}
	return buf;
}
*/

static void
eventreader(void *v)
{
	Event e[2];
	Win *w;
	int i;

	w = v;
	i = 0;
	for(;;){
		if(winreadevent(w, &e[i]) <= 0)
			break;
		sendp(w->c, &e[i]);
		i = 1-i;	/* toggle */
	}
	sendp(w->c, nil);
	threadexits(nil);
}

Channel*
wineventchan(Win *w)
{
	if(w->c == nil){
		w->c = chancreate(sizeof(Event*), 0);
		if(w->c == nil)
			sysfatal("chancreate: %r");
		/* A blocking read would stop every thread in this proc. */
		if(proccreate(eventreader, w, 32*1024) < 0)
			sysfatal("proccreate: %r");
	}
	return w->c;
}
