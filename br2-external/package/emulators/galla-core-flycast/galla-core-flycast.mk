# Dreamcast (Flycast), built for OpenGL ES. The libretro buildbot's aarch64 flycast_libretro.so is a desktop-GL build: it
# sends SET_HW_RENDER with context type "gl", and this RetroArch (--enable-opengles, Mesa has no desktop GL here) answers
# "Requesting OpenGL context, but RetroArch is compiled against OpenGLES", so every Dreamcast game fails to load.
# platform=arm64 is upstream's generic AArch64 target: FORCE_GLES=1 (links -lGLESv2, glsym_es2), the ARM64 dynarec,
# no Vulkan. No submodules are needed (dependencies are vendored). Pinned to upstream master as of 2026-12-09.
GALLA_CORE_FLYCAST_VERSION = e51d4c421055aaa025a4d09b5e8d0bff84d9c47c
GALLA_CORE_FLYCAST_SITE = https://github.com/libretro/flycast.git
GALLA_CORE_FLYCAST_SITE_METHOD = git
GALLA_CORE_FLYCAST_LICENSE = GPL-2.0+
GALLA_CORE_FLYCAST_DEPENDENCIES = libgles libegl

# core/rec-ARM64/ngen_arm64.S is assembled with CC_AS, which defaults to the bare "as": that is the host assembler, and it
# cannot take the gcc-style flags in ASFLAGS ("as: invalid option -- 'T'"). Use the cross compiler, which also runs the
# preprocessor the .S file needs.
define GALLA_CORE_FLYCAST_BUILD_CMDS
	$(TARGET_MAKE_ENV) \
		CFLAGS="$(TARGET_CFLAGS)" CXXFLAGS="$(TARGET_CXXFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D) -f Makefile platform=arm64 CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" CC_AS="$(TARGET_CC)"
endef

define GALLA_CORE_FLYCAST_INSTALL_TARGET_CMDS
	# upstream's Makefile names the library parallel_dc_libretro.so; cores.conf and the launcher expect flycast_libretro.so
	$(INSTALL) -D -m 0755 $(@D)/parallel_dc_libretro.so $(TARGET_DIR)/usr/lib/libretro/flycast_libretro.so
endef

$(eval $(generic-package))
