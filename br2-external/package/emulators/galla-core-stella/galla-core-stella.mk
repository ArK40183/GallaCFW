# Atari 2600 (Stella 2014, the light libretro port). Pinned to upstream master as of 2026-12-08.
GALLA_CORE_STELLA_VERSION = 7d1361e407e63f29e52892655069e5fb4096e691
GALLA_CORE_STELLA_SITE = https://github.com/libretro/stella2014-libretro.git
GALLA_CORE_STELLA_SITE_METHOD = git
GALLA_CORE_STELLA_LICENSE = GPL-2.0+

define GALLA_CORE_STELLA_BUILD_CMDS
	$(call GALLA_LIBRETRO_BUILD,,-O3 -fno-plt)
endef

define GALLA_CORE_STELLA_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,stella2014_libretro.so)
endef

$(eval $(generic-package))
