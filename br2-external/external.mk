# Packages were relocated from package/galla to package/rgos. Exclude
# every legacy package/galla makefile so stale files in an existing checkout
# cannot register a relocated Buildroot package more than once.
GALLA_EXTERNAL_PACKAGE_MKS = $(filter-out $(BR2_EXTERNAL_GALLA_PATH)/package/galla/%,$(wildcard $(BR2_EXTERNAL_GALLA_PATH)/package/*/*/*.mk) $(wildcard $(BR2_EXTERNAL_GALLA_PATH)/package/*/*/*/*.mk))
include $(sort $(GALLA_EXTERNAL_PACKAGE_MKS))

# Shared recipe for libretro cores (package/emulators/libretro/galla-core-*). $(1) = makefile name (default Makefile), $(2) = optional extra
# compiler flags appended after Buildroot's (e.g. -O3, which then wins over its -O2). Defined here rather
# than in a package .mk because Buildroot names a package after the directory of
# the .mk that calls generic-package, so such files must stay self-contained.
define GALLA_LIBRETRO_BUILD
	$(TARGET_MAKE_ENV) \
		CFLAGS="$(TARGET_CFLAGS) $(2)" CXXFLAGS="$(TARGET_CXXFLAGS) $(2)" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D) -f $(or $(1),Makefile) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

# $(1) = core file name, e.g. gambatte_libretro.so
define GALLA_LIBRETRO_INSTALL
	$(INSTALL) -D -m 0755 $(@D)/$(1) $(TARGET_DIR)/usr/lib/libretro/$(1)
endef

# Overlay files lose their executable bit when the repo is shipped as a zip
# (or committed from a filesystem without modes), which makes rcS and init fail
# with "Permission denied". Buildroot runs TARGET_FINALIZE_HOOKS *before* it
# rsyncs BR2_ROOTFS_OVERLAY into the target, so fix the modes on the overlay
# source tree itself; rsync -a then carries them into the image.
GALLA_OVERLAY_DIR = $(BR2_EXTERNAL_GALLA_PATH)/board/rg-rotate/overlay

define GALLA_FIX_OVERLAY_PERMS
	chmod 0755 $(GALLA_OVERLAY_DIR)/etc/init.d/S[0-9][0-9]galla-* \
	           $(GALLA_OVERLAY_DIR)/usr/bin/galla-*
endef
TARGET_FINALIZE_HOOKS += GALLA_FIX_OVERLAY_PERMS

# Keep every libretro core out of the initramfs: all cores are moved to
# $(BINARIES_DIR)/galla/cores, which make-sdcard.sh stages for ROMS:/galla/cores and
# make-update.sh ships in update.tar. builtin-cores.txt is intentionally empty.
# Runs as a finalize hook (like the one above) so it needs no executable bit on the script,
# and before the rootfs image / initramfs is generated.
GALLA_BOARD_DIR = $(BR2_EXTERNAL_GALLA_PATH)/board/rg-rotate

define GALLA_OFFLOAD_CORES
	BINARIES_DIR="$(BINARIES_DIR)" sh $(GALLA_BOARD_DIR)/offload-cores.sh "$(TARGET_DIR)"
endef
TARGET_FINALIZE_HOOKS += GALLA_OFFLOAD_CORES

# Dolphin (Triforce): packed into $(BINARIES_DIR)/galla/dolphin.sqfs and removed from the initramfs, like the cores above.
# make-sdcard.sh stages dolphin.sqfs for ROMS:/galla/dolphin.sqfs.
define GALLA_OFFLOAD_DOLPHIN
	BINARIES_DIR="$(BINARIES_DIR)" READELF="$(TARGET_READELF)" MKSQUASHFS="$(HOST_DIR)/bin/mksquashfs" \
		sh $(GALLA_BOARD_DIR)/offload-dolphin.sh "$(TARGET_DIR)"
endef
TARGET_FINALIZE_HOOKS += GALLA_OFFLOAD_DOLPHIN

# Keisho (Sega Model 1/2/3): binary + data packed into $(BINARIES_DIR)/galla/keisho.sqfs and removed from the initramfs.
# make-sdcard.sh stages keisho.sqfs for ROMS:/galla/keisho.sqfs. MUST stay after GALLA_OFFLOAD_DOLPHIN: that hook keeps
# the shared libraries that programs left in the initramfs (here: Keisho) still need, so Keisho has to be in there still.
define GALLA_OFFLOAD_KEISHO
	BINARIES_DIR="$(BINARIES_DIR)" READELF="$(TARGET_READELF)" MKSQUASHFS="$(HOST_DIR)/bin/mksquashfs" \
		sh $(GALLA_BOARD_DIR)/offload-keisho.sh "$(TARGET_DIR)"
endef
TARGET_FINALIZE_HOOKS += GALLA_OFFLOAD_KEISHO

# RetroArch executable and emulator catalogs/config are shipped on ROMS:/galla/runtime.
define GALLA_OFFLOAD_RUNTIME
	BINARIES_DIR="$(BINARIES_DIR)" sh $(GALLA_BOARD_DIR)/offload-runtime.sh "$(TARGET_DIR)"
endef
TARGET_FINALIZE_HOOKS += GALLA_OFFLOAD_RUNTIME
