# SPDX-License-Identifier: MIT

SBOS_MANAGER_VERSION = 0.1.0-dev
SBOS_MANAGER_SITE = $(BR2_EXTERNAL_SBOS_PATH)/../../boot-manager
SBOS_MANAGER_SITE_METHOD = local
SBOS_MANAGER_LICENSE = MIT
SBOS_MANAGER_LICENSE_FILES = LICENSE
SBOS_MANAGER_DEPENDENCIES = util-linux dtc host-pkgconf

define SBOS_MANAGER_BUILD_CMDS
$(TARGET_MAKE_ENV) $(MAKE) $(TARGET_CONFIGURE_OPTS) \
-C $(@D) clean
$(TARGET_MAKE_ENV) $(MAKE) $(TARGET_CONFIGURE_OPTS) \
-C $(@D) all
endef

define SBOS_MANAGER_INSTALL_TARGET_CMDS
$(INSTALL) -D -m 0755 $(@D)/build/sbosctl \
$(TARGET_DIR)/usr/bin/sbosctl
endef

SBOS_MANAGER_INSTALL_STAGING = YES

define SBOS_MANAGER_INSTALL_STAGING_CMDS
	$(INSTALL) -D -m 0644 $(@D)/build/libsbos.a $(STAGING_DIR)/usr/lib/libsbos.a
	$(INSTALL) -D -m 0644 $(@D)/include/sbos.h $(STAGING_DIR)/usr/include/sbos/sbos.h
endef

$(eval $(generic-package))
