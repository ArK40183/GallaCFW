# RetroArch frontend, pinned to a release tag.
GALLA_RETROARCH_VERSION = v1.19.1
GALLA_RETROARCH_SITE = $(call github,libretro,RetroArch,$(GALLA_RETROARCH_VERSION))
GALLA_RETROARCH_LICENSE = GPL-3.0+
GALLA_RETROARCH_DEPENDENCIES = host-pkgconf alsa-lib libdrm zlib udev \
	$(if $(BR2_PACKAGE_HAS_LIBEGL),libegl) \
	$(if $(BR2_PACKAGE_HAS_LIBGLES),libgles) \
	$(if $(BR2_PACKAGE_HAS_LIBGBM),libgbm)

# Mesa is built with no X11 platform (KMS/GBM only). Khronos' EGL/eglplatform.h
# falls back to #include <X11/Xlib.h> on Linux unless EGL_NO_X11 is defined, so
# RetroArch's "#include <EGL/eglext.h>" probe fails and configure aborts with
# "Build assumed that EGL/egl.h exists, but cannot locate". RetroArch's
# hand-written configure does not pick this define up from egl.pc, so pass it.
GALLA_RETROARCH_EGL_FLAGS = -DEGL_NO_X11 -DMESA_EGL_NO_X11_HEADERS

# RetroArch ships a hand-written ./configure, not autotools.
# On failure, dump config.log so the CI log shows the real compiler error.
define GALLA_RETROARCH_CONFIGURE_CMDS
	cd $(@D) && $(TARGET_CONFIGURE_OPTS) \
		CFLAGS="$(TARGET_CFLAGS) $(GALLA_RETROARCH_EGL_FLAGS)" \
		CXXFLAGS="$(TARGET_CXXFLAGS) $(GALLA_RETROARCH_EGL_FLAGS)" \
		./configure \
		--prefix=/usr \
		--enable-kms --enable-egl --enable-opengles \
		--enable-alsa --enable-udev --enable-zlib \
		--disable-x11 --disable-wayland --disable-vulkan \
		--disable-pulse --disable-oss --disable-jack \
		--disable-qt --disable-sdl --disable-sdl2 \
		--disable-videocore \
		--disable-ffmpeg --disable-discord --disable-networking \
		|| { tail -n 60 $(@D)/config.log; exit 1; }
endef

define GALLA_RETROARCH_BUILD_CMDS
	$(TARGET_MAKE_ENV) \
		CFLAGS="$(TARGET_CFLAGS) $(GALLA_RETROARCH_EGL_FLAGS)" \
		CXXFLAGS="$(TARGET_CXXFLAGS) $(GALLA_RETROARCH_EGL_FLAGS)" \
		$(MAKE) -C $(@D) V=1
endef

define GALLA_RETROARCH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/retroarch $(TARGET_DIR)/usr/bin/retroarch
endef

$(eval $(generic-package))
