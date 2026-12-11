# Buildroot's git downloader needs a commit hash or tag; a branch name like
# "master" fails ("Commit 'master' does not exist"). This is upstream master as
# of 2026-05-15 (the commit FreeBSD's libretro-gambatte port packages).
GALLA_CORE_GAMBATTE_VERSION = 3262c2aa4adae8dba4f6d51cdd931c15cb11569f
GALLA_CORE_GAMBATTE_SITE = https://github.com/libretro/gambatte-libretro.git
GALLA_CORE_GAMBATTE_SITE_METHOD = git
GALLA_CORE_GAMBATTE_LICENSE = GPL-2.0

define GALLA_CORE_GAMBATTE_BUILD_CMDS
	$(call GALLA_LIBRETRO_BUILD,Makefile.libretro,-O3 -fno-plt)
endef

define GALLA_CORE_GAMBATTE_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,gambatte_libretro.so)
endef

$(eval $(generic-package))
