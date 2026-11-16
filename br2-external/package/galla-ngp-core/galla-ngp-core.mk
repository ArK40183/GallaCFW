GALLA_NGP_CORE_VERSION = a50d5ac288a81f2104ddf43195a4efdd15c72227
GALLA_NGP_CORE_SITE = https://github.com/libretro/beetle-ngp-libretro.git
GALLA_NGP_CORE_SITE_METHOD = git
GALLA_NGP_CORE_GIT_SUBMODULES = YES
GALLA_NGP_CORE_LICENSE = GPL-2.0+

define GALLA_NGP_CORE_BUILD_CMDS
	$(TARGET_MAKE_ENV) \
		CFLAGS="$(TARGET_CFLAGS)" CXXFLAGS="$(TARGET_CXXFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D) platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define GALLA_NGP_CORE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/mednafen_ngp_libretro.so \
		$(TARGET_DIR)/usr/lib/libretro/mednafen_ngp_libretro.so
endef

$(eval $(generic-package))
