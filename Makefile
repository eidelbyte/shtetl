# shtetl: the portable build by default, for the mac and its tests;
# make freebsd is the FreeBSD build. Plain POSIX make, as zfs_rebase's
# is: no GNU-only functions, so bmake and gmake both work, and object
# lists are explicit on purpose.

CC ?= cc
# The base flags come from the environment where it has any, and the
# ones the code needs are appended, so a port's CFLAGS and LDFLAGS
# reach the build.
CFLAGS ?= -O2 -g
CFLAGS += -std=c99 -Wall -Wextra -Werror -Wcast-qual -Isrc
LDFLAGS ?=

# libzfs (plan 10): FreeBSD installs libzfs.h and libnvpair.h but not
# the OpenZFS headers they assume (sys/fs/zfs.h, libspl's Solaris
# types), so the FreeBSD layer takes them from a source tree, with the
# include set zfs_rebase's Makefile uses. Only src/fbsd gets them:
# libspl ships headers that would shadow FreeBSD's for everything else.
FREEBSD_SRC ?= /usr/src
ZFS_TOP = $(FREEBSD_SRC)/sys/contrib/openzfs
ZFS_CFLAGS = -I$(ZFS_TOP)/lib/libspl/include/os/freebsd \
	-I$(ZFS_TOP)/lib/libspl/include \
	-I$(ZFS_TOP)/include/os/freebsd -I$(ZFS_TOP)/include \
	-include $(ZFS_TOP)/include/os/freebsd/spl/sys/ccompile.h \
	-include $(FREEBSD_SRC)/sys/modules/zfs/zfs_config.h \
	-DNEED_SOLARIS_BOOLEAN -DHAVE_ISSETUGID -DHAVE_STRLCAT -DHAVE_STRLCPY
# libjail with them: the layer's host asks it whether a jail runs; and
# libefivar and libgeom, UEFI's device paths and partitions (t-loader).
ZFS_LIBS = -lzfs -lzfs_core -lnvpair -ljail -lefivar -lgeom

# libucl (docs/configuration.md 2). The FreeBSD build links the
# textproc/libucl port: base's copy is PRIVATELIB. The portable build
# compiles libucl from the source tree's contrib/libucl into build/ucl,
# so the mac needs no package and both builds run libucl's own code
# (on the mac, FREEBSD_SRC names a FreeBSD tree). UCL picks one by a
# computed macro name, so the file stays POSIX make. Only parse.o gets
# UCL_INC: the parse is the one module that knows the format. libucl
# is foreign code, compiled with its own flags (gnu99, as base builds
# it) and never with -Werror.
UCL_SRC = $(FREEBSD_SRC)/contrib/libucl
LOCALBASE = /usr/local
UCL = src
UCL_CFLAGS = -O2 -g -std=gnu99 -w -I$(UCL_SRC)/include -I$(UCL_SRC)/src \
	-I$(UCL_SRC)/uthash -I$(UCL_SRC)/klib
UCL_OBJS_src = $(BUILD)/ucl/ucl_emitter_streamline.o \
	$(BUILD)/ucl/ucl_emitter_utils.o $(BUILD)/ucl/ucl_emitter.o \
	$(BUILD)/ucl/ucl_hash.o $(BUILD)/ucl/ucl_msgpack.o \
	$(BUILD)/ucl/ucl_parser.o $(BUILD)/ucl/ucl_schema.o \
	$(BUILD)/ucl/ucl_sexp.o $(BUILD)/ucl/ucl_util.o
UCL_OBJS_port =
UCL_OBJS = $(UCL_OBJS_$(UCL))
UCL_INC_src = -I$(UCL_SRC)/include
UCL_INC_port = -I$(LOCALBASE)/include
UCL_INC = $(UCL_INC_$(UCL))
UCL_LIBS_src = -lm
UCL_LIBS_port = -L$(LOCALBASE)/lib -lucl
UCL_LIBS = $(UCL_LIBS_$(UCL))

# Which flavor build/ holds: the two share no objects, and asking for
# the other empties build/ first.
FLAVOR = portable
BUILD = build

# The language alone needs no ZFS, which is what lets docshow run the
# documentation's examples.
LANG_OBJS = $(BUILD)/err.o $(BUILD)/mem.o $(BUILD)/tree.o \
	$(BUILD)/parse.o $(BUILD)/lines.o $(BUILD)/root.o $(BUILD)/syntax.o \
	$(BUILD)/recipe.o \
	$(BUILD)/schema.o $(BUILD)/site.o $(BUILD)/cascade.o $(BUILD)/show.o \
	$(BUILD)/shake.o
CORE_OBJS = $(LANG_OBJS) $(BUILD)/spaces.o $(BUILD)/wire.o \
	$(BUILD)/daemon.o $(BUILD)/command.o $(BUILD)/foundation.o \
	$(BUILD)/job.o $(BUILD)/builder.o $(BUILD)/src.o $(BUILD)/roll.o \
	$(BUILD)/install.o $(BUILD)/commands.o $(BUILD)/beam.o \
	$(BUILD)/prune.o $(BUILD)/house.o $(BUILD)/jail.o \
	$(BUILD)/resolution.o $(BUILD)/trim.o $(BUILD)/notify.o \
	$(BUILD)/outer.o $(BUILD)/facts.o $(BUILD)/crontab.o \
	$(BUILD)/loader.o
# src/core/zfs.h has two implementations, picked at the link: the
# FreeBSD layer over libzfs, and tests/zfake.c for the tests. The mac
# has no ZFS to link a program against, so the portable flavor
# compiles the program's objects and links only the tests. So has
# src/core/rebase.h: zfs_rebase run, and tests/rbfake.c; and
# src/core/host.h: the host, and tests/hostfake.c.
ZFS_OBJS = $(BUILD)/fbsd_zfs.o $(BUILD)/fbsd_rebase.o $(BUILD)/fbsd_host.o
TEST_OBJS = $(BUILD)/zfake.o $(BUILD)/zcells.o $(BUILD)/rbfake.o \
	$(BUILD)/hostfake.o $(BUILD)/factread.o
SHTETL_OBJS = $(BUILD)/main.o $(CORE_OBJS)
# shtetl-tui (sprint 2): its pages, which the tests link too, and the
# program, which needs no ZFS and is linked in both flavors. FreeBSD
# names its wide-character curses ncursesw; the mac's ncurses is one.
TV_OBJS = $(BUILD)/tui_read.o $(BUILD)/tui_grid.o $(BUILD)/tui_page.o
TUI_OBJS = $(BUILD)/tui_main.o $(BUILD)/tui_screen.o $(TV_OBJS) \
	$(BUILD)/command.o $(BUILD)/wire.o $(BUILD)/err.o $(BUILD)/mem.o \
	$(BUILD)/tree.o
CURSES_LIBS_portable = -lncurses
CURSES_LIBS_freebsd = -lncursesw
CURSES_LIBS = $(CURSES_LIBS_$(FLAVOR))
TESTS = check_mem check_zfs check_spaces check_daemon check_foundation \
	check_parse check_lines check_recipe check_schema check_site check_cascade check_show \
	check_shake check_job check_src check_roll check_install check_beam \
	check_prune check_house check_jail check_hroll check_resolution \
	check_notify check_outer check_tui check_crontab check_loader

ALL_portable = $(SHTETL_OBJS) shtetl-tui
ALL_freebsd = shtetl shtetl-tui $(BUILD)/box_zcheck $(BUILD)/box_shake

all: flavor $(ALL_$(FLAVOR))

flavor:
	@mkdir -p $(BUILD)/ucl; \
	if [ "$$(cat $(BUILD)/.flavor 2>/dev/null)" != "$(FLAVOR)" ]; then \
	    rm -f $(BUILD)/*.o $(BUILD)/ucl/*.o $(BUILD)/check_* \
		$(BUILD)/box_* shtetl; \
	    echo "$(FLAVOR)" > $(BUILD)/.flavor; \
	fi

shtetl: $(SHTETL_OBJS) $(ZFS_OBJS) $(UCL_OBJS)
	$(CC) $(CFLAGS) -o $@ $(SHTETL_OBJS) $(ZFS_OBJS) $(UCL_OBJS) \
	    $(LDFLAGS) $(ZFS_LIBS) $(UCL_LIBS)

shtetl-tui: $(TUI_OBJS) $(UCL_OBJS)
	$(CC) $(CFLAGS) -o $@ $(TUI_OBJS) $(UCL_OBJS) $(LDFLAGS) \
	    $(UCL_LIBS) $(CURSES_LIBS)

# The TUI's objects: read.o the one that knows UCL, screen.o the one
# that knows a terminal.
$(BUILD)/tui_main.o: src/tui/main.c src/tui/screen.h src/tui/tui.h \
	src/core/daemon.h src/core/err.h src/core/mem.h src/core/zfs.h
	$(CC) $(CFLAGS) -c -o $@ src/tui/main.c
$(BUILD)/tui_screen.o: src/tui/screen.c src/tui/screen.h src/tui/tui.h
	$(CC) $(CFLAGS) -c -o $@ src/tui/screen.c
$(BUILD)/tui_read.o: src/tui/read.c src/tui/tui.h src/core/mem.h
	$(CC) $(CFLAGS) $(UCL_INC) -c -o $@ src/tui/read.c
$(BUILD)/tui_grid.o: src/tui/grid.c src/tui/tui.h src/core/mem.h
	$(CC) $(CFLAGS) -c -o $@ src/tui/grid.c
$(BUILD)/tui_page.o: src/tui/page.c src/tui/tui.h src/core/mem.h
	$(CC) $(CFLAGS) -c -o $@ src/tui/page.c

# tests/box/run.sh's program: family Z against libzfs.
$(BUILD)/box_zcheck: tests/box/zcheck.c $(BUILD)/zcells.o $(CORE_OBJS) \
	$(ZFS_OBJS) $(UCL_OBJS)
	$(CC) $(CFLAGS) -Itests -o $@ tests/box/zcheck.c $(BUILD)/zcells.o \
	    $(CORE_OBJS) $(ZFS_OBJS) $(UCL_OBJS) $(LDFLAGS) $(ZFS_LIBS) \
	    $(UCL_LIBS)

# tests/box/run.sh's program: family I, schg and .zfs, as root on ZFS.
$(BUILD)/box_shake: tests/box/shake.c $(LANG_OBJS) $(UCL_OBJS)
	$(CC) $(CFLAGS) -o $@ tests/box/shake.c $(LANG_OBJS) $(UCL_OBJS) \
	    $(LDFLAGS) $(UCL_LIBS)

freebsd:
	$(MAKE) FLAVOR=freebsd UCL=port all

check-freebsd:
	$(MAKE) FLAVOR=freebsd UCL=port check

$(BUILD)/main.o: src/main.c src/core/daemon.h src/core/err.h \
	src/core/zfs.h
	$(CC) $(CFLAGS) -c -o $@ src/main.c
$(BUILD)/wire.o: src/core/wire.c src/core/wire.h src/core/mem.h
	$(CC) $(CFLAGS) -c -o $@ src/core/wire.c
$(BUILD)/daemon.o: src/core/daemon.c src/core/daemon.h src/core/beam.h \
	src/core/builder.h \
	src/core/err.h src/core/facts.h src/core/foundation.h \
	src/core/host.h src/core/house.h src/core/job.h src/core/loader.h \
	src/core/mem.h src/core/outer.h src/core/prune.h src/core/roll.h \
	src/core/schema.h src/core/show.h src/core/site.h \
	src/core/spaces.h src/core/syntax.h \
	src/core/wire.h src/core/zfs.h
	$(CC) $(CFLAGS) -c -o $@ src/core/daemon.c
# The facts (sprint 2, t-facts) are the second module that knows UCL:
# they write it, as the parse reads it.
$(BUILD)/facts.o: src/core/facts.c src/core/facts.h src/core/beam.h \
	src/core/builder.h src/core/crontab.h src/core/err.h \
	src/core/foundation.h src/core/host.h src/core/house.h \
	src/core/mem.h src/core/recipe.h src/core/roll.h src/core/root.h \
	src/core/schema.h src/core/site.h src/core/spaces.h \
	src/core/syntax.h src/core/tree.h src/core/zfs.h
	$(CC) $(CFLAGS) $(UCL_INC) -c -o $@ src/core/facts.c
$(BUILD)/roll.o: src/core/roll.c src/core/roll.h src/core/builder.h \
	src/core/commands.h src/core/err.h src/core/foundation.h \
	src/core/install.h src/core/jail.h src/core/job.h src/core/mem.h \
	src/core/notify.h src/core/recipe.h src/core/root.h src/core/shake.h \
	src/core/site.h src/core/src.h src/core/syntax.h src/core/tree.h \
	src/core/wire.h src/core/zfs.h
	$(CC) $(CFLAGS) -c -o $@ src/core/roll.c
$(BUILD)/commands.o: src/core/commands.c src/core/commands.h src/core/err.h \
	src/core/jail.h src/core/job.h src/core/mem.h src/core/recipe.h \
	src/core/root.h src/core/schema.h src/core/shake.h src/core/syntax.h \
	src/core/tree.h src/core/wire.h
	$(CC) $(CFLAGS) -c -o $@ src/core/commands.c
$(BUILD)/install.o: src/core/install.c src/core/install.h src/core/err.h \
	src/core/job.h src/core/mem.h src/core/recipe.h src/core/root.h \
	src/core/schema.h src/core/syntax.h src/core/tree.h src/core/wire.h
	$(CC) $(CFLAGS) -c -o $@ src/core/install.c
$(BUILD)/job.o: src/core/job.c src/core/job.h src/core/err.h \
	src/core/mem.h src/core/wire.h
	$(CC) $(CFLAGS) -c -o $@ src/core/job.c
$(BUILD)/beam.o: src/core/beam.c src/core/beam.h src/core/err.h \
	src/core/job.h src/core/mem.h src/core/wire.h src/core/zfs.h
	$(CC) $(CFLAGS) -c -o $@ src/core/beam.c
$(BUILD)/house.o: src/core/house.c src/core/house.h src/core/commands.h \
	src/core/err.h src/core/host.h src/core/jail.h src/core/job.h \
	src/core/loader.h src/core/mem.h src/core/notify.h src/core/outer.h \
	src/core/rebase.h src/core/recipe.h src/core/resolution.h \
	src/core/schema.h src/core/shake.h src/core/site.h src/core/syntax.h \
	src/core/tree.h src/core/trim.h src/core/wire.h src/core/zfs.h
	$(CC) $(CFLAGS) -c -o $@ src/core/house.c
$(BUILD)/jail.o: src/core/jail.c src/core/jail.h src/core/err.h \
	src/core/job.h src/core/shake.h src/core/tree.h src/core/wire.h
	$(CC) $(CFLAGS) -c -o $@ src/core/jail.c
$(BUILD)/resolution.o: src/core/resolution.c src/core/resolution.h \
	src/core/err.h src/core/mem.h
	$(CC) $(CFLAGS) -c -o $@ src/core/resolution.c
$(BUILD)/prune.o: src/core/prune.c src/core/prune.h src/core/err.h \
	src/core/mem.h src/core/trim.h src/core/zfs.h
	$(CC) $(CFLAGS) -c -o $@ src/core/prune.c
$(BUILD)/trim.o: src/core/trim.c src/core/trim.h src/core/err.h \
	src/core/mem.h src/core/zfs.h
	$(CC) $(CFLAGS) -c -o $@ src/core/trim.c
$(BUILD)/notify.o: src/core/notify.c src/core/notify.h src/core/err.h \
	src/core/job.h src/core/mem.h src/core/root.h src/core/site.h
	$(CC) $(CFLAGS) -c -o $@ src/core/notify.c
$(BUILD)/outer.o: src/core/outer.c src/core/outer.h src/core/err.h \
	src/core/host.h src/core/mem.h src/core/zfs.h
	$(CC) $(CFLAGS) -c -o $@ src/core/outer.c
$(BUILD)/loader.o: src/core/loader.c src/core/loader.h src/core/err.h \
	src/core/host.h src/core/mem.h
	$(CC) $(CFLAGS) -c -o $@ src/core/loader.c
$(BUILD)/crontab.o: src/core/crontab.c src/core/crontab.h src/core/err.h
	$(CC) $(CFLAGS) -c -o $@ src/core/crontab.c
$(BUILD)/builder.o: src/core/builder.c src/core/builder.h src/core/mem.h
	$(CC) $(CFLAGS) -c -o $@ src/core/builder.c
$(BUILD)/src.o: src/core/src.c src/core/src.h src/core/err.h src/core/job.h \
	src/core/mem.h src/core/recipe.h src/core/root.h src/core/schema.h \
	src/core/site.h src/core/syntax.h src/core/tree.h src/core/wire.h
	$(CC) $(CFLAGS) -c -o $@ src/core/src.c
$(BUILD)/foundation.o: src/core/foundation.c src/core/foundation.h \
	src/core/err.h src/core/mem.h src/core/roll.h src/core/zfs.h
	$(CC) $(CFLAGS) -c -o $@ src/core/foundation.c
$(BUILD)/command.o: src/core/command.c src/core/daemon.h \
	src/core/err.h src/core/wire.h
	$(CC) $(CFLAGS) -c -o $@ src/core/command.c
$(BUILD)/err.o: src/core/err.c src/core/err.h
	$(CC) $(CFLAGS) -c -o $@ src/core/err.c
$(BUILD)/mem.o: src/core/mem.c src/core/mem.h
	$(CC) $(CFLAGS) -c -o $@ src/core/mem.c
$(BUILD)/spaces.o: src/core/spaces.c src/core/spaces.h src/core/err.h \
	src/core/mem.h src/core/zfs.h
	$(CC) $(CFLAGS) -c -o $@ src/core/spaces.c
$(BUILD)/fbsd_zfs.o: src/fbsd/zfs.c src/core/zfs.h src/core/err.h \
	src/core/mem.h
	$(CC) $(CFLAGS) $(ZFS_CFLAGS) -c -o $@ src/fbsd/zfs.c
$(BUILD)/zfake.o: tests/zfake.c tests/zfake.h src/core/zfs.h \
	src/core/err.h
	$(CC) $(CFLAGS) -c -o $@ tests/zfake.c
$(BUILD)/fbsd_rebase.o: src/fbsd/rebase.c src/core/rebase.h \
	src/core/job.h src/core/mem.h
	$(CC) $(CFLAGS) -c -o $@ src/fbsd/rebase.c
$(BUILD)/fbsd_host.o: src/fbsd/host.c src/core/host.h src/core/err.h
	$(CC) $(CFLAGS) -c -o $@ src/fbsd/host.c
$(BUILD)/hostfake.o: tests/hostfake.c src/core/host.h src/core/err.h
	$(CC) $(CFLAGS) -c -o $@ tests/hostfake.c
$(BUILD)/factread.o: tests/factread.c tests/factread.h \
	src/core/facts.h src/core/beam.h src/core/foundation.h \
	src/core/house.h src/core/mem.h src/core/zfs.h
	$(CC) $(CFLAGS) $(UCL_INC) -c -o $@ tests/factread.c
$(BUILD)/rbfake.o: tests/rbfake.c tests/rbfake.h src/core/rebase.h \
	src/core/err.h src/core/job.h src/core/mem.h src/core/zfs.h
	$(CC) $(CFLAGS) -Itests -c -o $@ tests/rbfake.c
$(BUILD)/zcells.o: tests/zcells.c tests/zcells.h src/core/zfs.h \
	src/core/err.h
	$(CC) $(CFLAGS) -c -o $@ tests/zcells.c
$(BUILD)/tree.o: src/core/tree.c src/core/tree.h src/core/mem.h
	$(CC) $(CFLAGS) -c -o $@ src/core/tree.c
$(BUILD)/recipe.o: src/core/recipe.c src/core/recipe.h src/core/err.h \
	src/core/lines.h src/core/mem.h src/core/root.h src/core/schema.h \
	src/core/shake.h src/core/syntax.h src/core/tree.h
	$(CC) $(CFLAGS) -c -o $@ src/core/recipe.c
$(BUILD)/lines.o: src/core/lines.c src/core/lines.h src/core/err.h \
	src/core/mem.h src/core/tree.h
	$(CC) $(CFLAGS) -c -o $@ src/core/lines.c
$(BUILD)/parse.o: src/core/parse.c src/core/parse.h src/core/err.h \
	src/core/lines.h \
	src/core/mem.h src/core/tree.h
	$(CC) $(CFLAGS) $(UCL_INC) -c -o $@ src/core/parse.c
$(BUILD)/root.o: src/core/root.c src/core/root.h src/core/err.h \
	src/core/mem.h src/core/parse.h src/core/tree.h
	$(CC) $(CFLAGS) -c -o $@ src/core/root.c
$(BUILD)/syntax.o: src/core/syntax.c src/core/syntax.h
	$(CC) $(CFLAGS) -c -o $@ src/core/syntax.c
$(BUILD)/schema.o: src/core/schema.c src/core/schema.h src/core/err.h \
	src/core/site.h src/core/syntax.h src/core/tree.h
	$(CC) $(CFLAGS) -c -o $@ src/core/schema.c
$(BUILD)/site.o: src/core/site.c src/core/site.h src/core/err.h \
	src/core/parse.h src/core/root.h src/core/schema.h src/core/syntax.h \
	src/core/tree.h
	$(CC) $(CFLAGS) -c -o $@ src/core/site.c
$(BUILD)/cascade.o: src/core/cascade.c src/core/cascade.h src/core/err.h \
	src/core/mem.h src/core/parse.h src/core/root.h src/core/schema.h \
	src/core/site.h src/core/syntax.h src/core/tree.h
	$(CC) $(CFLAGS) -c -o $@ src/core/cascade.c
$(BUILD)/shake.o: src/core/shake.c src/core/shake.h src/core/err.h \
	src/core/parse.h src/core/tree.h
	$(CC) $(CFLAGS) -c -o $@ src/core/shake.c
$(BUILD)/show.o: src/core/show.c src/core/show.h src/core/cascade.h \
	src/core/schema.h src/core/site.h src/core/tree.h
	$(CC) $(CFLAGS) -c -o $@ src/core/show.c

# libucl's objects name no source as a prerequisite, so that a missing
# tree gets UCL_CHECK's words rather than make's; make clean rebuilds
# them.
UCL_CHECK = @test -f $(UCL_SRC)/src/ucl_parser.c || { \
	echo "no libucl source in $(UCL_SRC): make FREEBSD_SRC=<a FreeBSD"; \
	echo "src tree>, or UCL=port to link the textproc/libucl port"; \
	exit 1; }
$(BUILD)/ucl/ucl_emitter_streamline.o:
	$(UCL_CHECK)
	$(CC) $(UCL_CFLAGS) -c -o $@ $(UCL_SRC)/src/ucl_emitter_streamline.c
$(BUILD)/ucl/ucl_emitter_utils.o:
	$(UCL_CHECK)
	$(CC) $(UCL_CFLAGS) -c -o $@ $(UCL_SRC)/src/ucl_emitter_utils.c
$(BUILD)/ucl/ucl_emitter.o:
	$(UCL_CHECK)
	$(CC) $(UCL_CFLAGS) -c -o $@ $(UCL_SRC)/src/ucl_emitter.c
$(BUILD)/ucl/ucl_hash.o:
	$(UCL_CHECK)
	$(CC) $(UCL_CFLAGS) -c -o $@ $(UCL_SRC)/src/ucl_hash.c
$(BUILD)/ucl/ucl_msgpack.o:
	$(UCL_CHECK)
	$(CC) $(UCL_CFLAGS) -c -o $@ $(UCL_SRC)/src/ucl_msgpack.c
$(BUILD)/ucl/ucl_parser.o:
	$(UCL_CHECK)
	$(CC) $(UCL_CFLAGS) -c -o $@ $(UCL_SRC)/src/ucl_parser.c
$(BUILD)/ucl/ucl_schema.o:
	$(UCL_CHECK)
	$(CC) $(UCL_CFLAGS) -c -o $@ $(UCL_SRC)/src/ucl_schema.c
$(BUILD)/ucl/ucl_sexp.o:
	$(UCL_CHECK)
	$(CC) $(UCL_CFLAGS) -c -o $@ $(UCL_SRC)/src/ucl_sexp.c
$(BUILD)/ucl/ucl_util.o:
	$(UCL_CHECK)
	$(CC) $(UCL_CFLAGS) -c -o $@ $(UCL_SRC)/src/ucl_util.c

# make check: each tests/check_*.c linked against the core and the
# fake, and run; then the examples of docs/configuration.md
# (tools/doccheck.py; skipped, and said so, where there is no python3).
check: unit doc

unit: flavor $(CORE_OBJS) $(TEST_OBJS) $(TV_OBJS) $(UCL_OBJS)
	@for t in $(TESTS); do \
	    $(CC) $(CFLAGS) -Itests -o $(BUILD)/$$t tests/$$t.c \
		$(CORE_OBJS) $(TEST_OBJS) $(TV_OBJS) $(UCL_OBJS) $(LDFLAGS) \
		$(UCL_LIBS) || exit 1; \
	    ./$(BUILD)/$$t || { echo "FAIL $$t"; exit 1; }; \
	    echo "ok   $$t"; \
	done

$(BUILD)/docshow: tests/docshow.c $(LANG_OBJS) $(UCL_OBJS)
	$(CC) $(CFLAGS) -o $@ tests/docshow.c $(LANG_OBJS) $(UCL_OBJS) \
	    $(LDFLAGS) $(UCL_LIBS)

doc: flavor $(BUILD)/docshow
	@if command -v python3 >/dev/null 2>&1; then \
	    python3 tools/doccheck.py docs/configuration.md \
		$(BUILD)/docshow; \
	else \
	    echo "doc: no python3: docs/configuration.md not checked"; \
	fi

# The program in sbin, since the daemon runs as root, and its rc
# script; build the freebsd flavor first.
PREFIX ?= /usr/local
install:
	install -d $(DESTDIR)$(PREFIX)/sbin $(DESTDIR)$(PREFIX)/etc/rc.d
	install -m 0555 shtetl $(DESTDIR)$(PREFIX)/sbin/shtetl
	install -m 0555 shtetl-tui $(DESTDIR)$(PREFIX)/sbin/shtetl-tui
	install -m 0555 etc/rc.d/shtetl $(DESTDIR)$(PREFIX)/etc/rc.d/shtetl

gate:
	sh tools/gate.sh

# The FreeBSD sources compiled for FreeBSD on a machine that is not:
# a syntax check against a FreeBSD tree's headers, not a build.
xcheck:
	sh tools/xcheck-freebsd.sh

clean:
	rm -rf $(BUILD) shtetl shtetl-tui

.PHONY: all flavor freebsd check-freebsd check unit doc install gate xcheck \
	clean
