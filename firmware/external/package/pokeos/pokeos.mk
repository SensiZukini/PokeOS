################################################################################
#
# pokeos
#
################################################################################

POKEOS_VERSION = local
POKEOS_SITE = $(BR2_EXTERNAL_POKEOS_PATH)/../..
POKEOS_SITE_METHOD = local
POKEOS_LICENSE = PokeOS (license pending, see LICENSE), BSD-2-Clause (Spleen fonts), BSD-3-Clause (PokeAPI-derived names)
POKEOS_LICENSE_FILES = LICENSE LICENSES/Spleen-BSD-2-Clause.txt LICENSES/PokeAPI-BSD-3-Clause.txt LICENSES/Shinonome-PublicDomain.txt
POKEOS_DEPENDENCIES = sdl

# Excluded from the rsync of the local source tree.
POKEOS_OVERRIDE_SRCDIR_RSYNC_EXCLUSIONS = --exclude build --exclude docs --exclude firmware/work --exclude .git --exclude assets/sprites/cache

define POKEOS_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) \
		CROSS=$(TARGET_CROSS) SYSROOT=$(STAGING_DIR) \
		ARM_BUILD=build/arm build/arm/pokeos build/arm/pokecore-cli
endef

define POKEOS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/build/arm/pokeos $(TARGET_DIR)/usr/bin/pokeos
	$(INSTALL) -D -m 0755 $(@D)/build/arm/pokecore-cli $(TARGET_DIR)/usr/bin/pokecore-cli
	$(INSTALL) -D -m 0755 $(POKEOS_PKGDIR)/files/pokeos-session $(TARGET_DIR)/usr/bin/pokeos-session
	$(INSTALL) -d -m 0755 $(TARGET_DIR)/usr/share/pokeos/LICENSES
	cp -f $(@D)/LICENSE $(@D)/LICENSES/* $(TARGET_DIR)/usr/share/pokeos/LICENSES/
	# Sprite pack from tools/fetch_sprites.py (personal builds; never in git).
	if [ -f $(@D)/assets/sprites/pokeos-sprites.pak ]; then \
		$(INSTALL) -D -m 0644 $(@D)/assets/sprites/pokeos-sprites.pak $(TARGET_DIR)/usr/share/pokeos/sprites.pak; \
	else \
		rm -f $(TARGET_DIR)/usr/share/pokeos/sprites.pak; \
		echo "pokeos: no sprite pack (run tools/fetch_sprites.py); placeholders will be shown"; \
	fi
endef

$(eval $(generic-package))
