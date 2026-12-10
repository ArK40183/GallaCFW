GALLA_UI_VERSION = 2.0
GALLA_UI_SITE = $(BR2_EXTERNAL_GALLA_PATH)/package/rgos/galla-ui/src
GALLA_UI_SITE_METHOD = local
GALLA_UI_DEPENDENCIES = sdl2 sdl2_image

define GALLA_UI_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -O2 -ffunction-sections -fdata-sections $$($(STAGING_DIR)/usr/bin/sdl2-config --cflags) \
		$(if $(GALLA_VERSION),-DGALLA_VERSION='"$(GALLA_VERSION)"') \
		-o $(@D)/galla-ui $(@D)/galla-ui.c \
		$$($(STAGING_DIR)/usr/bin/sdl2-config --libs) -lSDL2_image -lm -Wl,--gc-sections $(TARGET_LDFLAGS)
endef

define GALLA_UI_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/galla-ui $(TARGET_DIR)/usr/bin/galla-ui
endef

$(eval $(generic-package))
