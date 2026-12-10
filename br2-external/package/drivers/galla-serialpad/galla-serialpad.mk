GALLA_SERIALPAD_VERSION = 1.0
GALLA_SERIALPAD_SITE = $(BR2_EXTERNAL_GALLA_PATH)/package/drivers/galla-serialpad/src
GALLA_SERIALPAD_SITE_METHOD = local

define GALLA_SERIALPAD_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -O2 -Wall $(TARGET_LDFLAGS) \
		-o $(@D)/galla-serialpad $(@D)/galla-serialpad.c
	$(TARGET_CC) $(TARGET_CFLAGS) -O2 -Wall $(TARGET_LDFLAGS) \
		-o $(@D)/galla-volkeys $(@D)/galla-volkeys.c -lm
	$(TARGET_CC) $(TARGET_CFLAGS) -O2 -Wall $(TARGET_LDFLAGS) \
		-o $(@D)/galla-quitwatch $(@D)/galla-quitwatch.c
endef

define GALLA_SERIALPAD_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/galla-serialpad $(TARGET_DIR)/usr/bin/galla-serialpad
	$(INSTALL) -D -m 0755 $(@D)/galla-volkeys $(TARGET_DIR)/usr/bin/galla-volkeys
	$(INSTALL) -D -m 0755 $(@D)/galla-quitwatch $(TARGET_DIR)/usr/bin/galla-quitwatch
endef

$(eval $(generic-package))
