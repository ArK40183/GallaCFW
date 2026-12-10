include $(sort $(wildcard $(BR2_EXTERNAL_GALLA_PATH)/package/*/*/*.mk))

# Shared recipe for libretro cores (package/emulators/galla-core-*). $(1) = makefile name (default Makefile), $(2) = optional extra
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

# Keep the initramfs (and with it the kernel Image U-Boot has to load) small: every libretro
# core not listed in board/rg-rotate/builtin-cores.txt is moved to $(BINARIES_DIR)/cores, which
# make-sdcard.sh puts on the GALLA partition and make-update.sh ships in update.tar.
# Runs as a finalize hook (like the one above) so it needs no executable bit on the script,
# and before the rootfs image / initramfs is generated.
GALLA_BOARD_DIR = $(BR2_EXTERNAL_GALLA_PATH)/board/rg-rotate

define GALLA_OFFLOAD_CORES
	BINARIES_DIR="$(BINARIES_DIR)" sh $(GALLA_BOARD_DIR)/offload-cores.sh "$(TARGET_DIR)"
endef
TARGET_FINALIZE_HOOKS += GALLA_OFFLOAD_CORES

# Dolphin (Triforce): packed into $(BINARIES_DIR)/dolphin.sqfs and removed from the initramfs, like the cores above.
# make-sdcard.sh puts dolphin.sqfs on the GALLA partition; it can also be dropped on the card as ROMS:/galla/dolphin.sqfs.
define GALLA_OFFLOAD_DOLPHIN
	BINARIES_DIR="$(BINARIES_DIR)" READELF="$(TARGET_READELF)" MKSQUASHFS="$(HOST_DIR)/bin/mksquashfs" \
		sh $(GALLA_BOARD_DIR)/offload-dolphin.sh "$(TARGET_DIR)"
endef
TARGET_FINALIZE_HOOKS += GALLA_OFFLOAD_DOLPHIN
