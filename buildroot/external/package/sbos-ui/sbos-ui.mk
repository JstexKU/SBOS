# SPDX-License-Identifier: MIT

SBOS_UI_VERSION = 0.1.0-dev
SBOS_UI_SITE = $(BR2_EXTERNAL_SBOS_PATH)/../../boot-ui
SBOS_UI_SITE_METHOD = local
SBOS_UI_LICENSE = MIT
SBOS_UI_LICENSE_FILES = LICENSE
SBOS_UI_DEPENDENCIES = sbos-manager sbos-lvgl host-pkgconf

define SBOS_UI_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) $(TARGET_CONFIGURE_OPTS) -C $(@D) clean
	$(TARGET_MAKE_ENV) $(MAKE) $(TARGET_CONFIGURE_OPTS) -C $(@D) all
endef

define SBOS_UI_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/build/sbos-ui $(TARGET_DIR)/usr/bin/sbos-ui
endef

$(eval $(generic-package))
