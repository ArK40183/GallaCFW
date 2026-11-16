# Neo Geo Pocket / Color libretro core (Mednafen NGP), pinned to a commit.
# Buildroot's git downloader needs a commit or tag, not a branch name.
GALLA_NGP_CORE_VERSION = a50d5ac288a81f2104ddf43195a4efdd15c72227
# Fetched with git (not the GitHub tarball) because libretro-common is a
# git submodule, and tarballs do not include submodules.
GALLA_NGP_CORE_SITE = https://github.com/libretro/beetle-ngp-libretro.git
GALLA_NGP_CORE_SITE_METHOD = git
GALLA_NGP_CORE_GIT_SUBMODULES = YES
GALLA_NGP_CORE_LICENSE = GPL-2.0+

# Do NOT pass CFLAGS/CXXFLAGS/LDFLAGS as make command-line arguments: command-line
# variables override every "CFLAGS += ..." in the core's Makefile, which silently
# drops its -I (libretro-common/include), -D and -fPIC flags and breaks the build
# ("retro_inline.h: No such file or directory"). Pass them via the environment so
# the Makefile appends to them instead. CC/CXX stay on the command line so the
# Makefile's own compiler defaults cannot win.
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
