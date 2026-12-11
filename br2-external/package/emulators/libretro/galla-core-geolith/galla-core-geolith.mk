# Neo Geo AES / MVS (Geolith, the light and accurate libretro core). Pinned to upstream master as of 2026-12-10
# (Buildroot's git downloader needs a hash). The libretro makefile lives in the libretro/ subdirectory.
GALLA_CORE_GEOLITH_VERSION = b165a0dfbfcb3b048f6da3f61cbeab2cc57f9a43
GALLA_CORE_GEOLITH_SITE = https://github.com/libretro/geolith-libretro.git
GALLA_CORE_GEOLITH_SITE_METHOD = git
GALLA_CORE_GEOLITH_LICENSE = BSD-3-Clause
GALLA_CORE_GEOLITH_LICENSE_FILES = LICENSE
# CFLAGS on the make command line replaces the core's own flags, so ask for -O3 here (last, so it wins over Buildroot's -O2).
# The core's makefile adds -fsigned-char for unix itself, which the command-line CFLAGS would override, so repeat it.
GALLA_CORE_GEOLITH_OPT = -O3 -fno-plt -fsigned-char

define GALLA_CORE_GEOLITH_BUILD_CMDS
	$(TARGET_MAKE_ENV) \
		CFLAGS="$(TARGET_CFLAGS) $(GALLA_CORE_GEOLITH_OPT)" CXXFLAGS="$(TARGET_CXXFLAGS) $(GALLA_CORE_GEOLITH_OPT)" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D)/libretro platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define GALLA_CORE_GEOLITH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/libretro/geolith_libretro.so $(TARGET_DIR)/usr/lib/libretro/geolith_libretro.so
endef

$(eval $(generic-package))
