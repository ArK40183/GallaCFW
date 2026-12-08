# NES / Famicom / Famicom Disk System. Pinned to upstream master as of 2026-12-08 (Buildroot's git downloader needs a hash).
GALLA_CORE_FCEUMM_VERSION = fb919fb6fa881aaa6279b765d480220579e5c606
GALLA_CORE_FCEUMM_SITE = https://github.com/libretro/libretro-fceumm.git
GALLA_CORE_FCEUMM_SITE_METHOD = git
GALLA_CORE_FCEUMM_LICENSE = GPL-2.0+

define GALLA_CORE_FCEUMM_BUILD_CMDS
	$(call GALLA_LIBRETRO_BUILD,Makefile.libretro)
endef

define GALLA_CORE_FCEUMM_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,fceumm_libretro.so)
endef

$(eval $(generic-package))
