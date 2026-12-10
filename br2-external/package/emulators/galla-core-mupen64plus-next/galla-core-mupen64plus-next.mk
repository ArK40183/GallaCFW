# Nintendo 64 (Mupen64Plus-Next = mupen64plus + GLideN64). Pinned to libretro/mupen64plus-libretro-nx 15bada859065
# (develop, as profiled 2026-03-24); Buildroot's git downloader needs a hash or tag, not a branch name.
#
# Build notes:
#  - FORCE_GLES3=1 (NOT FORCE_GLES=1): FORCE_GLES=1 builds the core's GLES2 variant (HAVE_OPENGLES2). GLideN64 needs GLES 3.x
#    entry points (queries, VAOs, program parameters, framebuffer blits ...); the GLES2 glsm layer stubs them out or
#    leaves their function pointers NULL, so the core starts, prints "Init new dynarec" and then dies the moment GLideN64
#    touches GL (RetroArch exits right after the KMS framebuffer is created, with no error). That is the "N64 does not
#    launch / crashes" failure. The GLES3 variant asks RetroArch for RETRO_HW_CONTEXT_OPENGLES3. RetroArch 1.19.1 built
#    with plain --enable-opengles handles that request in gfx/drivers/gl2.c (it creates an ES 3.0 EGL context in
#    drm_ctx.c), so the frontend needs no change. Mesa/Panfrost on the Mali-G52 offers ES 3.1.
#  - ARCH=aarch64: the Makefile otherwise takes ARCH from the build machine's `uname -m` (x86_64), which would pick the
#    x86_64 dynarec. ARCH also sets WITH_DYNAREC, so this selects the aarch64 new_dynarec.
#  - Compiler flags go in the ENVIRONMENT, not on the make command line: the Makefile builds its include paths and
#    defines with `CFLAGS += ...`, and a command-line CFLAGS would override (drop) all of them. Its own -O3 comes after
#    Buildroot's -O2, so it wins.
#  - STRINGS: the dynarec build runs `strings` over a compiled object to generate its asm offsets header.
#  - zlib, libpng, minizip and xxhash are the copies bundled in the source tree (the Makefile's default).
GALLA_CORE_MUPEN64PLUS_NEXT_VERSION = 15bada859065
GALLA_CORE_MUPEN64PLUS_NEXT_SITE = https://github.com/libretro/mupen64plus-libretro-nx.git
GALLA_CORE_MUPEN64PLUS_NEXT_SITE_METHOD = git
GALLA_CORE_MUPEN64PLUS_NEXT_LICENSE = GPL-2.0
GALLA_CORE_MUPEN64PLUS_NEXT_DEPENDENCIES = libgles

define GALLA_CORE_MUPEN64PLUS_NEXT_BUILD_CMDS
	$(TARGET_MAKE_ENV) \
		CFLAGS="$(TARGET_CFLAGS) -fno-plt" CXXFLAGS="$(TARGET_CXXFLAGS) -fno-plt" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D) platform=unix FORCE_GLES3=1 ARCH=aarch64 WITH_DYNAREC=aarch64 \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" CC_AS="$(TARGET_CC)" STRINGS="$(TARGET_CROSS)strings" \
		GIT_VERSION=" $(GALLA_CORE_MUPEN64PLUS_NEXT_VERSION)"
endef

define GALLA_CORE_MUPEN64PLUS_NEXT_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,mupen64plus_next_libretro.so)
endef

$(eval $(generic-package))
