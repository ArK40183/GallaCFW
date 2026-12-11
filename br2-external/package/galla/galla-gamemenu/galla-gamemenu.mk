GALLA_GAMEMENU_VERSION = 1.2
GALLA_GAMEMENU_SITE = $(BR2_EXTERNAL_GALLA_PATH)/package/galla/galla-gamemenu/src
GALLA_GAMEMENU_SITE_METHOD = local
GALLA_GAMEMENU_DEPENDENCIES = zlib

# the panel uses the launcher's pixel font: take the one generated for galla-ui so the two never drift apart
define GALLA_GAMEMENU_COPY_FONT
	cp $(BR2_EXTERNAL_GALLA_PATH)/package/galla/galla-ui/src/galla-pixel.h $(@D)/galla-pixel.h
endef
GALLA_GAMEMENU_POST_RSYNC_HOOKS += GALLA_GAMEMENU_COPY_FONT

define GALLA_GAMEMENU_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -O2 -Wall $(TARGET_LDFLAGS) \
		-o $(@D)/galla-gamemenu $(@D)/galla-gamemenu.c -lz -lm
endef

define GALLA_GAMEMENU_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/galla-gamemenu $(TARGET_DIR)/usr/bin/galla-gamemenu
endef

$(eval $(generic-package))
