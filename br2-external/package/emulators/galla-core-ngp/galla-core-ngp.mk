GALLA_CORE_NGP_VERSION = a50d5ac288a81f2104ddf43195a4efdd15c72227
GALLA_CORE_NGP_SITE = https://github.com/libretro/beetle-ngp-libretro.git
GALLA_CORE_NGP_SITE_METHOD = git
GALLA_CORE_NGP_GIT_SUBMODULES = YES
GALLA_CORE_NGP_LICENSE = GPL-2.0+

define GALLA_CORE_NGP_BUILD_CMDS
	$(call GALLA_LIBRETRO_BUILD,,-O3 -fno-plt)
endef

define GALLA_CORE_NGP_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,mednafen_ngp_libretro.so)
endef

$(eval $(generic-package))
