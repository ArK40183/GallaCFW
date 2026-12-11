# Pinned to the libretro/Genesis-Plus-GX commit packaged by FreeBSD's
# libretro-genesis_plus_gx port (0.20260627). Buildroot's git downloader needs
# a hash or tag, not a branch name.
GALLA_CORE_GENESIS_PLUS_GX_VERSION = 5a8389c593d99a8fc404685e40ac2da24f1239a5
GALLA_CORE_GENESIS_PLUS_GX_SITE = https://github.com/libretro/Genesis-Plus-GX.git
GALLA_CORE_GENESIS_PLUS_GX_SITE_METHOD = git
GALLA_CORE_GENESIS_PLUS_GX_LICENSE = Non-commercial (see LICENSE.txt in the source)

define GALLA_CORE_GENESIS_PLUS_GX_BUILD_CMDS
	$(call GALLA_LIBRETRO_BUILD,Makefile.libretro,-O3 -fno-plt)
endef

define GALLA_CORE_GENESIS_PLUS_GX_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,genesis_plus_gx_libretro.so)
endef

$(eval $(generic-package))
