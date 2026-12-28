# tests/box/tui.sh -- t-box (sprint 2, plan 7): shtetl-tui on the box,
# the last stage of tests/box/build.sh, which sources this file. The
# daemon is up on s2box: box idle, s2web, s2app and s2php active, s2php
# requiring s2app's www. The TUI runs as the person runs it, in a window
# of the run's own tmux server, under a shell that says the terminal's
# modes (stty -g) before and after it and its exit status; keys are sent
# to it and the window read, its attributes too. The cells of
# tests/MATRIX.md: where it cannot start (TV20); started and quit
# (TV19); each page against the machine (TV67), the run's pool past 80
# percent on page 3 (TV52); three terminals' colors
# (TV25); UTF-8 and the C locale, enter and esc (TV37); resized (TV21),
# signalled (TV22), hung up (TV24), and the daemon stopped and started
# under it (TV23); backspace and a paste in page 2's add box (TV49); a
# save, a refusal and a freeze (TA9); s2app updated through the picker
# onto a version of box that conflicts with it again (TA15), and the
# graphs and SEEN BY of s2php's view of its www (TV66); C-c at the
# picker (HO4); and on page 2, show, s2tui created, a repository added
# and one refused (TA22). The repository goes last: the next foundation
# build would clone it.

TUI=/usr/local/sbin/shtetl-tui
ESC=$(printf '\033')
TEE=$(printf '\342\224\234')
DIAMOND=$(printf '\342\227\206')
FULL=$(printf '\342\226\210')

# shtetl-tui in the window tui, W by H, run by env(1) with ENV, or
# with LC_ALL=C.UTF-8 where none is given; the shell around it says
# the terminal's modes before and after it, and its exit status. Its
# trap keeps it through a C-c, which the TUI takes by default.
tui_up() {	# W H [ENV...]
	_w=$1
	_h=$2
	shift 2
	_c='trap : INT; echo modes $(stty -g); env '"${*:-LC_ALL=C.UTF-8}"
	_c="$_c $TUI"'; echo tui-exit $?; echo modes $(stty -g); sleep 3600'
	tm kill-session -t tui >/dev/null 2>&1
	tm new-session -d -s tui -x "$_w" -y "$_h" sh -c "$_c"
}

# The window's rows, their wrapped lines joined, the spaces at their
# ends cut; winall from 200 lines of its history on.
win() { tm capture-pane -p -J -t tui | sed 's/  *$//'; }
winall() { tm capture-pane -p -J -S -200 -t tui | sed 's/  *$//'; }

# yes once a row of the window matches PATTERN, within N seconds (10);
# else no, and 1.
seen() {	# PATTERN [N]
	_i=$((${2:-10} * 4))
	while [ $_i -gt 0 ]; do
		if win | grep -q -e "$1"; then
			echo yes
			return 0
		fi
		sleep 0.25
		_i=$((_i - 1))
	done
	echo no
	return 1
}

# The TUI's end, within N seconds (10): its exit status, and same where
# the terminal's modes after it are those before it, else differ.
ended() {	# [N]
	seen '^tui-exit ' "${1:-10}" >/dev/null
	winall | awk '
	    $1 == "modes" { m[n++] = $2 }
	    $1 == "tui-exit" { s = $2 }
	    END { print s, (n == 2 && m[0] == m[1] ? "same" : "differ") }'
}

# KEYS sent to the TUI, each given its time to be answered and drawn.
keys() {
	for _key in "$@"; do
		tm send-keys -t tui "$_key"
		sleep 0.4
	done
}

# TEXT typed into the TUI.
typed() {
	tm send-keys -t tui -l "$1"
	sleep 0.4
}

# The window's last row, the key bar.
bar() { win | tail -1; }

# The shell's screen after the TUI, its lines but blank ones each by
# its first twelve characters.
shell_after() {
	winall | grep -v '^$' | cut -c1-12 | tr '\n' ' '
}


# Page 1's band on NAME, a house on box: the first row, then down past
# box and the houses status lists before NAME, in the facts' order.
band() {	# NAME
	keys Up Up Up Up Up Up Up
	_k=$("$SH" status 2>&1 | awk '$1 == "house" && $3 != "queued" {
	    print $2 }' | grep -n -x "$1" | cut -d: -f1)
	while [ "${_k:-0}" -gt 0 ]; do
		keys Down
		_k=$((_k - 1))
	done
}

# Page 2's band on the recipe REL: the first row, then down past the
# recipes the facts list before it.
rband() {	# REL
	keys Up Up Up Up Up Up Up
	_k=$("$SH" facts 2>&1 | grep '"recipe": ' |
	    grep -n "\"$1\"" | cut -d: -f1)
	while [ "${_k:-1}" -gt 1 ]; do
		keys Down
		_k=$((_k - 1))
	done
}

# The snapshots of the root of the house NAME on the run.
snaps() {	# NAME
	zfs list -H -t snapshot -d 1 -o name "$(zfs get -H -o name,value \
	    -d 1 -t filesystem shtetl:house $RC | awk -v j="$1" \
	    '$2 == j { print $1 }')" | wc -l | tr -d ' '
}

# box's patch with operator's line changed to box-WORD, and www's as
# conflicts left it; rolled, its status line.
oprolled() {	# WORD
	passwd "$1" >&2
	ask roll
}

tui() {
	_conf=$CONF/shtetl.conf

	# TV20: where it cannot start: its reason, 1, the terminal's
	# modes as they were, and nothing else written
	_o=$("$TUI" </dev/null 2>&1)
	cell TV20 "standard input not a terminal" "$_o $?" \
	    "shtetl-tui: not a terminal 1"
	for _a in "-u TERM:no TERM" "TERM=nosuch:nosuch: no such terminal"
	do
		tui_up 100 30 ${_a%%:*} LC_ALL=C.UTF-8
		cell TV20 "${_a%%:*}: its reason" \
		    "$(seen "^shtetl-tui: ${_a#*:}\$")" yes
		cell TV20 "${_a%%:*}: 1, the modes as they were" "$(ended)" \
		    "1 same"
		cell TV20 "${_a%%:*}: nothing else written" "$(win |
		    grep -c -v -e '^modes ' -e '^tui-exit ' -e '^shtetl-tui: ' \
		    -e '^$')" 0
	done
	tui_up 79 24
	cell TV20 "79 by 24: its reason" "$(seen \
	    '^shtetl-tui: a terminal of 79 by 24: needs 80 by 24$')" yes
	cell TV20 "79 by 24: 1, the modes as they were" "$(ended)" "1 same"

	# TV19: page 1 of the daemon's facts on the alternate screen, the
	# band on color 8, a badge black on its color, the bar reversed;
	# after q the shell's screen, the modes as they were, 0
	tui_up 100 30
	cell TV19 "page 1 of the daemon's facts" \
	    "$(seen '^| host .*daemon up')" yes
	cell TV19 "box's row first, the shell's lines hidden" \
	    "$(win | sed -n 5p | cut -c1-5) $(win | grep -c '^modes ')" \
	    "  box 0"
	_e=$(tm capture-pane -e -p -t tui)
	cell TV19 "the band on color 8, CURRENT black on green" \
	    "$(echo "$_e" | sed -n 5p | grep -c \
	    "^$ESC\[48;5;8m.*$ESC\[38;5;0m$ESC\[48;5;2m CURRENT")" 1
	cell TV19 "the key bar reversed" \
	    "$(echo "$_e" | tail -1 | grep -c "^$ESC\[7m")" 1

	# TV67: each page against the machine: page 1's names box, then
	# the houses as status lists them; page 2's recipes the facts';
	# page 3's spaces on the run's pool those ZFS holds, at their roots
	_l="$F $("$SH" status 2>&1 | awk '$1 == "house" && $3 != "queued" {
	    print $2 }' | tr '\n' ' ')"
	cell TV67 "page 1: box, then the houses as status lists them" \
	    "$(win | sed -n "5,$((4 + $(echo $_l | wc -w)))p" |
	    sed 's/^[^a-z]*//' | cut -d' ' -f1 | tr '\n' ' ')" "$_l"
	keys 2
	cell TV67 "page 2: the recipes the facts list, in their order" \
	    "$(win | sed -n '/^  RECIPE /,$p' | sed '1d;$d' | grep . |
	    cut -c3- | cut -d' ' -f1 | tr '\n' ' ')" \
	    "$("$SH" facts 2>&1 | sed -n 's/.*"recipe": "\(.*\)".*/\1/p' |
	    tr '\n' ' ')"
	keys 3
	cell TV67 "page 3: the run's pool's spaces, each at its root" \
	    "$(win | sed -n '/^  SPACE /,/^  DATASET /p' |
	    awk -v p="$P/" 'index($2, p) == 1 { print $1, $2 }' | sort |
	    tr '\n' ' ')" "$(zfs get -H -r -o value,name -s local \
	    -t filesystem shtetl:space $P | sort | tr '\t\n' '  ')"

	# TV52: the run's pool past 80 percent, a filesystem outside the
	# spaces filled with random blocks to 84: its bar yellow and FULL
	# after its percent; the filesystem destroyed, under 80 again,
	# neither. 84 leaves the run room
	_n=$(zpool list -Hp -o size,allocated $P |
	    awk '{ printf "%d", ($1 * 0.84 - $2) / 1048576 }')
	x zfs create $P/tv52
	x dd if=/dev/random of=$BALT/tv52/fill bs=1m count=$_n 2>/dev/null
	cell TV52 "past 80 percent: FULL after the pool's percent" \
	    "$(seen "^  $P .* [89][0-9]%  *FULL " 60)" yes
	_e=$(tm capture-pane -e -p -t tui | grep "^  $P ")
	cell TV52 "its bar yellow, its FULL black on yellow" \
	    "$(echo "$_e" | grep -c "$ESC\[38;5;3m.*$ESC\[48;5;3m FULL ")" 1
	x zfs destroy $P/tv52
	cell TV52 "under 80 again: no FULL" \
	    "$(seen "^  $P .* [ 1-7][0-9]%  *[^F ]" 120)" yes
	_e=$(tm capture-pane -e -p -t tui | grep "^  $P ")
	cell TV52 "its bar the terminal's own color" \
	    "$(echo "$_e" | grep -c -e "$ESC\[38;5;3m" -e "$ESC\[48;5;3m")" 0
	keys q
	cell TV19 "q: 0, the modes as they were" "$(ended)" "0 same"
	cell TV19 "the shell's screen back, none of the TUI's" \
	    "$(win | grep -c '^modes ') $(win | grep -c -e '+-- shtetl' \
	    -e 'daemon up')" "2 0"

	# TV25: eight colors, the band reversed and the badges black on
	# their colors; none, the band and the badges reversed, the badges
	# bold
	tui_up 100 30 TERM=xterm LC_ALL=C.UTF-8
	seen '^| host .*daemon up' >/dev/null
	_e=$(tm capture-pane -e -p -t tui)
	cell TV25 "xterm: the band reversed, CURRENT black on green" \
	    "$(echo "$_e" | sed -n 5p | grep -c "^$ESC\[7m") $(echo "$_e" |
	    grep -c "$ESC\[30m$ESC\[42m CURRENT" | sed 's/^[1-9].*/n/')" "1 n"
	keys q
	cell TV25 "xterm: q, 0, the modes as they were" "$(ended)" "0 same"
	tui_up 100 30 TERM=vt100 LC_ALL=C.UTF-8
	seen '^| host .*daemon up' >/dev/null
	_e=$(tm capture-pane -e -p -t tui)
	cell TV25 "vt100: the band reversed, a badge reversed and bold" \
	    "$(echo "$_e" | sed -n 5p | grep -c "^$ESC\[7m") $(echo "$_e" |
	    grep -c "$ESC\[1;7m [A-Z]" | sed 's/^[1-9].*/n/')" "1 n"
	keys q
	cell TV25 "vt100: q, 0, the modes as they were" "$(ended)" "0 same"

	# TV37: UTF-8, a running jail's mark, the tree's line and the beam's
	# blocks; enter opening box's details, a lone esc closing them; the
	# C locale, the same as *, |, ` and #
	tui_up 100 30
	seen '^| host .*daemon up' >/dev/null
	cell TV37 "UTF-8: a jail's mark and the tree's line; a full bar" \
	    "$(win | grep -c "^$DIAMOND $TEE " | sed 's/^[1-9].*/n/') $(win |
	    grep -c "$FULL$FULL$FULL$FULL$FULL$FULL$FULL$FULL" |
	    sed 's/^[1-9].*/n/')" "n n"
	keys Enter
	cell TV37 "enter: box's details" "$(seen '+-- box, a foundation')" yes
	tm send-keys -t tui Escape
	sleep 0.2
	cell TV37 "a lone esc: closed within 200 milliseconds" \
	    "$(win | grep -c '+-- box, a foundation')" 0
	keys q
	cell TV37 "UTF-8: q, 0, the modes as they were" "$(ended)" "0 same"
	tui_up 100 30 LC_ALL=C
	seen '^| host .*daemon up' >/dev/null
	cell TV37 "the C locale: * |, \` and #" "$(win | grep -c '^\* | ' |
	    sed 's/^[1-9].*/n/') $(win | grep -c '^\* ` ') $(win |
	    grep -c '########' | sed 's/^[1-9].*/n/')" "n 1 n"
	keys q
	cell TV37 "the C locale: q, 0, the modes" "$(ended)" "0 same"

	# TV21: wider, drawn again at the new size; below the floor, ended
	tui_up 100 30
	seen '^| host .*daemon up' >/dev/null
	tm resize-window -t tui -x 120 -y 40
	sleep 1
	cell TV21 "resized to 120 by 40: drawn again, 120 wide" \
	    "$(win | head -1 | awk '{ print length }')" 120
	tm resize-window -t tui -x 70 -y 24
	cell TV21 "resized to 70 by 24: the floor's line" "$(seen \
	    '^shtetl-tui: a terminal of 70 by 24: needs 80 by 24$')" yes
	cell TV21 "... 1, the modes as they were" "$(ended)" "1 same"

	# TV22: SIGTERM and C-c, the TUI dead of each, the modes as they were
	tui_up 100 30
	seen '^| host .*daemon up' >/dev/null
	pkill -TERM -x shtetl-tui
	cell TV22 "SIGTERM: dead of it, the modes as they were" "$(ended)" \
	    "143 same"
	tui_up 100 30
	seen '^| host .*daemon up' >/dev/null
	keys C-c
	cell TV22 "C-c: dead of SIGINT, the modes as they were" "$(ended)" \
	    "130 same"

	# TV24: the window killed, its terminal hung up: the TUI gone
	tui_up 100 30
	seen '^| host .*daemon up' >/dev/null
	tm kill-session -t tui
	sleep 2
	cell TV24 "hung up: the TUI ended, not spinning" \
	    "$(pgrep -x shtetl-tui | wc -l | tr -d ' ')" 0

	# TV23: the daemon stopped under it, then started again
	tui_up 100 30
	seen '^| host .*daemon up' >/dev/null
	x service shtetl onestop
	cell TV23 "stopped: daemon down within three seconds" \
	    "$(seen '^| host .*daemon down' 3)" yes
	cell TV23 "... the last facts kept" "$(win | grep -c " $J2 ")" 1
	x service shtetl onestart
	cell TV23 "started: up within three seconds of service's return" \
	    "$(seen '^| host .*daemon up' 3)" yes
	keys q
	cell TV23 "q: 0, the modes as they were" "$(ended)" "0 same"

	# TV49: page 2's add box, backspace as the key, C-h and DEL send
	# it, then a paste; esc, nothing sent
	tui_up 100 30
	seen '^| host .*daemon up' >/dev/null
	_c=$(cksum <"$_conf")
	keys 2 a
	typed abcd
	keys BSpace C-h
	tm send-keys -t tui -H 7f
	sleep 0.4
	tm set-buffer -b tui pasted
	tm paste-buffer -b tui -t tui
	sleep 0.4
	cell TV49 "backspace, C-h and DEL each one back; the paste typed" \
	    "$(win | grep -c 'remote  apasted ')" 1
	keys Escape
	cell TV49 "esc: the box gone, shtetl.conf as it was" \
	    "$(win | grep -c 'add a recipe repository') $(cksum <"$_conf")" \
	    "0 $_c"
	keys q
	cell TV49 "q: 0, the modes as they were" "$(ended)" "0 same"

	# TA9: s2web saved, its activate refused as the command's is, and
	# s2app frozen, each asked in the bar first
	tui_up 100 30
	seen '^| host .*daemon up' >/dev/null
	band $J
	_n=$(snaps $J)
	keys s
	cell TA9 "s on s2web: asked" "$(bar)" "save $J?  y/n"
	keys y
	cell TA9 "y: saved, said in the bar" \
	    "$(seen "^save $J: done\$" 60) $(snaps $J)" "yes $((_n + 1))"
	_w=$("$SH" activate $J 2>&1 | head -1)
	keys a
	cell TA9 "a on s2web: asked" "$(bar)" \
	    "activate $J through outer space? this session ends  y/n"
	keys y
	cell TA9 "y: refused, the command's reason in the bar: $_w" \
	    "$(seen "^$_w\$")" yes
	band $J2
	keys f
	cell TA9 "f on s2app: asked" "$(bar)" \
	    "freeze $J2? no update reaches it until it is rolled  y/n"
	keys y
	cell TA9 "y: frozen, said in the bar" \
	    "$(seen "^freeze $J2: done\$" 60) $(house_settled $J2)" \
	    "yes house $J2 stalled frozen"
	keys q
	cell TA9 "q: 0, the modes as they were" "$(ended)" "0 same"

	# TA15: box rolled onto operator's line again, s2app held frozen;
	# u in the TUI: the steps in the bar, the picker alone on the
	# terminal, answered from s2app's and written, the screen taken
	# back whole, the reply in the bar
	cell TA15 "box rolled, operator's line changed again" \
	    "$(oprolled op2)" "foundation $F idle $V-DATE-update"
	cell TA15 "s2app frozen through it" \
	    "$(beamed) $(house_settled $J2)" \
	    "beam converged house $J2 stalled frozen"
	# in the C locale, so that the screens it records are ASCII; UTF-8
	# is TV37's
	tui_up 160 50 LC_ALL=C
	seen '^| host .*daemon up' >/dev/null
	band $J2
	keys u
	cell TA15 "u on s2app: asked" "$(bar)" "update $J2?  y/n"
	_lfrom=$(($(wc -l <"/var/log/shtetl/$J2.log") + 1))
	keys y
	cell TA15 "y: its steps in the bar" "$(seen "^shtetl roll $J2: " 120)" \
	    yes
	cell TA15 "the picker, alone on the terminal" \
	    "$(seen 'zfs_rebase: conflicts' 1200) $(win |
	    grep -c '+-- shtetl')" "yes 0"
	echo "TA15: the terminal at the picker:"
	win
	keys f
	sleep 1
	keys w
	cell TA15 "answered: the screen taken back" \
	    "$(seen '^+-- shtetl' 600)" yes
	cell TA15 "s2app rolled onto box's newest version" \
	    "$(house_settled $J2)" "house $J2 active $V-DATE-$J2"
	cell TA15 "zfs_rebase's words at the picker in s2app's log" \
	    "$(picker_said $_lfrom |
	    grep -c ' is the rebased tree, unmounted$')" 1
	sleep 3
	echo "TA15: the terminal after:"
	win
	cell TA15 "the reply in the bar" "$(bar)" "roll $J2: done"

	# TV66: s2php's view of s2app's www on the box: page 1's edge, page
	# 3's graph and its list's SEEN BY
	keys g
	echo "TV66: page 1's graph:"
	win
	cell TV66 "page 1's graph: s2app's www, read-only in s2php" \
	    "$(win | grep -c "owns .* $J2:www .* read-only at .* $J3\$")" 1
	keys 3
	echo "TV66: page 3's graph:"
	win
	cell TV66 "page 3's graph: s2app's www, mounted in both" \
	    "$(win | grep -c "run/data/$J2/www .* $J2, $J3 read-only\$")" 1
	keys g
	_i=0
	while [ $_i -lt 100 ] && ! win | grep -q " run/data/$J2/www "; do
		keys Down
		_i=$((_i + 1))
	done
	cell TV66 "page 3's list: s2app's www, seen by s2php read-only" \
	    "$(win | grep -c "run/data/$J2/www .* $J2  *$J3 read-only\$")" 1
	keys 1 q
	cell TA15 "q: 0, the modes as they were" "$(ended)" "0 same"
	echo "TA15: the shell's screen after:"
	winall | grep -v '^$'
	cell TA15 "the shell's screen: none of zfs_rebase's lines" \
	    "$(shell_after)" "modes gfmt1: tui-exit 0 modes gfmt1: "

	# HO4: rolled once more, s2app frozen; u, and C-c at the picker:
	# the picker ended, the roll stalled and undone, the TUI ending
	# after the reply as dead of SIGINT, the modes as they were
	x "$SH" freeze $J2
	cell HO4 "box rolled, operator's line changed once more" \
	    "$(oprolled op3)" "foundation $F idle $V-DATE-update"
	tui_up 160 50
	seen '^| host .*daemon up' >/dev/null
	band $J2
	_lfrom=$(($(wc -l <"/var/log/shtetl/$J2.log") + 1))
	keys u y
	cell HO4 "u, y on s2app: the picker" \
	    "$(seen 'zfs_rebase: conflicts' 1200)" yes
	keys C-c
	cell HO4 "C-c: dead of SIGINT after the reply, the modes" \
	    "$(ended 600)" "130 same"
	echo "HO4: the shell's screen after:"
	winall | grep -v '^$'
	cell HO4 "the shell's screen: none of zfs_rebase's lines" \
	    "$(shell_after)" "modes gfmt1: tui-exit 130 modes gfmt1: "
	cell HO4 "s2app stalled, no clone, no run of zfs_rebase" \
	    "$(stalled $J2 | cut -d' ' -f1-3) $(zfs get -H -r -s local \
	    -o value zfs_rebase:tag $RC | wc -l | tr -d ' ')" \
	    "house $J2 stalled 0"
	_why=' stalled picker: zfs_rebase: the resolution .* stands at the'
	cell HO4 "the stall zfs_rebase's last line, its stop in the log" \
	    "$(stalled $J2 | grep -c "$_why conflicts gate\$") $(picker_said \
	    $_lfrom | grep -c ': stopped by SIGTERM while the editor ran$')" \
	    "1 1"

	# TA22: page 2's show; s2tui created from its recipe on box; a
	# repository added and one refused, the refusal the command's
	put "$CONF/containers/$J4/recipe" 'quiz {
    greeting {
        ask: Its greeting
    }
    secret {
        ask: A password
        nostore
    }
}'
	put "$CONF/containers/$J4/setup/motd.sh" \
	    'echo "$greeting $secret" > /etc/motd.template'
	tui_up 100 30
	seen '^| host .*daemon up' >/dev/null
	keys 2
	rband foundations/$F
	_w=$("$SH" show foundations/$F 2>&1 | sed -n '/./{p;q;}')
	keys Enter
	seen ' esc back ' >/dev/null
	cell TA22 "enter on foundations/box: show's text" \
	    "$(win | grep -c -F -e "$_w" | sed 's/^[1-9].*/n/')" n
	keys Escape
	rband containers/$J4
	keys c
	cell TA22 "c on containers/s2tui: the create box" "$(bar)" \
	    " up/dn  enter create  esc cancel"
	keys Enter
	cell TA25 "its quiz: the first question" \
	    "$(seen 'Its greeting') $(bar)" "yes  enter answer  esc cancel"
	typed s2-hello
	keys Enter
	seen 'A password' >/dev/null
	typed s2-hidden
	cell TA25 "the second, its answer not shown" \
	    "$(seen '[*][*][*][*][*][*][*][*][*]') $(win | grep -c s2-hidden)" \
	    "yes 0"
	keys Enter
	_i=0
	while [ $_i -lt 120 ] && ! "$SH" status 2>&1 | grep -q "^house $J4 "
	do
		sleep 1
		_i=$((_i + 1))
	done
	cell TA22 "enter: s2tui made on box, active, its jail up" \
	    "$(house_settled $J4) $(jls -j $J4 name 2>&1)" \
	    "house $J4 active $V-DATE-$J4 $J4"
	cell TA25 "both answers reached its setup script" \
	    "$(jexec $J4 cat /etc/motd.template 2>&1)" "s2-hello s2-hidden"
	sleep 3
	echo "TA22: the bar: $(bar)"
	keys a
	typed https://example.org/s2tui.git
	keys Tab
	typed s2tui-repo
	keys Enter
	cell TA22 "a repository added: listed, not cloned" \
	    "$(seen '^  s2tui-repo   no ')" yes
	cell TA22 "... in shtetl.conf" \
	    "$(grep -c 'https://example.org/s2tui.git' "$_conf")" 1
	echo "TA22: the bar: $(bar)"
	_c=$(cksum <"$_conf")
	_w=$("$SH" repo containers https://example.org/x.git 2>&1 | head -1)
	keys a
	typed https://example.org/x.git
	keys Tab
	typed containers
	keys Enter
	cell TA22 "named containers: refused as the command is: $_w" \
	    "$(seen "^$_w\$") $(cksum <"$_conf")" "yes $_c"
	keys q
	cell TA22 "q: 0, the modes as they were" "$(ended)" "0 same"
	tm kill-server
}
