ESTUFA_DAEMON_VERSION = 1.0
ESTUFA_DAEMON_SITE = $(ESTUFA_DAEMON_PKGDIR)/src
ESTUFA_DAEMON_SITE_METHOD = local
 
define ESTUFA_DAEMON_BUILD_CMDS
	$(MAKE) $(TARGET_CONFIGURE_OPTS) -C $(@D) buildroot
endef
 
define ESTUFA_DAEMON_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/build/buildroot/estufa-daemon $(TARGET_DIR)/usr/bin/estufa-daemon
endef
 
define ESTUFA_DAEMON_INSTALL_INIT_SYSV
	$(INSTALL) -D -m 0755 $(ESTUFA_DAEMON_PKGDIR)/S99estufa $(TARGET_DIR)/etc/init.d/S99estufa
endef
 
$(eval $(generic-package))