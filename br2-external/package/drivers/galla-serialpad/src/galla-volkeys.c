/* galla-volkeys: side volume buttons -> ROMS:/galla/volume (10% steps) and, in a game, RetroArch's stdin commands. */
#include <fcntl.h>
#include <linux/input.h>
#include <math.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define VOL   "/mnt/ROMS/galla/volume"
#define FIFO  "/run/galla/ra.cmd"
#define LAUNCH "/run/galla/ra.vol"   /* volume the running game was started with */

static int read_pct(const char *path)
{
	int v = 100;
	FILE *f = fopen(path, "r");
	if (f) { if (fscanf(f, "%d", &v) != 1) v = 100; fclose(f); }
	return v < 0 || v > 100 ? 100 : v;
}

static void send_cmd(int fd, const char *c)
{
	if (write(fd, c, strlen(c)) < 0) perror("write");
	usleep(40000);   /* RetroArch merges commands that land in the same frame */
}

static void game_apply(int pct)
{
	static struct stat last;
	static double db;
	static int muted;
	struct stat st;
	int fd;

	if (stat(LAUNCH, &st) || (fd = open(FIFO, O_WRONLY | O_NONBLOCK)) < 0) return;   /* no game running */
	if (st.st_ino != last.st_ino || st.st_mtim.tv_sec != last.st_mtim.tv_sec || st.st_mtim.tv_nsec != last.st_mtim.tv_nsec) {
		int start = read_pct(LAUNCH);
		last = st;
		muted = start == 0;
		db = start ? 20 * log10(start / 100.0) : 0;
	}
	if (muted != (pct == 0)) { send_cmd(fd, "MUTE\n"); muted = !muted; }
	if (pct) {
		int n = (int)lround((20 * log10(pct / 100.0) - db) / 0.5);   /* one command = 0.5 dB */
		db += n * 0.5;
		for (; n > 0; n--) send_cmd(fd, "VOLUME_UP\n");
		for (; n < 0; n++) send_cmd(fd, "VOLUME_DOWN\n");
	}
	close(fd);
}

static void step(int dir)
{
	int v = read_pct(VOL) + dir * 10;
	FILE *f;
	v = v < 0 ? 0 : v > 100 ? 100 : v;
	if ((f = fopen(VOL, "w"))) { fprintf(f, "%d\n", v); fclose(f); }
	game_apply(v);
}

int main(void)
{
	struct pollfd p[32];
	int count = 0;

	for (int tries = 0; !count && tries < 20; tries++) {
		for (int n = 0; n < 32; n++) {
			char path[32];
			unsigned char keys[KEY_MAX / 8 + 1] = { 0 };
			snprintf(path, sizeof(path), "/dev/input/event%d", n);
			int fd = open(path, O_RDONLY);
			if (fd < 0) continue;
			ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys);
			if ((keys[KEY_VOLUMEUP / 8] & (1 << KEY_VOLUMEUP % 8)) || (keys[KEY_VOLUMEDOWN / 8] & (1 << KEY_VOLUMEDOWN % 8))) {
				fprintf(stderr, "volume keys on %s\n", path);
				p[count].fd = fd; p[count++].events = POLLIN;
			} else close(fd);
		}
		if (!count) sleep(1);
	}
	if (!count) { fprintf(stderr, "no input device has volume keys\n"); return 1; }

	int alive = count;
	while (alive > 0 && poll(p, count, -1) > 0)
		for (int i = 0; i < count; i++) {
			struct input_event e;
			if (p[i].revents & (POLLERR | POLLHUP | POLLNVAL)) { close(p[i].fd); p[i].fd = -1; alive--; continue; }
			if (!(p[i].revents & POLLIN) || read(p[i].fd, &e, sizeof(e)) != sizeof(e)) continue;
			if (e.type != EV_KEY || !e.value) continue;
			if (e.code == KEY_VOLUMEUP) step(1);
			if (e.code == KEY_VOLUMEDOWN) step(-1);
		}
	return alive > 0 ? 0 : 1;   /* every volume-key device vanished: exit so init can restart us */
}
