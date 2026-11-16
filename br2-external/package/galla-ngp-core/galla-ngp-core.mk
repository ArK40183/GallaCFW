# Neo Geo Pocket / Color libretro core (Mednafen NGP). Tracks master; set a
# commit here to pin it.
GALLA_NGP_CORE_VERSION = master
GALLA_NGP_CORE_SITE = $(call github,libretro,beetle-ngp-libretro,$(GALLA_NGP_CORE_VERSION))
GALLA_NGP_CORE_LICENSE = GPL-2.0+

define GALLA_NGP_CORE_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" \
		CFLAGS="$(TARGET_CFLAGS)" CXXFLAGS="$(TARGET_CXXFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)"
endef

define GALLA_NGP_CORE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/mednafen_ngp_libretro.so \
		$(TARGET_DIR)/usr/lib/libretro/mednafen_ngp_libretro.so
endef

$(eval $(generic-package))
