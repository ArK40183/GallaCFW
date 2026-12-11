# PlayStation (PCSX ReARMed). Pinned to upstream master as of 2026-12-08. Makefile.libretro detects aarch64 and builds the
# ari64 dynarec with NEON by itself. Its only submodule (libpicofe) belongs to the standalone frontend, not the core.
GALLA_CORE_PCSX_REARMED_VERSION = 739260736b4d6ab22921ffd2391762476199c434
GALLA_CORE_PCSX_REARMED_SITE = https://github.com/libretro/pcsx_rearmed.git
GALLA_CORE_PCSX_REARMED_SITE_METHOD = git
GALLA_CORE_PCSX_REARMED_LICENSE = GPL-2.0+

define GALLA_CORE_PCSX_REARMED_BUILD_CMDS
	$(call GALLA_LIBRETRO_BUILD,Makefile.libretro)
endef

define GALLA_CORE_PCSX_REARMED_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,pcsx_rearmed_libretro.so)
endef

$(eval $(generic-package))
