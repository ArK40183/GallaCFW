# Pinned to the libretro/mgba commit packaged by FreeBSD's libretro-mgba port
# (0.20230528). Buildroot's git downloader needs a hash or tag, not a branch.
GALLA_CORE_MGBA_VERSION = 314bf7b676f5b820f396209eb0c7d6fbe8103486
GALLA_CORE_MGBA_SITE = https://github.com/libretro/mgba.git
GALLA_CORE_MGBA_SITE_METHOD = git
GALLA_CORE_MGBA_LICENSE = MPL-2.0

define GALLA_CORE_MGBA_BUILD_CMDS
	$(call GALLA_LIBRETRO_BUILD,Makefile.libretro,-O3 -fno-plt)
endef

define GALLA_CORE_MGBA_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,mgba_libretro.so)
endef

$(eval $(generic-package))
