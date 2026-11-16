/*
 * galla-display: initialise the Galla splash on the panel, then keep the
 * RG Rotate hardware watchdogs (AP wd0 + sc2730 wd1) fed forever.
 */
#include <fcntl.h>
#include <linux/fb.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define FILL 0xff

static void quiet_console(void)
{
	int fd;

	/* no kernel messages on the panel */
	fd = open("/proc/sys/kernel/printk", O_WRONLY);
	if (fd >= 0) { (void)!write(fd, "0 0 0 0\n", 8); close(fd); }

	/* detach fbcon so it cannot draw a cursor/text over the display */
	for (int i = 0; i < 4; i++) {
		char p[64];
		snprintf(p, sizeof(p), "/sys/class/vtconsole/vtcon%d/bind", i);
		fd = open(p, O_WRONLY);
		if (fd >= 0) { (void)!write(fd, "0\n", 2); close(fd); }
	}
}

static int paint(void)
{
	struct fb_fix_screeninfo fix;
	struct fb_var_screeninfo var;
	void *map;
	int fd = -1;

	for (int i = 0; i < 100 && fd < 0; i++) {	/* wait up to ~20s for DRM */
		fd = open("/dev/fb0", O_RDWR);
		if (fd < 0)
			usleep(200000);
	}
	if (fd < 0) {
		perror("galla-display: /dev/fb0");
		return -1;
	}
	if (ioctl(fd, FBIOGET_FSCREENINFO, &fix) || ioctl(fd, FBIOGET_VSCREENINFO, &var)) {
		perror("galla-display: FBIOGET");
		return -1;
	}
	map = mmap(NULL, fix.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (map == MAP_FAILED) {
		unsigned char row[8192];
		memset(row, FILL, sizeof(row));
		lseek(fd, 0, SEEK_SET);
		for (unsigned long n = 0; n < fix.smem_len; n += sizeof(row))
			if (write(fd, row, sizeof(row)) < 0)
				break;
	} else {
		memset(map, FILL, fix.smem_len);
	}
	var.yoffset = 0;
	ioctl(fd, FBIOPAN_DISPLAY, &var);
	fprintf(stderr, "galla-display: %ux%u %ubpp ready\n", var.xres, var.yres, var.bits_per_pixel);
	return 0;	/* fd and mapping intentionally stay open */
}

int main(void)
{
	int wd[2];

	/* feed watchdogs: nowayout resets the board within ~60s otherwise */
	wd[0] = open("/dev/watchdog0", O_WRONLY);
	wd[1] = open("/dev/watchdog1", O_WRONLY);

	if (paint() == 0)
		quiet_console();

	for (;;) {
		for (int i = 0; i < 2; i++)
			if (wd[i] >= 0)
				(void)!write(wd[i], "x", 1);
		sleep(2);
	}
}
