# SPDX-License-Identifier: GPL-3.0-or-later
# The sync code's tests and the VSH plugins' file reading tests, built with the PC's compiler:
#   make test
# The same on a big-endian CPU, like the PS3's, under qemu:
#   make test CROSS=powerpc64-linux-gnu- RUN=qemu-ppc64 JSON_C=<json-c built for it> \
#        MBEDTLS=<mbedTLS built for it>

CROSS	?=
RUN	?=
# Where json-c's and mbedTLS's include and lib directories are.
JSON_C	?= /usr
MBEDTLS	?= /usr

CXX	:= $(CROSS)g++
CC	:= $(CROSS)gcc
SHARED	:= sync/SyncState.cpp sync/SaveScanner.cpp sync/Sync.cpp sync/Tar.cpp sync/ParamSfo.cpp \
	   sync/CloudSaves.cpp sync/GameName.cpp sync/SaveArchives.cpp sync/SaveBrowser.cpp \
	   sync/ParamPfd.cpp sync/Resign.cpp sync/SaveProgress.cpp sync/SaveImport.cpp json/Json.cpp \
	   app/Files.cpp app/DebugLog.cpp app/CloudSaveText.cpp app/XRegistry.cpp app/XmbLists.cpp \
	   app/XmbPick.cpp app/LauncherSetup.cpp app/Notice.cpp app/SaveRegisterRequest.cpp \
	   app/CancelHintRequest.cpp net/HttpStatus.cpp drive/TrashAnswer.cpp
SOURCES	:= $(wildcard *.cpp) $(addprefix ../source/,$(SHARED))
# include/ goes first: its headers stand in for the console's.
CXXFLAGS	:= -std=c++17 -O1 -g -Wall -Wextra -Iinclude -I../source -I../shared -I$(JSON_C)/include \
	   -I$(MBEDTLS)/include
LDLIBS	:= -L$(JSON_C)/lib -ljson-c -L$(MBEDTLS)/lib -lmbedcrypto
# qemu runs a static program without the target's libraries.
ifneq ($(CROSS),)
LDFLAGS	:= -static
endif

# The plugins' C files under test. Their own vsh_types.h fits only the console's 32-bit pointers,
# and a file's own folder comes first for its includes, so they are built from a copy in
# plugin-src/ with plugin/vsh_types.h in its place; plugin/include/ stands in for the console's.
# The app's code is linked in too, for the tests of what the app writes and the plugins read, and
# the other way round.
PLUGIN_C	:= common/file_lines.c common/save_batch.c common/row_record.c common/owns_text.c \
	   common/heap_address.c common/batch_ended.c common/menu_target.c common/menu_rows.c \
	   common/xmb_view.c common/row_texts.c common/focus_settle.c launcher/source/row_index.c \
	   launcher/source/list_row_key.c common/local_saves.c common/destination.c \
	   common/made_rows.c common/row_time.c common/db_field.c menu/source/app_action.c menu/source/copy_conflict.c
PLUGIN_HEADERS	:= $(wildcard ../plugin/common/*.h) ../plugin/launcher/source/row_index.h \
	   ../plugin/launcher/source/list_row_key.h \
	   ../plugin/menu/source/app_action.h ../plugin/menu/source/copy_conflict.h \
	   ../shared/save_folder_name.h
PLUGIN_FLAGS	:= -O1 -g -Wall -Wextra -Iplugin/include -Iplugin-src
# The sanitizers need the PC's own libraries, which a static program under qemu has not.
ifeq ($(CROSS),)
PLUGIN_FLAGS	+= -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
endif

.PHONY: test clean

test: run-tests plugin-tests
	TZ=UTC $(RUN) ./run-tests
	TZ=UTC $(RUN) ./plugin-tests

run-tests: $(SOURCES) $(wildcard *.h ../source/*/*.h)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(SOURCES) $(LDLIBS) -o $@

plugin-tests: $(addprefix ../plugin/,$(PLUGIN_C)) $(PLUGIN_HEADERS) $(wildcard plugin/*) Check.cpp \
	      Check.h $(addprefix ../source/,$(SHARED)) $(wildcard ../source/*/*.h)
	rm -rf plugin-src
	mkdir plugin-src
	cp $(addprefix ../plugin/,$(PLUGIN_C)) $(PLUGIN_HEADERS) plugin-src/
	cp plugin/vsh_types.h plugin-src/
	cd plugin-src && $(CC) -std=gnu11 $(subst -I,-I../,$(PLUGIN_FLAGS)) -c *.c ../plugin/Stubs.c
	$(CXX) $(CXXFLAGS) $(PLUGIN_FLAGS) $(LDFLAGS) plugin/*.cpp Check.cpp plugin-src/*.o \
	       $(addprefix ../source/,$(SHARED)) $(LDLIBS) -o $@

clean:
	rm -rf run-tests plugin-tests plugin-src
