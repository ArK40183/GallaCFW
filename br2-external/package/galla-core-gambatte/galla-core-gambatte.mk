# Upstream publishes no release tags, so "master" is used. That builds but is
# not reproducible: replace it with a commit hash once you have a build you like.
GALLA_CORE_GAMBATTE_VERSION = master
GALLA_CORE_GAMBATTE_SITE = https://github.com/libretro/gambatte-libretro.git
GALLA_CORE_GAMBATTE_SITE_METHOD = git
GALLA_CORE_GAMBATTE_LICENSE = GPL-2.0

define GALLA_CORE_GAMBATTE_BUILD_CMDS
	$(call GALLA_LIBRETRO_BUILD)
endef

define GALLA_CORE_GAMBATTE_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,gambatte_libretro.so)
endef

$(eval $(generic-package))
