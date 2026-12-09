# PICO-8-compatible FAKE-08 libretro core.
GALLA_CORE_FAKE08_VERSION = 814991a2571ad3970e386cef48f3b148aa1c27b9
GALLA_CORE_FAKE08_SITE = https://github.com/jtothebell/fake-08.git
GALLA_CORE_FAKE08_SITE_METHOD = git
# FAKE-08 keeps z8lua as a Git submodule; include it in Buildroot's
# source archive or the Libretro target cannot build (missing eris.o).
GALLA_CORE_FAKE08_GIT_SUBMODULES = YES
GALLA_CORE_FAKE08_LICENSE = MIT
GALLA_CORE_FAKE08_LICENSE_FILES = LICENSE.MD

define GALLA_CORE_FAKE08_BUILD_CMDS
	@test -f $(@D)/libs/z8lua/eris.c || { \
		echo "ERROR: FAKE-08 z8lua submodule is missing; check GALLA_CORE_FAKE08_GIT_SUBMODULES and the Buildroot download cache."; \
		exit 1; \
	}
	$(TARGET_MAKE_ENV) \
		CFLAGS="$(TARGET_CFLAGS)" CXXFLAGS="$(TARGET_CXXFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D)/platform/libretro platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define GALLA_CORE_FAKE08_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/platform/libretro/fake08_libretro.so $(TARGET_DIR)/usr/lib/libretro/fake08_libretro.so
endef

$(eval $(generic-package))
