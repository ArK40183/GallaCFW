# Nintendo 64 (Mupen64Plus-Next = mupen64plus + GLideN64). Pinned to libretro/mupen64plus-libretro-nx 15bada859065
# (develop, as profiled 2026-03-24); Buildroot's git downloader needs a hash or tag, not a branch name.
#
# Build notes:
#  - FORCE_GLES=1: GLideN64 is built against GLES and asks RetroArch for a GLES context. RetroArch here is built with
#    --enable-opengles (not --enable-opengles3), and a core that requests a GLES3 context is refused by such a build,
#    so the GLES3 variant would not start. Mesa still hands out its highest ES version, and GLideN64 checks the version
#    it actually got at run time, so the GLES 3.x features of the Mali/Panfrost driver are used when present.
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
		$(MAKE) -C $(@D) platform=unix FORCE_GLES=1 ARCH=aarch64 WITH_DYNAREC=aarch64 \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" CC_AS="$(TARGET_CC)" STRINGS="$(TARGET_CROSS)strings" \
		GIT_VERSION=" $(GALLA_CORE_MUPEN64PLUS_NEXT_VERSION)"
endef

define GALLA_CORE_MUPEN64PLUS_NEXT_INSTALL_TARGET_CMDS
	$(call GALLA_LIBRETRO_INSTALL,mupen64plus_next_libretro.so)
endef

$(eval $(generic-package))
