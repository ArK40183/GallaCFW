
#include <fcntl.h>
#include <linux/fb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define FILL 0xff

static void quiet_console(void)
{
	int fd;

	fd = open("/proc/sys/kernel/printk", O_WRONLY);
	if (fd >= 0) { (void)!write(fd, "0 0 0 0\n", 8); close(fd); }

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

	for (int i = 0; i < 100 && fd < 0; i++) {	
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
	close(fd);
	return 0;
}


/* galla-display bar <0-100|fail>: progress bar on the splash, used by the updater */
static void put_rect(unsigned char *map, const struct fb_fix_screeninfo *fix, const struct fb_var_screeninfo *var,
		     int x, int y, int w, int h, unsigned r, unsigned g, unsigned b)
{
	unsigned px = ((r >> (8 - var->red.length)) << var->red.offset) |
		      ((g >> (8 - var->green.length)) << var->green.offset) |
		      ((b >> (8 - var->blue.length)) << var->blue.offset);
	for (int j = y; j < y + h && j < (int)var->yres; j++) {
		unsigned *row = (unsigned *)(map + (size_t)j * fix->line_length) + x;
		for (int i = 0; i < w && x + i < (int)var->xres; i++)
			row[i] = px;
	}
}

static int bar(const char *arg)
{
	struct fb_fix_screeninfo fix;
	struct fb_var_screeninfo var;
	unsigned char *map;
	int fd = -1, pct, fail = !strcmp(arg, "fail");

	pct = fail ? 100 : atoi(arg);
	if (pct < 0) pct = 0;
	if (pct > 100) pct = 100;
	for (int i = 0; i < 25 && fd < 0; i++) {
		fd = open("/dev/fb0", O_RDWR);
		if (fd < 0) usleep(200000);
	}
	if (fd < 0) return 1;
	if (ioctl(fd, FBIOGET_FSCREENINFO, &fix) || ioctl(fd, FBIOGET_VSCREENINFO, &var) || var.bits_per_pixel != 32) {
		close(fd);
		return 1;
	}
	map = mmap(NULL, fix.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (map == MAP_FAILED) { close(fd); return 1; }

	int w = (int)var.xres / 2, h = (int)var.yres / 40, bw = 2;
	int x = ((int)var.xres - w) / 2, y = ((int)var.yres - h) / 2;
	if (h < 8) h = 8;
	put_rect(map, &fix, &var, x - bw - 2, y - bw - 2, w + 2 * (bw + 2), h + 2 * (bw + 2), 0x20, 0x00, 0x06);
	put_rect(map, &fix, &var, x, y, w, h, 0xd8, 0xd0, 0xd0);
	if (fail) put_rect(map, &fix, &var, x, y, w, h, 0x20, 0x00, 0x06);
	else put_rect(map, &fix, &var, x, y, w * pct / 100, h, 0xe8, 0x28, 0x34);
	var.yoffset = 0;
	ioctl(fd, FBIOPAN_DISPLAY, &var);
	munmap(map, fix.smem_len);
	close(fd);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc >= 3 && !strcmp(argv[1], "bar"))
		return bar(argv[2]);
	if (paint() == 0)
		quiet_console();
	return 0;
}
