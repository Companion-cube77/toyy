# SplashBox build.
#   make pc        native build for testing on a computer (needs SDL2 dev files)
#   make trimui    cross build for the Smart Pro (see README.md for toolchain options)
#   make package   cross build + SplashBox.zip ready to unpack onto the SD card root
SRC      := src/main_sdl.c src/game.c src/gfx.c src/powder.c src/powder_ui.c src/sim.c src/par.c
WARN     := -Wall -Wextra -Wno-unused-parameter
OPT      := -O3 -fno-math-errno -funroll-loops
CROSS    ?= aarch64-linux-gnu-
SDL_CFLAGS ?= $(shell sdl2-config --cflags 2>/dev/null || echo -I/usr/include/SDL2)
SDL_LIBS   ?= $(shell sdl2-config --libs 2>/dev/null || echo -lSDL2)
ARM_FLAGS  ?= -mcpu=cortex-a53

pc: splashbox-pc
splashbox-pc: $(SRC) src/*.h
	$(CC) $(OPT) $(WARN) $(SDL_CFLAGS) -o $@ $(SRC) $(SDL_LIBS) -lm -lpthread

trimui: build/splashbox
build/splashbox: $(SRC) src/*.h
	mkdir -p build
	$(CROSS)gcc $(OPT) $(WARN) $(ARM_FLAGS) $(SDL_CFLAGS) -o $@ $(SRC) $(SDL_LIBS) -lm -lpthread
	-$(CROSS)strip $@

package: build/splashbox
	rm -rf build/pkg && mkdir -p build/pkg/Apps/SplashBox build/pkg/Tools/tg5040/SplashBox.pak
	cp build/splashbox pkg/controls.cfg pkg/README.txt build/pkg/Apps/SplashBox/
	cp pkg/stock/launch.sh pkg/stock/config.json pkg/icon.png build/pkg/Apps/SplashBox/
	cp build/splashbox pkg/controls.cfg build/pkg/Tools/tg5040/SplashBox.pak/
	cp pkg/pak/launch.sh pkg/pak/pak.json build/pkg/Tools/tg5040/SplashBox.pak/
	chmod +x build/pkg/Apps/SplashBox/splashbox build/pkg/Apps/SplashBox/launch.sh \
	         build/pkg/Tools/tg5040/SplashBox.pak/splashbox build/pkg/Tools/tg5040/SplashBox.pak/launch.sh
	cd build/pkg && rm -f ../../SplashBox.zip && zip -qr ../../SplashBox.zip Apps Tools
	@echo "wrote SplashBox.zip"

clean:
	rm -rf build splashbox-pc SplashBox.zip
.PHONY: pc trimui package clean
