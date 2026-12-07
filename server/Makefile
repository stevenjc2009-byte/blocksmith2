# mp-: bs2server (the dedicated server) and bsbot (PC test players), with
# a plain C compiler: no devkitPro. On the server box:  make -C server
# The game's own files come from the top Makefile's CORE_SOURCES, so the
# server runs the very same world code as the 3DS.

CC	?=	cc
OUT	:=	build
TOP	:=	..
# seedqr_read.c reads a QR from the camera through lib/quirc: the server has
# no camera and nothing on it calls the reader, so it is left out.
CORE	:=	$(filter-out source/seedqr_read.c,$(filter source/%.c,$(shell sed -n '/^CORE_SOURCES/,/[^\\]$$/p' $(TOP)/Makefile)))
VER	:=	$(shell awk '/^VERSION_(MAJOR|MINOR|MICRO)[ \t]*:=/{printf "-D%s=%s ", $$1, $$3}' $(TOP)/Makefile)
SRV	:=	$(wildcard srv_*.c) sock.c server_admin.c
FLAGS	:=	-std=c11 -O2 -Wall -Wextra -Werror -I$(TOP)/include -I. $(VER)

ifneq ($(OS)$(findstring MINGW,$(shell uname -s))$(findstring MSYS,$(shell uname -s)),)
EXE	:=	.exe
LIBS	:=	-lws2_32 -lm
else
EXE	:=
LIBS	:=	-lm
endif

CORE_OBJ	:=	$(patsubst source/%.c,$(OUT)/core/%.o,$(CORE))

.PHONY: all clean

all: $(OUT)/bs2server$(EXE) $(OUT)/bsbot$(EXE)

$(OUT)/core/%.o: $(TOP)/source/%.c $(wildcard $(TOP)/include/*.h)
	@mkdir -p $(OUT)/core
	$(CC) $(FLAGS) -c $< -o $@

$(OUT)/bs2server$(EXE): server_main.c $(SRV) $(CORE_OBJ) $(wildcard *.h) $(wildcard $(TOP)/include/*.h)
	@mkdir -p $(OUT)
	$(CC) $(FLAGS) server_main.c $(SRV) $(CORE_OBJ) -o $@ $(LIBS)

$(OUT)/bsbot$(EXE): bsbot.c bsbot_play.c bsbot_rift.c bsbot_more.c sock.c $(CORE_OBJ) $(wildcard *.h) $(wildcard $(TOP)/include/*.h)
	@mkdir -p $(OUT)
	$(CC) $(FLAGS) bsbot.c bsbot_play.c bsbot_rift.c bsbot_more.c sock.c $(CORE_OBJ) -o $@ $(LIBS)

clean:
	rm -rf $(OUT)
