# Karma, the official XPRS network bot: a bot.h script (README in karma.c).
# make WASI_SDK_PATH=~/wasi-sdk  ->  karma.wasm, installed on a server with
#   xprs-server bot module <CALL> karma.wasm
# Building needs python3 with Pillow (the banner glyphs, banner/gen_assets.py).
WASI_SDK_PATH ?= $(HOME)/wasi-sdk
CC := $(WASI_SDK_PATH)/bin/clang
comma := ,
EXPORTS := module_init module_tick module_handle_event module_destroy module_tick_interval_ms
BASE := --target=wasm32-wasi -O2 -I../../hal -fno-exceptions -DNDEBUG
STRICT := -Wall -Wextra -Werror -Wno-unused-function

karma.wasm: karma.o banner.o stb_impl.o
	$(CC) --target=wasm32-wasi -O2 -Wl,--no-entry $(foreach e,$(EXPORTS),-Wl$(comma)--export=$(e)) \
	  -Wl,--allow-undefined -o $@ $^

lang.h: lang/gen_lang.py lang/*.json
	python3 lang/gen_lang.py > $@

banner_assets.h: banner/gen_assets.py banner/*.png banner/*.ttf
	python3 banner/gen_assets.py > $@

karma.o: karma.c bridge.h games.h ../../sdk/bot.h banner/banner.h lang.h
	$(CC) $(BASE) $(STRICT) -c -o $@ karma.c

banner.o: banner/banner.c banner/banner.h banner_assets.h
	$(CC) $(BASE) $(STRICT) -c -o $@ banner/banner.c

stb_impl.o: banner/stb_impl.c vendor/stb_image.h vendor/stb_image_write.h
	$(CC) $(BASE) -w -c -o $@ banner/stb_impl.c

clean:
	rm -f karma.wasm *.o lang.h banner_assets.h
