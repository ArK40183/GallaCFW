# Pinned to the libretro/beetle-wswan-libretro commit packaged by FreeBSD's
# libretro-mednafen_wswan port (0.20230526). Buildroot's git downloader needs a
# hash or tag, not a branch name.
GALLA_CORE_WSWAN_VERSION = a0ddcd3f084f5b4eb06acb6e03b8c4707a2f6123
GALLA_CORE_WSWAN_SITE = https://github.com/libretro/beetle-wswan-libretro.git
GALLA_CORE_WSWAN_SITE_METHOD = git
GALLA_CORE_WSWAN_LICENSE = GPL-2.0

define GALLA_CORE_WSWAN_BUILD_CMDS
	$(call GALLA_LIBRETRO_BUILD,,-O3 -fno-plt)
endef

define GALLA_CORE_WSWAN_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,mednafen_wswan_libretro.so)
endef

$(eval $(generic-package))
