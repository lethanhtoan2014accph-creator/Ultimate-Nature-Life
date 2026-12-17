BLOCKSDS	?= /opt/blocksds/core
BLOCKSDSEXT	?= /opt/blocksds/external

NAME		:= UltimateNatureLife
GAME_TITLE	:= Ultimate Nature Life
GAME_SUBTITLE1	:= Terrarium Bonsai Aquarium
GAME_AUTHOR	:= Homebrew

SOURCEDIRS	:= source
INCLUDEDIRS	:= source
AUDIODIRS	:= audio
NITROFATDIR	:= nitrofs
LIBS		:= -lmm9 -lnds9
LIBDIRS		:= $(BLOCKSDS)/libs/maxmod $(BLOCKSDS)/libs/libnds

include $(BLOCKSDS)/sys/default_makefiles/rom_arm9only/Makefile
