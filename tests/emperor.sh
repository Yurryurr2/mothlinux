#!/bin/sh
# tests the emperor commands with small throwaway packages
#
#   sh /moth/tests/emperor.sh
#
# Needs root and no network. Installs into a temporary directory, so the
# running system is not touched. Exits with 1 if a test fails.
# GAP marks things emperor is known not to do yet. They do not count as failed.
# The commands list, search, info, files, owns and outdated are only tested if
# this version of emperor has them.

PATH=/moth/bin:$PATH
EMPEROR_ROOT=${TMPDIR:-/tmp}/emperor-test.$$
export PATH EMPEROR_ROOT
R=$EMPEROR_ROOT
A=zz-test-a
B=zz-test-b
src=zz-test-1.0.tar.gz
log=$R.log
pass=0 fail=0 gap=0

cleanup() {
	cd /
	rm -rf "$R" "$log"
	for p in $A $B; do
		rm -rf "/moth/repo/$p" "/moth/build/$p" "/moth/build/$p.unpack" "/moth/pkg/$p"
	done
	rm -f "/moth/sources/$src"
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM

check() { # NAME CONDITION
	if eval "$2"; then
		echo "PASS  $1"
		pass=$((pass + 1))
	else
		echo "FAIL  $1"
		fail=$((fail + 1))
	fi
}
gap() { # NAME CONDITION
	if eval "$2"; then
		echo "PASS  $1"
		pass=$((pass + 1))
	else
		echo "GAP   $1"
		gap=$((gap + 1))
	fi
}
works() { "$@" > "$log" 2>&1; }
says() { # LINE COMMAND...: the command works and prints exactly this line
	line=$1
	shift
	works "$@" && grep -qxF "$line" "$log"
}
recipe() { # PKG VERSION, build script on stdin
	mkdir -p "/moth/repo/$1"
	echo "$2" > "/moth/repo/$1/version"
	{ echo '#!/bin/sh -e'; cat; } > "/moth/repo/$1/build"
	chmod 755 "/moth/repo/$1/build"
}

cleanup
mkdir -p "$R" /moth/sources /moth/build /moth/pkg || exit 1
lookups=
[ -f /moth/bin/emperor-list ] && lookups=1

if [ "$lookups" ]; then
	gap "list prints nothing on an empty system" 'works emperor list && [ ! -s "$log" ]'
fi

# install
recipe $A 1 <<'EOF'
mkdir -p "$1/usr/bin" "$1/etc" "$1/empty/deep" "$1/tmp"
chmod 1777 "$1/tmp"
echo one > "$1/usr/bin/a"
chmod 755 "$1/usr/bin/a"
echo old > "$1/usr/bin/gone"
echo both > "$1/usr/bin/shared"
echo default > "$1/etc/a.conf"
echo x > "$1/usr/bin/with space"
ln -s a "$1/usr/bin/link"
EOF
recipe $B 1 <<'EOF'
mkdir -p "$1/usr/bin"
echo both > "$1/usr/bin/shared"
echo b > "$1/usr/bin/b"
EOF
check "install a package" 'works emperor install $A'
check "files are copied" '[ "$(cat "$R/usr/bin/a")" = one ]'
check "programs stay executable" '[ -x "$R/usr/bin/a" ]'
check "symlinks are copied" '[ "$(readlink "$R/usr/bin/link")" = a ]'
check "file names with spaces" '[ -f "$R/usr/bin/with space" ]'
check "version is recorded" '[ "$(cat "$R/var/db/emperor/$A/version")" = 1 ]'
check "manifest lists the files" 'grep -qxF ./usr/bin/a "$R/var/db/emperor/$A/manifest"'
gap "empty directories are created" '[ -d "$R/empty/deep" ]'
gap "special modes are kept (1777)" 'ls -ld "$R/tmp" 2>/dev/null | grep -q "^drwxrwxrwt"'

# update
echo mine > "$R/etc/a.conf"
recipe $A 2 <<'EOF'
mkdir -p "$1/usr/bin" "$1/etc"
echo two > "$1/usr/bin/a"
echo both > "$1/usr/bin/shared"
echo newdefault > "$1/etc/a.conf"
EOF
check "update a package" 'works emperor install $A'
check "files are updated" '[ "$(cat "$R/usr/bin/a")" = two ]'
check "new version is recorded" '[ "$(cat "$R/var/db/emperor/$A/version")" = 2 ]'
gap "old files are removed" '[ "$(cat "$R/usr/bin/a")" = two ] && [ ! -e "$R/usr/bin/gone" ]'
gap "changed settings in /etc are kept" '[ "$(cat "$R/etc/a.conf")" = mine ]'

# looking things up
if [ "$lookups" ]; then
	check "list shows the version" 'says "$A 2" emperor list'
	check "search finds a recipe" 'says "$A 2" emperor search test-a'
	check "search without a match fails" '! works emperor search zz-test-none'
	check "info shows the installed version" 'works emperor info $A && grep -q "^installed: 2," "$log"'
	check "info shows what is not installed" 'works emperor info $B && grep -q "^installed: no$" "$log"'
	check "info on an unknown package fails" '! works emperor info zz-test-none'
	check "files lists full paths" 'says /usr/bin/a emperor files $A'
	check "files of a missing package fails" '! works emperor files $B'
	check "owns finds the package" 'says "/usr/bin/a: $A" emperor owns /usr/bin/a'
	check "owns on an unknown file fails" '! works emperor owns /usr/bin/zz-test-none'
	check "outdated is quiet if nothing changed" 'works emperor outdated && [ ! -s "$log" ]'
	echo 3 > "/moth/repo/$A/version"
	check "outdated shows a new version" 'says "$A 2 -> 3" emperor outdated'
	echo 2 > "/moth/repo/$A/version"
	check "a typo stops before anything is built" '! works emperor install $B zz-test-none && [ ! -e "/moth/pkg/$B" ]'
	check "install several packages" 'works emperor install $B $A && says "$B 1" emperor list && says "$A 2" emperor list'
	works emperor remove $B
fi

# remove
check "install a second package" 'works emperor install $B'
check "remove a package" 'works emperor remove $B'
check "its files are gone" '[ ! -e "$R/usr/bin/b" ]'
check "its record is gone" '[ ! -e "$R/var/db/emperor/$B" ]'
check "shared files stay" '[ -f "$R/usr/bin/shared" ]'
check "removing it twice fails" '! works emperor remove $B'

# sources and checksums
mkdir -p "$R/src/zz-test-1.0"
echo hello > "$R/src/zz-test-1.0/data"
(cd "$R/src" && tar -c -f - zz-test-1.0) | gzip -c > "/moth/sources/$src"
recipe $B 1 <<'EOF'
mkdir -p "$1/usr/share"
cp data "$1/usr/share/zz-data"
EOF
echo "https://example.org/$src" > "/moth/repo/$B/sources"
sha256sum "/moth/sources/$src" | cut -d' ' -f1 > "/moth/repo/$B/checksums"
check "unpack and build a source archive" 'works emperor install $B && [ "$(cat "$R/usr/share/zz-data")" = hello ]'
works emperor remove $B
echo damaged >> "/moth/sources/$src"
check "wrong checksum stops the install" '! works emperor install $B && [ ! -e "$R/usr/share/zz-data" ]'
rm -f "/moth/repo/$B/sources" "/moth/repo/$B/checksums"

# errors
recipe $B 1 <<'EOF'
mkdir -p "$1/usr/bin"
echo half > "$1/usr/bin/half"
false
echo never > "$1/usr/bin/never"
EOF
check "failed build is not installed" '! works emperor install $B && [ ! -e "$R/usr/bin/half" ]'
check "unknown package fails" '! works emperor install zz-test-none'
check "unknown command fails" '! works emperor zz-test-none $A'
check "missing argument fails" '! works emperor install'

echo
echo "$pass passed, $fail failed, $gap known gaps"
[ "$fail" = 0 ]
