# Sega Dreamcast (Flycast). Pinned to the upstream v2.7 release (2026-08-19); upstream builds the libretro core itself
# (CMake option LIBRETRO), the old libretro/flycast fork is no longer needed. Bump the tag here to update the core.
#
# Build notes:
#  - Git submodules are required (libchdr, asio, glslang, xxHash ... live in core/deps as submodules).
#  - USE_GLES=ON: the GLES 3 renderer. The core then asks RetroArch for RETRO_HW_CONTEXT_OPENGLES3, which RetroArch
#    built with --enable-opengles serves from gfx/drivers/gl2.c (same path as Mupen64Plus-Next's FORCE_GLES3 build);
#    Mesa/Panfrost on the Mali-G52 offers ES 3.1. Do NOT use USE_GLES2: it drops per-pixel alpha sorting and the
#    modifier-volume shaders most games need.
#  - USE_VULKAN=OFF: RetroArch here has no Vulkan driver, and it saves size and build time.
#  - USE_OPENMP=OFF: OpenMP only speeds up texture decoding and the toolchain need not ship libgomp.
#  - USE_LUA=OFF: Lua scripting is a standalone-frontend feature.
#  - The arm64 dynarec is picked from CMAKE_SYSTEM_PROCESSOR (aarch64), which Buildroot's toolchain file sets.
#  - Compiler flags: Buildroot's own, plus -O3 like the other cores (Buildroot's Release type adds no -O level).
#  - BUILD_SHARED_LIBS=OFF: Buildroot's cmake-package passes BUILD_SHARED_LIBS=ON on shared-lib systems, which made
#    flycast's bundled deps (Boost.Nowide at least) build as shared libraries. The core then needed nowide.so.11.3.0
#    at load time, which is never installed, so RetroArch failed to open the core. Build them static (PIC) so they
#    are linked into flycast_libretro.so. The install step below also fails the build if the core needs a library
#    that is not on the target.
#  - Out-of-source build; the .so's location in the build tree has moved between releases, so install finds it.
GALLA_CORE_FLYCAST_VERSION = v2.7
GALLA_CORE_FLYCAST_SITE = https://github.com/flyinghead/flycast.git
GALLA_CORE_FLYCAST_SITE_METHOD = git
GALLA_CORE_FLYCAST_GIT_SUBMODULES = YES
GALLA_CORE_FLYCAST_LICENSE = GPL-2.0
GALLA_CORE_FLYCAST_LICENSE_FILES = LICENSE
GALLA_CORE_FLYCAST_SUPPORTS_IN_SOURCE_BUILD = NO
GALLA_CORE_FLYCAST_INSTALL_STAGING = NO
GALLA_CORE_FLYCAST_DEPENDENCIES = libgles

GALLA_CORE_FLYCAST_CONF_OPTS = \
	-DLIBRETRO=ON \
	-DUSE_GLES=ON \
	-DUSE_GLES2=OFF \
	-DUSE_VULKAN=OFF \
	-DUSE_OPENMP=OFF \
	-DUSE_LUA=OFF \
	-DUSE_HOST_LIBZIP=OFF \
	-DUSE_HOST_GLSLANG=OFF \
	-DBUILD_TESTING=OFF \
	-DBUILD_SHARED_LIBS=OFF \
	-DCMAKE_POSITION_INDEPENDENT_CODE=ON \
	-DCMAKE_C_FLAGS="$(TARGET_CFLAGS) -O3 -fno-plt" \
	-DCMAKE_CXX_FLAGS="$(TARGET_CXXFLAGS) -O3 -fno-plt"

define GALLA_CORE_FLYCAST_INSTALL_TARGET_CMDS
	so=$$(find $(@D)/buildroot-build -type f \( -name flycast_libretro.so -o -name libflycast_libretro.so \) | head -n 1); \
	test -n "$$so" || { echo "flycast_libretro.so was not built" >&2; exit 1; }; \
	$(INSTALL) -D -m 0755 "$$so" $(TARGET_DIR)/usr/lib/libretro/flycast_libretro.so; \
	missing=0; \
	for lib in $$($(TARGET_READELF) -d "$$so" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do \
		if [ -z "$$(find $(TARGET_DIR)/lib $(TARGET_DIR)/usr/lib -maxdepth 1 -name "$$lib" 2>/dev/null | head -n 1)" ]; then \
			echo "flycast_libretro.so needs $$lib, which is not on the target" >&2; missing=1; \
		fi; \
	done; \
	test $$missing = 0
endef

$(eval $(cmake-package))
