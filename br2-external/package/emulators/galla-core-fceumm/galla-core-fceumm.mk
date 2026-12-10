# NES / Famicom / Famicom Disk System. Pinned to upstream master as of 2026-12-08 (Buildroot's git downloader needs a hash).
GALLA_CORE_FCEUMM_VERSION = fb919fb6fa881aaa6279b765d480220579e5c606
GALLA_CORE_FCEUMM_SITE = https://github.com/libretro/libretro-fceumm.git
GALLA_CORE_FCEUMM_SITE_METHOD = git
GALLA_CORE_FCEUMM_LICENSE = GPL-2.0+
# GALLA_LIBRETRO_BUILD passes CFLAGS on the make command line, which replaces the core's own flags, so ask for -O3 here
# (last, so it wins over Buildroot's -O2).
GALLA_CORE_FCEUMM_OPT = -O3 -fno-plt

define GALLA_CORE_FCEUMM_BUILD_CMDS
	$(TARGET_MAKE_ENV) \
		CFLAGS="$(TARGET_CFLAGS) $(GALLA_CORE_FCEUMM_OPT)" CXXFLAGS="$(TARGET_CXXFLAGS) $(GALLA_CORE_FCEUMM_OPT)" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D) -f Makefile.libretro platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define GALLA_CORE_FCEUMM_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,fceumm_libretro.so)
endef

$(eval $(generic-package))
