#pragma lib "libacme.a"

typedef struct Event Event;
typedef struct Win Win;

enum
{
	EVENTSIZE = 256,
};

struct Event
{
	int	c1;
	int	c2;
	int	q0;
	int	q1;
	int	oq0;
	int	oq1;
	int	flag;
	int	nb;
	int	nr;
	char	text[EVENTSIZE*UTFmax+1];
	char	arg[EVENTSIZE*UTFmax+1];
	char	loc[EVENTSIZE*UTFmax+1];
};

struct Win
{
	int id;
	int ctl;
	int tag;
	int body;
	int addr;
	int event;
	int data;
	int xdata;
	Channel *c;	/* chan(Event*) */
	Win *next;
	Win *prev;

	/* events */
	int nbuf;
	char buf[1024];
	char *bufp;
	jmp_buf jmp;
	Event e2;
	Event e3;
	Event e4;
};

Win *newwin(void);
Win *openwin(int, int);

int eventfmt(Fmt*);
int pipewinto(Win*, char*, int, char*, ...);
int pipetowin(Win*, char*, int, char*, ...);
char *sysrun(char*, ...);
int winaddr(Win*, char*, ...);
int winctl(Win*, char*, ...);
int winclear(Win*);
int windel(Win*, int);
int winfd(Win*, char*, int);
char *winmread(Win*, char*);
int winname(Win*, char*, ...);
int winprint(Win*, char*, char*, ...);
int winread(Win*, char*, void*, int);
int winseek(Win*, char*, int, int);
int winreadaddr(Win*, uint*);
int winreadevent(Win*, Event*);
int winwrite(Win*, char*, void*, int);
int winwriteevent(Win*, Event*);
int winopenfd(Win*, char*, int);
void windeleteall(void);
void winfree(Win*);
void winclosefiles(Win*);
Channel *wineventchan(Win*);

void *erealloc(void*, uint);
void *emalloc(uint);
char *estrdup(char*);
char *evsmprint(char*, va_list);
