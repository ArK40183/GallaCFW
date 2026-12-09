GALLA_GAMEMENU_VERSION = 2.0
GALLA_GAMEMENU_SITE = $(BR2_EXTERNAL_GALLA_PATH)/package/rgos/galla-gamemenu/src
GALLA_GAMEMENU_SITE_METHOD = local

define GALLA_GAMEMENU_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -O2 -Wall $(TARGET_LDFLAGS) \
		-o $(@D)/galla-gamemenu $(@D)/galla-gamemenu.c
endef

define GALLA_GAMEMENU_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/galla-gamemenu $(TARGET_DIR)/usr/bin/galla-gamemenu
endef

$(eval $(generic-package))
