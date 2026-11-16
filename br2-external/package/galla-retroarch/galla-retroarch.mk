# RetroArch frontend, pinned to a release tag.
GALLA_RETROARCH_VERSION = v1.19.1
GALLA_RETROARCH_SITE = $(call github,libretro,RetroArch,$(GALLA_RETROARCH_VERSION))
GALLA_RETROARCH_LICENSE = GPL-3.0+
GALLA_RETROARCH_DEPENDENCIES = host-pkgconf alsa-lib libdrm zlib udev \
	$(if $(BR2_PACKAGE_HAS_LIBEGL),libegl) \
	$(if $(BR2_PACKAGE_HAS_LIBGLES),libgles) \
	$(if $(BR2_PACKAGE_HAS_LIBGBM),libgbm)

# RetroArch uses a hand-written configure script. Keep pkg-config restricted to
# Buildroot's target staging sysroot: otherwise host .pc files can inject
# paths such as /usr/lib64 into an AArch64 cross build.
GALLA_RETROARCH_PKG_CONFIG_ENV = \
	PKG_CONFIG="$(HOST_DIR)/bin/pkg-config" \
	PKG_CONFIG_PATH="" \
	PKG_CONFIG_SYSROOT_DIR="$(STAGING_DIR)" \
	PKG_CONFIG_LIBDIR="$(STAGING_DIR)/usr/lib/pkgconfig:$(STAGING_DIR)/usr/lib/aarch64-buildroot-linux-gnu/pkgconfig:$(STAGING_DIR)/usr/share/pkgconfig" \
	PKG_CONFIG_SYSTEM_LIBRARY_PATH="$(STAGING_DIR)/usr/lib:$(STAGING_DIR)/lib" \
	PKG_CONFIG_SYSTEM_INCLUDE_PATH="$(STAGING_DIR)/usr/include"

# Mesa is built for KMS/GBM without X11. Keep the target headers and libraries
# explicit because RetroArch's configure probes do not consistently honor
# pkg-config's sysroot flags.
GALLA_RETROARCH_EGL_FLAGS = -DEGL_NO_X11 -DMESA_EGL_NO_X11_HEADERS
GALLA_RETROARCH_CPPFLAGS = -I$(STAGING_DIR)/usr/include
GALLA_RETROARCH_LDFLAGS = -L$(STAGING_DIR)/usr/lib -L$(STAGING_DIR)/lib

# RetroArch ships a hand-written ./configure, not autotools. On failure, dump
# config.log so CI shows the actual target compiler error.
define GALLA_RETROARCH_CONFIGURE_CMDS
	cd $(@D) && $(TARGET_CONFIGURE_OPTS) \
		$(GALLA_RETROARCH_PKG_CONFIG_ENV) \
		CPPFLAGS="$(GALLA_RETROARCH_CPPFLAGS)" \
		CFLAGS="$(TARGET_CFLAGS) -I$(STAGING_DIR)/usr/include $(GALLA_RETROARCH_EGL_FLAGS)" \
		CXXFLAGS="$(TARGET_CXXFLAGS) -I$(STAGING_DIR)/usr/include $(GALLA_RETROARCH_EGL_FLAGS)" \
		LDFLAGS="$(GALLA_RETROARCH_LDFLAGS)" \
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
		$(GALLA_RETROARCH_PKG_CONFIG_ENV) \
		CPPFLAGS="$(GALLA_RETROARCH_CPPFLAGS)" \
		CFLAGS="$(TARGET_CFLAGS) -I$(STAGING_DIR)/usr/include $(GALLA_RETROARCH_EGL_FLAGS)" \
		CXXFLAGS="$(TARGET_CXXFLAGS) -I$(STAGING_DIR)/usr/include $(GALLA_RETROARCH_EGL_FLAGS)" \
		LDFLAGS="$(GALLA_RETROARCH_LDFLAGS)" \
		$(MAKE) -C $(@D) V=1
endef

define GALLA_RETROARCH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/retroarch $(TARGET_DIR)/usr/bin/retroarch
endef

$(eval $(generic-package))
