GALLA_COREINST_VERSION = 1.0
GALLA_COREINST_SITE = $(BR2_EXTERNAL_GALLA_PATH)/package/galla/galla-coreinst/src
GALLA_COREINST_SITE_METHOD = local

define GALLA_COREINST_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/galla-coreinst $(TARGET_DIR)/usr/bin/galla-coreinst
	$(INSTALL) -D -m 0644 $(@D)/corelist.conf $(TARGET_DIR)/etc/galla/corelist.conf
endef

$(eval $(generic-package))
