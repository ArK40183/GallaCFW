# Sega Saturn (Yabause). Software-rendered, so it does not require the GPU's
# GLES 3.0 path. Saturn emulation is demanding; performance varies by game.
GALLA_CORE_YABAUSE_VERSION = 8926b0c6c347
GALLA_CORE_YABAUSE_SITE = https://github.com/libretro/yabause.git
GALLA_CORE_YABAUSE_SITE_METHOD = git
GALLA_CORE_YABAUSE_LICENSE = GPL-2.0-only
GALLA_CORE_YABAUSE_LICENSE_FILES = yabause/COPYING

# The upstream libretro makefile lives below yabause/src/libretro.
define GALLA_CORE_YABAUSE_BUILD_CMDS
	$(TARGET_MAKE_ENV) \
		CFLAGS="$(TARGET_CFLAGS) -O3 -fno-plt" CXXFLAGS="$(TARGET_CXXFLAGS) -O3 -fno-plt" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D)/yabause/src/libretro platform=unix HAVE_SSE=0 CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define GALLA_CORE_YABAUSE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/yabause/src/libretro/yabause_libretro.so $(TARGET_DIR)/usr/lib/libretro/yabause_libretro.so
endef

$(eval $(generic-package))
