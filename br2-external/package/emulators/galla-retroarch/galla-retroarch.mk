GALLA_RETROARCH_VERSION = v1.19.1
GALLA_RETROARCH_SITE = $(call github,libretro,RetroArch,$(GALLA_RETROARCH_VERSION))
GALLA_RETROARCH_LICENSE = GPL-3.0+
GALLA_RETROARCH_DEPENDENCIES = host-pkgconf alsa-lib libdrm zlib udev sdl2 \
	$(if $(BR2_PACKAGE_HAS_LIBEGL),libegl) \
	$(if $(BR2_PACKAGE_HAS_LIBGLES),libgles) \
	$(if $(BR2_PACKAGE_HAS_LIBGBM),libgbm)

GALLA_RETROARCH_PKG_CONFIG_ENV = \
	PKG_CONFIG="$(HOST_DIR)/bin/pkg-config" \
	PKG_CONFIG_PATH="" \
	PKG_CONFIG_SYSROOT_DIR="$(STAGING_DIR)" \
	PKG_CONFIG_LIBDIR="$(STAGING_DIR)/usr/lib/pkgconfig:$(STAGING_DIR)/usr/lib/aarch64-buildroot-linux-gnu/pkgconfig:$(STAGING_DIR)/usr/share/pkgconfig" \
	PKG_CONFIG_SYSTEM_LIBRARY_PATH="$(STAGING_DIR)/usr/lib:$(STAGING_DIR)/lib" \
	PKG_CONFIG_SYSTEM_INCLUDE_PATH="$(STAGING_DIR)/usr/include"

GALLA_RETROARCH_EGL_FLAGS = -DEGL_NO_X11 -DMESA_EGL_NO_X11_HEADERS
GALLA_RETROARCH_CPPFLAGS = -I$(STAGING_DIR)/usr/include
GALLA_RETROARCH_LDFLAGS = -L$(STAGING_DIR)/usr/lib -L$(STAGING_DIR)/lib

# RetroArch's configure/qb scripts hardcode host search paths such as
# -L/usr/lib64 and -I/usr/include. Buildroot's cross-compiler wrapper treats
# those as fatal ("unsafe header/library path used in cross-compilation"), which
# makes every qb header/lib probe fail (e.g. "EGL/eglext.h ... no").
# Strip them; the sysroot paths are passed explicitly via CPPFLAGS/LDFLAGS.
define GALLA_RETROARCH_STRIP_HOST_PATHS
	for f in $(@D)/configure $(@D)/qb/*.sh; do \
		[ -f "$$f" ] || continue; \
		sed -i -E 's#-[LI]/usr/(local/)?(lib64|lib|include)[^[:space:]"'"'"')]*##g; s#/usr/lib64##g' "$$f"; \
	done
endef
GALLA_RETROARCH_PRE_CONFIGURE_HOOKS += GALLA_RETROARCH_STRIP_HOST_PATHS

# RetroArch only makes stdin non-blocking when built with networking (command_stdin_new calls socket_nonblock under
# HAVE_NETWORKING), and this build is --disable-networking. read_stdin() is then a plain blocking read(), so with
# stdin_cmd_enable the main thread sits in read() on the empty ra.cmd FIFO before video ever starts: no frame is ever
# drawn and the game never launches (log stops at RETRO_ENVIRONMENT_SET_MINIMUM_AUDIO_LATENCY, thread wchan
# anon_pipe_read). Make fd 0 O_NONBLOCK unconditionally.
define GALLA_RETROARCH_NONBLOCK_STDIN
	sed -i -e '1i #include <fcntl.h>' \
		-e 's#^   command_stdin_t \*stdincmd;$$#&\n   fcntl(0, F_SETFL, fcntl(0, F_GETFL, 0) | O_NONBLOCK);#' \
		$(@D)/command.c
	grep -q 'F_SETFL, fcntl(0' $(@D)/command.c
endef
GALLA_RETROARCH_PRE_CONFIGURE_HOOKS += GALLA_RETROARCH_NONBLOCK_STDIN

# GLES3 support in the gl driver. Hardware-rendered cores (Mupen64Plus-Next, Flycast) request RETRO_HW_CONTEXT_OPENGLES3.
# Without HAVE_OPENGLES3 gl2.c is compiled as a plain GLES2 driver: it still hands out an ES 3.x context, but its shader
# chain / hw-render framebuffer handling (render target formats, VAO state) is the GLES2 one, so GLSL shaders did not
# show on those cores while software cores (Game Boy, SNES ...) were fine.
define GALLA_RETROARCH_CONFIGURE_CMDS
	cd $(@D) && $(TARGET_CONFIGURE_OPTS) \
		$(GALLA_RETROARCH_PKG_CONFIG_ENV) \
		BR_COMPILER_PARANOID_UNSAFE_PATH= \
		CPPFLAGS="$(GALLA_RETROARCH_CPPFLAGS)" \
		CFLAGS="$(TARGET_CFLAGS) -I$(STAGING_DIR)/usr/include $(GALLA_RETROARCH_EGL_FLAGS)" \
		CXXFLAGS="$(TARGET_CXXFLAGS) -I$(STAGING_DIR)/usr/include $(GALLA_RETROARCH_EGL_FLAGS)" \
		LDFLAGS="$(GALLA_RETROARCH_LDFLAGS)" \
		./configure \
		--prefix=/usr \
		--enable-kms --enable-egl --enable-opengles --enable-opengles3 --enable-opengles3_1 \
		--enable-alsa --enable-udev --enable-zlib \
		--disable-x11 --disable-wayland --disable-vulkan \
		--disable-pulse --disable-oss --disable-jack \
		--disable-qt --disable-sdl --enable-sdl2 \
		--disable-videocore \
		--disable-ffmpeg --disable-discord --disable-networking \
		|| { tail -n 60 $(@D)/config.log; exit 1; }
endef

define GALLA_RETROARCH_BUILD_CMDS
	$(TARGET_MAKE_ENV) \
		$(GALLA_RETROARCH_PKG_CONFIG_ENV) \
		BR_COMPILER_PARANOID_UNSAFE_PATH= \
		CPPFLAGS="$(GALLA_RETROARCH_CPPFLAGS)" \
		CFLAGS="$(TARGET_CFLAGS) -I$(STAGING_DIR)/usr/include $(GALLA_RETROARCH_EGL_FLAGS)" \
		CXXFLAGS="$(TARGET_CXXFLAGS) -I$(STAGING_DIR)/usr/include $(GALLA_RETROARCH_EGL_FLAGS)" \
		LDFLAGS="$(GALLA_RETROARCH_LDFLAGS)" \
		$(MAKE) -C $(@D) V=1
endef

define GALLA_RETROARCH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/retroarch $(TARGET_DIR)/usr/bin/retroarch
endef

$(eval $(generic-package))
