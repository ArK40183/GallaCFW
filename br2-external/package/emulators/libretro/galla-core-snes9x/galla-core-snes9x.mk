# Super Nintendo / Super Famicom. Pinned to upstream master as of 2026-12-08 (Buildroot's git downloader needs a hash).
# The libretro makefile lives in the libretro/ subdirectory, so this builds and installs from there.
GALLA_CORE_SNES9X_VERSION = f79edacc82d318420d463403b02bd7f4c2582566
GALLA_CORE_SNES9X_SITE = https://github.com/libretro/snes9x.git
GALLA_CORE_SNES9X_SITE_METHOD = git
GALLA_CORE_SNES9X_LICENSE = Snes9x (non-commercial)

define GALLA_CORE_SNES9X_BUILD_CMDS
	$(TARGET_MAKE_ENV) \
		CFLAGS="$(TARGET_CFLAGS) -O3 -fno-plt" CXXFLAGS="$(TARGET_CXXFLAGS) -O3 -fno-plt" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D)/libretro platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define GALLA_CORE_SNES9X_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/libretro/snes9x_libretro.so $(TARGET_DIR)/usr/lib/libretro/snes9x_libretro.so
endef

$(eval $(generic-package))
