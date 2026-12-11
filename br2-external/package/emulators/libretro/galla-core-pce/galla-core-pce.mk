# PC Engine / TurboGrafx-16 / SuperGrafx / PC Engine CD (Beetle PCE Fast). Pinned to upstream master as of 2026-12-08.
GALLA_CORE_PCE_VERSION = 2e08e70fdb558ad865b738d48ffab5b03c4716e7
GALLA_CORE_PCE_SITE = https://github.com/libretro/beetle-pce-fast-libretro.git
GALLA_CORE_PCE_SITE_METHOD = git
GALLA_CORE_PCE_LICENSE = GPL-2.0+

define GALLA_CORE_PCE_BUILD_CMDS
	$(call GALLA_LIBRETRO_BUILD,,-O3 -fno-plt)
endef

define GALLA_CORE_PCE_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,mednafen_pce_fast_libretro.so)
endef

$(eval $(generic-package))
