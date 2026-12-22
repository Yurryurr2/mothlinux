#!/bin/sh
# checks recipes for mistakes, without building or downloading anything
#
#   sh /moth/tests/recipes.sh            check all recipes
#   sh /moth/tests/recipes.sh PKG ...    check only these
#
# REPO=/some/dir uses other recipes than /moth/repo. ERROR means the package
# cannot be built like this, NOTE is only worth a look. Exits with 1 if there
# is an ERROR.

repo=${REPO:-/moth/repo}
errors=0 notes=0 count=0

err() { echo "ERROR $pkg: $1"; errors=$((errors + 1)); }
note() { echo "NOTE  $pkg: $1"; notes=$((notes + 1)); }
oneline() { [ "$(grep -c . "$1")" = 1 ]; }

if [ $# = 0 ]; then
	for d in "$repo"/*/; do
		d=${d%/}
		set -- "$@" "${d##*/}"
	done
fi

for pkg; do
	dir=$repo/$pkg
	count=$((count + 1))
	[ -d "$dir" ] || { err "no such recipe"; continue; }

	version=
	if [ ! -f "$dir/version" ]; then
		err "version is missing"
	elif ! oneline "$dir/version"; then
		err "version must be exactly one line"
	else
		version=$(cat "$dir/version")
	fi

	if [ ! -f "$dir/build" ]; then
		err "build is missing"
	else
		[ -x "$dir/build" ] || err "build is not executable (chmod +x)"
		case $(head -n 1 "$dir/build") in
		'#!/bin/sh -e') ;;
		'#!'*) note "build does not start with #!/bin/sh -e, errors may be ignored" ;;
		*) err "build has no #! line" ;;
		esac
		sh -n "$dir/build" 2>/dev/null || err "build has a syntax error"
		grep -q '\$1\|\${1' "$dir/build" || err "build never uses \$1, so nothing is staged"
	fi

	if [ ! -f "$dir/sources" ]; then
		[ ! -f "$dir/checksums" ] || note "checksums without sources"
		continue
	fi
	if ! oneline "$dir/sources"; then
		err "sources must be exactly one line"
		continue
	fi
	url=$(cat "$dir/sources")
	case $url in
	git+https://*'#'*)
		commit=${url##*#}
		[ ${#commit} = 40 ] || note "use the full commit (40 characters)"
		;;
	git+*) err "git sources look like git+https://...#COMMIT" ;;
	https://*.tar.gz | https://*.tar.xz | https://*.tar.bz2 | https://*.tar) ;;
	http://*) note "sources uses http, not https" ;;
	https://*) err "emperor-build cannot unpack ${url##*/}" ;;
	*) err "sources is not a web address" ;;
	esac
	# versions like 0.1-52f075d end in the start of the commit
	case $url in
	*"$version"* | *"${version##*-}"*) ;;
	*) note "version $version does not appear in the address" ;;
	esac

	if [ ! -f "$dir/checksums" ]; then
		err "checksums is missing"
	elif ! oneline "$dir/checksums"; then
		err "checksums must be exactly one line"
	else
		sum=$(cat "$dir/checksums")
		case $sum in
		*[!0-9a-f]*) err "checksum may only contain 0-9 and a-f" ;;
		*) [ ${#sum} = 64 ] || err "checksum has ${#sum} characters, SHA256 has 64" ;;
		esac
	fi

	# all downloads share one directory, so file names must not clash
	for other in "$repo"/*/sources; do
		[ "$other" = "$dir/sources" ] && continue
		u=$(cat "$other")
		[ "${u##*/}" = "${url##*/}" ] && [ "$u" != "$url" ] &&
			err "same file name as the source of $(basename "${other%/sources}")"
	done
done

echo
echo "$count recipes, $errors errors, $notes notes"
[ "$errors" = 0 ]
