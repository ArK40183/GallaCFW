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

static int open_pad(void)
{
	char path[32], name[64];
	for (int i = 0; i < 64; i++) {
		snprintf(path, sizeof(path), "/dev/input/event%d", i);
		int fd = open(path, O_RDONLY | O_NONBLOCK);
		if (fd < 0) continue;
		if (ioctl(fd, EVIOCGNAME(sizeof(name)), name) > 0 && !strcmp(name, "galla-serialpad")) return fd;
		close(fd);
	}
	return -1;
}

int main(int argc, char **argv)
{
	if (argc < 2) { fprintf(stderr, "usage: galla-quitwatch <pid>\n"); return 2; }
	pid_t pid = (pid_t)atoi(argv[1]);
	if (pid <= 1) return 2;
	int fd = open_pad(), menu = 0, sel = 0;
	if (fd < 0) { fprintf(stderr, "galla-quitwatch: no galla-serialpad device, Menu+Select will not quit\n"); }
	for (;;) {
		if (kill(pid, 0) < 0 && errno == ESRCH) return 0;
		if (fd < 0) { sleep(1); continue; }
		struct pollfd p = { .fd = fd, .events = POLLIN };
		if (poll(&p, 1, 500) <= 0) continue;
		struct input_event ev;
		while (read(fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
			if (ev.type != EV_KEY || ev.value == 2) continue;
			if (ev.code == BTN_MODE) menu = ev.value;
			if (ev.code == BTN_SELECT) sel = ev.value;
			if (menu && sel) {
				kill(pid, SIGTERM);
				for (int i = 0; i < 20 && !(kill(pid, 0) < 0 && errno == ESRCH); i++) usleep(100000);
				kill(pid, SIGKILL);
				return 0;
			}
		}
	}
}
