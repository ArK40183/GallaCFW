include $(sort $(wildcard $(BR2_EXTERNAL_GALLA_PATH)/package/*/*.mk))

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
