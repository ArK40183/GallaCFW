################################################################################
# Flycast Dreamcast core: use the official precompiled Libretro Buildbot binary.
# This package intentionally does not compile Flycast from source.
################################################################################

GALLA_CORE_FLYCAST_VERSION = buildbot-latest
GALLA_CORE_FLYCAST_SOURCE = flycast_libretro.so.zip
GALLA_CORE_FLYCAST_SITE = https://buildbot.libretro.com/nightly/linux/aarch64/latest
GALLA_CORE_FLYCAST_SITE_METHOD = wget
GALLA_CORE_FLYCAST_LICENSE = GPL-2.0

# The Buildbot archive contains flycast_libretro.so directly. Buildroot's
# download/extract infrastructure fetches and unpacks it; only install it.
define GALLA_CORE_FLYCAST_BUILD_CMDS
	@test -s $(@D)/flycast_libretro.so || { echo "Buildbot archive did not contain flycast_libretro.so" >&2; exit 1; }
endef

define GALLA_CORE_FLYCAST_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/flycast_libretro.so $(TARGET_DIR)/usr/lib/libretro/flycast_libretro.so
endef

$(eval $(generic-package))
