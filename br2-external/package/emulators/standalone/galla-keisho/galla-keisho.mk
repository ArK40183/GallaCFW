# Keisho: Sega Model 1, 2 and 3 arcade emulator (GPL-3.0+). Pinned to the v0.9.64 tag; bump it here.
#
# Build notes:
#  - Git submodules are required: SDL3, Dear ImGui, miniz, Musashi, ymfm, SheenBidi, LZMA SDK ... are built from 3rdparty/
#    (Keisho's BUILDING.md: nothing is downloaded at configure time). SDL3 has no Buildroot package, so the vendored copy
#    is used; it only gets the KMS/DRM, EGL, ALSA and udev backends whose headers are in the sysroot (libdrm, mesa GBM/EGL,
#    alsa-lib, udev), which is why those are dependencies. No X11/Wayland here, on purpose.
#  - GLES flavour: the Mali-G52 / Panfrost only has OpenGL ES, so build the ES 3.1 backend and not the desktop GL 4.3 one
#    (the two are mutually exclusive). Vulkan is off. The software renderer is always built and is what galla-keisho
#    defaults to: Keisho's README recommends it on anything without a strong GPU.
#  - 0001-imgui-gles-backend-no-libgl.patch: Keisho's ImGui GLES backend is built without IMGUI_IMPL_OPENGL_ES3, so ImGui
#    falls back to its desktop-GL loader, which dlopen()s libGL.so (not present here, Mesa is GLES/EGL only) and fails with
#    "Failed to initialize OpenGL loader!" followed by a SIGSEGV at start-up, even with the software renderer. Drop the patch
#    once upstream fixes it.
#  - glslc runs on the build host (compiles and lints the shaders). It is installed
#    by the native/CI host-dependency setup, not as a Buildroot target package.
#  - m68kmake (68000 opcode table generator) is built for the host by Keisho's own CMake, nothing to do here.
#  - Keisho is installed to /usr/bin/keisho and /usr/share/keisho (its working directory: data/games.xml and shaders/),
#    but board/rg-rotate/offload-keisho.sh moves both into keisho.sqfs before the initramfs is built. At run time
#    galla-keisho loop-mounts ROMS:/galla/keisho.sqfs at /opt/keisho.
GALLA_KEISHO_VERSION = v0.9.64
GALLA_KEISHO_SITE = https://github.com/Keisho-Emu/Keisho.git
GALLA_KEISHO_SITE_METHOD = git
GALLA_KEISHO_GIT_SUBMODULES = YES
GALLA_KEISHO_LICENSE = GPL-3.0+
GALLA_KEISHO_LICENSE_FILES = LICENSE NOTICE
GALLA_KEISHO_SUPPORTS_IN_SOURCE_BUILD = NO
GALLA_KEISHO_DEPENDENCIES = host-pkgconf libgles libegl libdrm mesa3d alsa-lib udev \
	pugixml harfbuzz fontconfig libcurl zlib

GALLA_KEISHO_CONF_OPTS = \
	-DSM2_BUILD_OPENGL_DESKTOP=OFF \
	-DSM2_BUILD_OPENGL_ES=ON \
	-DSM2_BUILD_VULKAN=OFF \
	-DSM2_BUILD_TESTS=OFF \
	-DSM2_LTO=OFF \
	-DSM2_WERROR=OFF

# Not `cmake --install`: its layout is not what galla-keisho expects. Put the binary in /usr/bin and the working
# directory (data/ and shaders/, with whatever glslc produced for them) in /usr/share/keisho.
define GALLA_KEISHO_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(GALLA_KEISHO_BUILDDIR)/bin/keisho $(TARGET_DIR)/usr/bin/keisho
	mkdir -p $(TARGET_DIR)/usr/share/keisho
	cp -a $(@D)/data $(TARGET_DIR)/usr/share/keisho/
	rm -rf $(TARGET_DIR)/usr/share/keisho/data/lang/fonts
	cp -a $(@D)/shaders $(TARGET_DIR)/usr/share/keisho/
	# compiled shaders (if the build writes them outside the source tree) go beside the sources
	find $(GALLA_KEISHO_BUILDDIR) -name '*.spv' -exec cp -a --parents {} $(TARGET_DIR)/usr/share/keisho/shaders/ \; 2>/dev/null || true
endef

$(eval $(cmake-package))
