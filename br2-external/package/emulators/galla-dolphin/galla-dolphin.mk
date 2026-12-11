# Standalone Dolphin for the Triforce arcade games. Mainline Dolphin has carried Triforce support since 2512-395 and
# switches to Triforce mode by itself when it detects a Triforce game, so no fork is needed. Pinned to the 2609b tag;
# bump it here. Check the tag exists on github.com/dolphin-emu/dolphin if the download step fails.
#
# Build notes:
#  - Git submodules are required (Externals/ holds most of Dolphin's dependencies).
#  - Qt frontend, run in batch mode (-b -e <game>) inside the cage compositor: there is no KMS/GBM window system in
#    Dolphin itself, and Mesa/Panfrost here has GLES only, so the OpenGL backend must run as GLES (GFX.ini PreferGLES,
#    seeded by galla-triforce). Vulkan is off: Panfrost on the Mali-G52 has no Vulkan driver.
#  - Buildroot's cmake-package defaults to -DBUILD_SHARED_LIBS=ON, but Dolphin's internal libraries (core, discio,
#    videocommon, ...) have circular dependencies that CMake only allows between static libraries, so force them static.
#  - The ARM64 JIT is selected from the target architecture.
#  - pugixml comes from Buildroot: Dolphin's bundled copy fails to configure ("non-existent target pugixml-static")
#    with the pugixml revision its submodule pins, and the system copy is picked up automatically via pkg-config.
#  - Nothing in this package stays in the initramfs: board/rg-rotate/offload-dolphin.sh packs it, with cage and every
#    library only they need, into dolphin.sqfs.
GALLA_DOLPHIN_VERSION = 2609b
GALLA_DOLPHIN_SITE = https://github.com/dolphin-emu/dolphin.git
GALLA_DOLPHIN_SITE_METHOD = git
GALLA_DOLPHIN_GIT_SUBMODULES = YES
GALLA_DOLPHIN_LICENSE = GPL-2.0+
GALLA_DOLPHIN_LICENSE_FILES = COPYING
GALLA_DOLPHIN_SUPPORTS_IN_SOURCE_BUILD = NO
GALLA_DOLPHIN_DEPENDENCIES = host-pkgconf host-squashfs libgles libegl qt6base qt6svg qt6wayland dbus \
	wayland cage alsa-lib libevdev udev zlib pugixml xkeyboard-config dejavu

GALLA_DOLPHIN_CONF_OPTS = \
	-DBUILD_SHARED_LIBS=OFF \
	-DENABLE_QT=ON \
	-DENABLE_NOGUI=OFF \
	-DENABLE_X11=OFF \
	-DENABLE_WAYLAND=ON \
	-DENABLE_EGL=ON \
	-DENABLE_VULKAN=OFF \
	-DENABLE_ALSA=ON \
	-DENABLE_PULSEAUDIO=OFF \
	-DENABLE_BLUEZ=OFF \
	-DENABLE_LLVM=OFF \
	-DENABLE_CLI_TOOL=OFF \
	-DENABLE_TESTS=OFF \
	-DENABLE_ANALYTICS=OFF \
	-DENABLE_AUTOUPDATE=OFF \
	-DENABLE_LTO=OFF \
	-DUSE_DISCORD_PRESENCE=OFF \
	-DDISTRIBUTOR=GallaOS \
	-DCMAKE_C_FLAGS="$(TARGET_CFLAGS) -O3" \
	-DCMAKE_CXX_FLAGS="$(TARGET_CXXFLAGS) -O3"

$(eval $(cmake-package))
