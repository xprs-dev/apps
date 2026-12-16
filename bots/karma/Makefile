# Karma, the official XPRS network bot: a bot.h script (README in karma.c).
# make WASI_SDK_PATH=~/wasi-sdk  ->  karma.wasm, installed on a server with
#   xprs-server bot module <CALL> karma.wasm
WASI_SDK_PATH ?= $(HOME)/wasi-sdk
CC := $(WASI_SDK_PATH)/bin/clang
comma := ,
EXPORTS := module_init module_tick module_handle_event module_destroy module_tick_interval_ms

karma.wasm: karma.c ../../sdk/bot.h
	$(CC) --target=wasm32-wasi -O2 -I../../hal -Wall -Wextra -Werror -Wno-unused-function \
	  -fno-exceptions -DNDEBUG -Wl,--no-entry $(foreach e,$(EXPORTS),-Wl$(comma)--export=$(e)) \
	  -Wl,--allow-undefined -o $@ karma.c

clean:
	rm -f karma.wasm
