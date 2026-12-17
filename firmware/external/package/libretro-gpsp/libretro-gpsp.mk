################################################################################
#
# libretro-gpsp: Game Boy Advance core for picoarch
#
################################################################################

# Revision matching the picoarch patches (last changed 2021-11-28).
LIBRETRO_GPSP_VERSION = bc0a3cf2c182b7f60c80464309a791377bef5af3
LIBRETRO_GPSP_SITE = https://github.com/libretro/gpsp.git
LIBRETRO_GPSP_SITE_METHOD = git
LIBRETRO_GPSP_LICENSE = GPL-2.0
LIBRETRO_GPSP_LICENSE_FILES = COPYING

define LIBRETRO_GPSP_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) \
		platform=unix-armv7-hardfloat-neon \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_GPSP_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/gpsp_libretro.so $(TARGET_DIR)/usr/games/gpsp_libretro.so
endef

$(eval $(generic-package))
