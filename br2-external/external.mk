include $(sort $(wildcard $(BR2_EXTERNAL_GALLA_PATH)/package/*/*.mk))

# Overlay files lose their executable bit when the repo is shipped as a zip
# (or checked out on a filesystem without modes), which makes /etc/init.d/rcS
# and init fail with "Permission denied". Force the modes at build time so the
# result never depends on how the source tree was obtained.
GALLA_OVERLAY_DIR = $(BR2_EXTERNAL_GALLA_PATH)/board/rg-rotate/overlay

define GALLA_FIX_OVERLAY_PERMS
	for f in $(TARGET_DIR)/etc/init.d/S[0-9][0-9]galla-* \
	         $(TARGET_DIR)/usr/bin/galla-*; do \
		[ -f "$$f" ] && chmod 0755 "$$f"; \
	done; true
endef
TARGET_FINALIZE_HOOKS += GALLA_FIX_OVERLAY_PERMS
