GALLA_DISPLAY_VERSION = 1.0
GALLA_DISPLAY_SITE = $(BR2_EXTERNAL_GALLA_PATH)/package/galla-display/src
GALLA_DISPLAY_SITE_METHOD = local

define GALLA_DISPLAY_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) $(TARGET_LDFLAGS) -o $(@D)/galla-display $(@D)/galla-display.c
endef

define GALLA_DISPLAY_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/galla-display $(TARGET_DIR)/usr/bin/galla-display
endef

$(eval $(generic-package))
