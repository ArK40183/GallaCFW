# RetroArch frontend, pinned to a release tag.
GALLA_RETROARCH_VERSION = v1.19.1
GALLA_RETROARCH_SITE = $(call github,libretro,RetroArch,$(GALLA_RETROARCH_VERSION))
GALLA_RETROARCH_LICENSE = GPL-3.0+
GALLA_RETROARCH_DEPENDENCIES = host-pkgconf alsa-lib libdrm zlib udev \
	$(if $(BR2_PACKAGE_HAS_LIBEGL),libegl) \
	$(if $(BR2_PACKAGE_HAS_LIBGLES),libgles) \
	$(if $(BR2_PACKAGE_HAS_LIBGBM),libgbm)

# RetroArch ships a hand-written ./configure, not autotools.
define GALLA_RETROARCH_CONFIGURE_CMDS
	cd $(@D) && $(TARGET_CONFIGURE_OPTS) ./configure \
		--prefix=/usr \
		--enable-kms --enable-egl --enable-opengles \
		--enable-alsa --enable-udev --enable-zlib \
		--disable-x11 --disable-wayland --disable-vulkan \
		--disable-pulse --disable-oss --disable-jack \
		--disable-qt --disable-sdl --disable-sdl2 \
		--disable-ffmpeg --disable-discord --disable-networking
endef

define GALLA_RETROARCH_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) V=1
endef

define GALLA_RETROARCH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/retroarch $(TARGET_DIR)/usr/bin/retroarch
endef

$(eval $(generic-package))
