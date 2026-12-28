#!/bin/sh
# The repositories and configuration roots tests/check_src.c runs on,
# made in the scratch directory $1 (family G of tests/MATRIX.md). The
# caller sets HOME and git's identity.

set -e
S=$1
cd "$S"

# up, the src remote. releng/15.1 at A; main at B, which moves a.c's
# lines from 11 on by two and changes lines 5 and 25.
git init -q up
i=1
while [ $i -le 30 ]; do
	echo "line $i"
	i=$((i + 1))
done > up/a.c
echo 0 > up/seq
echo '*.o' > up/.gitignore
mkdir -p up/sys/conf
printf '%s\n' '#!/bin/sh' 'TYPE="FreeBSD"' 'REVISION="15.1"' \
    'BRANCH=${BRANCH_OVERRIDE:-RELEASE}' > up/sys/conf/newvers.sh
git -C up add -A
git -C up commit -q -m A
git -C up branch releng/15.1
# stable/14: a tree with no newvers.sh
git -C up checkout -q -b stable/14
git -C up rm -q sys/conf/newvers.sh
git -C up commit -q -m 'no newvers.sh'
git -C up checkout -q main

# The patches, made against A in a clone of it, so their bases are
# blobs up has; seq's chain each on the last, a base up never has.
git clone -q up w
mkdir p
mkpatch() {
	git -C w diff > "$1"
	git -C w checkout -q -- .
}
edit() {
	sed "s/^line $1\$/$2/" w/a.c > w/x
	mv w/x w/a.c
}
edit 20 'LINE 20'
mkpatch p/x-line20.patch
edit 3 'LINE 3'
mkpatch p/y-line3.patch
edit 5 'LINE 5'
mkpatch p/z-line5.patch
edit 5 'line five'
mkpatch p/c5.patch
echo 1 >> w/seq
git -C w diff > p/s1.patch
git -C w commit -q -am s1
echo 2 >> w/seq
git -C w diff > p/s2.patch
git -C w commit -q -am s2
echo 10 >> w/seq
git -C w diff > p/s10.patch
printf '%s\n' 'diff --git a/a.c b/a.c' 'index 1234567..89abcde 100644' \
    '--- a/a.c' '+++ b/a.c' '@@ -1,2 +1,2 @@' '-nope' '+yes' ' line 2' \
    > p/bogus.patch
echo 'not a patch' > p/garbage.patch

awk 'NR == 11 { print "added a"; print "added b" } { print }' up/a.c |
    sed 's/^line 5$/LINE 5/; s/^line 25$/LINE 25/' > up/x
mv up/x up/a.c
git -C up commit -q -am B

# pa, a patch source. At the tag v2, 15/s1.patch, and a bad patch at
# its top; at its head, the top's patches among others.
git init -q pa
mkdir pa/15
cp p/s1.patch pa/15/s1.patch
cp p/garbage.patch pa/bad.patch
git -C pa add -A
git -C pa commit -q -m v2
git -C pa tag v2
git -C pa rm -q -r 15 bad.patch
cp p/s1.patch pa/1.patch
cp p/s2.patch pa/2.patch
cp p/s10.patch pa/10.patch
cp p/garbage.patch 'pa/.#3.patch'
echo 'not a patch' > pa/README
cp p/x-line20.patch p/y-line3.patch p/z-line5.patch pa/
git -C pa add -A
git -C pa commit -q -m head

# pr, the patch source of r1: nothing in it that is a patch, until
# tests/check_roll.c gives it one that conflicts.
git init -q pr
echo 'not a patch' > pr/README
git -C pr add -A
git -C pr commit -q -m none

# recipe DIR LINE...: the recipe file of DIR.
recipe() {
	d=$1
	shift
	mkdir -p "$d"
	printf '%s\n' "$@" > "$d/recipe"
}
# script FILE TEXT: a file of a recipe, no newline at its end.
script() {
	mkdir -p "$(dirname "$1")"
	printf '%s' "$2" > "$1"
}

# siterepo, a recipe repository: f4 and its patches; r6
# (tests/check_roll.c), a kernel config from two layers; otherrepo, one
# zconfig is missing.
git init -q siterepo
recipe siterepo/foundations/f4 'branch: releng/15.1' 'kernel: GENERIC'
mkdir siterepo/foundations/f4/patches
cp p/s1.patch siterepo/foundations/f4/patches/
recipe siterepo/common/vm 'kernel: MINIMAL'
script siterepo/common/vm/kernel.conf 'device vmm'
recipe siterepo/foundations/r6 'import: common/vm' 'branch: releng/15.1'
script siterepo/foundations/r6/kernel.conf 'device nmdm'
git -C siterepo add -A
git -C siterepo commit -q -m f4
git init -q otherrepo
echo x > otherrepo/x
git -C otherrepo add -A
git -C otherrepo commit -q -m x

# c1, a zconfig: site cloned, then its remote moved on.
mkdir c1
git clone -q siterepo c1/site
echo new > siterepo/new
git -C siterepo add -A
git -C siterepo commit -q -m new
printf '%s\n' 'remotes {' "    src = \"file://$S/up\";" \
    "    recipes { site = \"file://$S/siterepo\";" \
    "        other = \"file://$S/otherrepo\"; }" '}' \
    'properties { lake { compression = "zstd-9"; } }' \
    'build { make_jobs = 3; }' > c1/shtetl.conf
f() {
	n=$1
	shift
	recipe c1/foundations/$n 'branch: releng/15.1' 'kernel: GENERIC' "$@"
}
# own F PATCH...: patches of the recipe F's own.
own() {
	d=c1/foundations/$1/patches
	shift
	mkdir -p "$d"
	for i in "$@"; do
		cp "p/$i" "$d/"
	done
}
f f1
f f2 'patches {' "file://$S/pa" '}'
f f3 'patches {' "file://$S/pa {" 'ref: v2' 'dir: 15' '}' '}'
f f6 'patches {' "file://$S/pa {" 'ref: v2' 'dir: 15' '}' '}'
own f6 s2.patch
f f7
own f7 c5.patch
cp p/s1.patch c1/foundations/f7/patches/d.patch
f f8
own f8 bogus.patch
f f9 'patches {' "file://$S/nope" '}'
f f10 'patches {' "file://$S/pa {" 'dir: nodir' '}' '}'
recipe c1/foundations/f11 'branch: releng/9.9' 'kernel: GENERIC'

# The rolls of tests/check_roll.c: r1 with datasets, a placeholder
# among them; r2 a conflict; r3 and r4 a ver refused before and after
# the checkout; r5 a tree with no REVISION.
f r1 'datasets: usr/local var' 'patches {' "file://$S/pr" '}'
script c1/foundations/r1/kernel.conf 'device vmm'
script c1/foundations/r1/src.conf 'WITHOUT_LIB32=yes'
f r2
own r2 c5.patch
f r3 'ver: >=16'
recipe c1/foundations/r4 'branch: main' 'kernel: GENERIC' 'ver: >=16'
recipe c1/foundations/r5 'branch: stable/14' 'kernel: GENERIC'
# r7: packages, a file, scripts of two layers, one of the host's that
# writes to the fakes' log; r8 a script alone; r9 packages and a
# resolv.conf of its own.
recipe c1/common/c7
script c1/common/c7/setup/one.sh 'echo 0'
f r7 'import: common/c7' 'pkg: a b' 'datasets: usr/local'
script c1/foundations/r7/setup/one.sh 'echo 1'
script c1/foundations/r7/setup/two.sh 'echo 2'
script c1/foundations/r7/files/etc/motd 'hello'
script c1/foundations/r7/setup-host/ext.sh \
    'echo "external $SHTETL_NAME $SHTETL_KIND $SHTETL_ROOT" >> "$FAKE_LOG"'
f r8
script c1/foundations/r8/setup/only.sh 'true'
f r9 'pkg: a'
script c1/foundations/r9/setup-host/resolv.sh \
    'echo mine > "$SHTETL_ROOT/etc/resolv.conf"'
# the host's resolv.conf, as the tests lend it
echo 'nameserver 127.0.0.1' > resolv.conf

# c2: no recipe repository; a recipe whose patches are its import's.
mkdir c2
printf '%s\n' 'remotes {' "    src = \"file://$S/up\";" '}' \
    > c2/shtetl.conf
recipe c2/common/top
mkdir c2/common/top/patches
cp p/s1.patch c2/common/top/patches/
recipe c2/foundations/f5 'import: common/top' 'branch: releng/15.1' \
    'kernel: GENERIC'

# c3: remotes that are not there.
mkdir c3
printf '%s\n' 'remotes {' "    src = \"file://$S/nope\";" \
    "    recipes { gone = \"file://$S/nope\"; }" '}' > c3/shtetl.conf
recipe c3/foundations/f1 'branch: releng/15.1' 'kernel: GENERIC'
