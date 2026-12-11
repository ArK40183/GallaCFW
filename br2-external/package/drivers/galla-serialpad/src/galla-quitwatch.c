/*
 * galla-quitwatch <pid>: ends <pid> (SIGTERM, then SIGKILL) when Menu + Select are held together on the
 * "galla-serialpad" gamepad, and returns on its own when <pid> is gone. galla-triforce starts it beside cage:
 * Dolphin has no RetroArch command FIFO, so this is how Menu + Select gets back to the launcher.
 */
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int has_key(int fd, int code)
{
	unsigned char bits[KEY_MAX / 8 + 1];
	memset(bits, 0, sizeof(bits));
	if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(bits)), bits) < 0) return 0;
	return bits[code / 8] & (1 << (code % 8));
}

/* The "galla-serialpad" device when it exists; otherwise the first gamepad that has both Menu (BTN_MODE) and Select
 * (BTN_SELECT), e.g. the gpio-keys-gamepad the Rotate reports while the serial pad bridge is not working. */
static int open_pad(void)
{
	char path[32], name[64];
	int fallback = -1;
	for (int i = 0; i < 64; i++) {
		snprintf(path, sizeof(path), "/dev/input/event%d", i);
		int fd = open(path, O_RDONLY | O_NONBLOCK);
		if (fd < 0) continue;
		memset(name, 0, sizeof(name));   /* the kernel does not NUL-terminate a truncated name, so keep the last byte 0 */
		if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) > 0 && !strcmp(name, "galla-serialpad")) {
			if (fallback >= 0) close(fallback);
			return fd;
		}
		if (fallback < 0 && has_key(fd, BTN_MODE) && has_key(fd, BTN_SELECT)) { fallback = fd; continue; }
		close(fd);
	}
	return fallback;
}

int main(int argc, char **argv)
{
	if (argc < 2) { fprintf(stderr, "usage: galla-quitwatch <pid>\n"); return 2; }
	pid_t pid = (pid_t)atoi(argv[1]);
	if (pid <= 1) return 2;
	int fd = open_pad(), menu = 0, sel = 0;
	if (fd < 0) fprintf(stderr, "galla-quitwatch: no gamepad with Menu+Select found yet, still looking\n");
	for (;;) {
		if (kill(pid, 0) < 0 && errno == ESRCH) return 0;
		if (fd < 0) { sleep(1); fd = open_pad(); continue; }
		struct pollfd p = { .fd = fd, .events = POLLIN };
		if (poll(&p, 1, 500) <= 0) continue;
		if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) {   /* pad unplugged: drop it and look again, don't spin */
			close(fd); fd = -1; menu = sel = 0;
			continue;
		}
		struct input_event ev;
		ssize_t n;
		while ((n = read(fd, &ev, sizeof(ev))) == (ssize_t)sizeof(ev)) {
			if (ev.type != EV_KEY || ev.value == 2) continue;
			if (ev.code == BTN_MODE) menu = ev.value;
			if (ev.code == BTN_SELECT) sel = ev.value;
			if (menu && sel) {
				fprintf(stderr, "galla-quitwatch: Menu+Select held, sending SIGTERM to %d\n", (int)pid);
				kill(pid, SIGTERM);
				for (int i = 0; i < 20 && !(kill(pid, 0) < 0 && errno == ESRCH); i++) usleep(100000);
				if (!(kill(pid, 0) < 0 && errno == ESRCH)) kill(pid, SIGKILL);
				return 0;
			}
		}
		if (n < 0 && errno != EAGAIN && errno != EINTR) {   /* ENODEV etc. */
			close(fd); fd = -1; menu = sel = 0;
		}
	}
}
