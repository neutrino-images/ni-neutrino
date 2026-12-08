#!/bin/sh
# The image's version file is a list of name=value lines, and one of them can
# hold a key (image_service_key). /control/version and /control/info?version
# answer with it, and controlapi.cpp cannot be linked into the test binary, so
# the rule is held here, read as text with comments, literals and #if 0 blocks
# out:
#
#  - no SendFile names the version file, through getVersionInfoPath or one of
#    the two macros: a file sent by its name goes out with every line it holds;
#  - VersionCGI and InfoCGI each call sendVersionInfo once;
#  - sendVersionInfo reads the file through readSentFile and passes what it read
#    through withoutSecretLines, and opens nothing by name itself.
#
# This reads the names of calls; it does not follow the bytes from the file to
# the answer. What withoutSecretLines leaves out is held by
# test_compat_settingsfile.cpp.
#
# usage: check-version-answers.sh <top_srcdir>
set -e
LC_ALL=C
export LC_ALL

TOP="$1"
CONTROL="$TOP/src/httpd/compat/controlapi.cpp"
[ -n "$TOP" ] && [ -r "$CONTROL" ] || {
	echo "usage: check-version-answers.sh <top_srcdir>" >&2
	exit 2
}

HERE=`dirname "$0"`
STRIP="$HERE/strip-comments.awk"
IF0="$HERE/blank-if0.awk"
for f in "$STRIP" "$IF0"; do
	[ -r "$f" ] || { echo "check-version-answers.sh: cannot read $f" >&2; exit 1; }
done

awk -v keepstrings=0 -f "$STRIP" "$CONTROL" | awk -f "$IF0" | awk '
	/SendFile[ \t]*\(/ && /getVersionInfoPath|IMAGE_VERSION_FILE|IMAGE_METADATA_FILE/ { byfile++ }
	!inside && /^static[ \t]+void[ \t]+sendVersionInfo[ \t]*\(/ { inside = 1; which = "send" }
	!inside && /^void[ \t]+CControlAPI::VersionCGI[ \t]*\(/ { inside = 1; which = "version" }
	!inside && /^void[ \t]+CControlAPI::InfoCGI[ \t]*\(/ { inside = 1; which = "info" }
	inside {
		if (which == "send") {
			if ($0 ~ /(^|[^A-Za-z0-9_])readSentFile[ \t]*\(/) reads++
			if ($0 ~ /(^|[^A-Za-z0-9_])withoutSecretLines[ \t]*\(/) filters++
			if ($0 ~ /(^|[^A-Za-z0-9_:])(open|openat|fopen|stat|lstat|access)[ \t]*\(/ || $0 ~ /fstream|SendFile/) byname++
		} else if ($0 ~ /(^|[^A-Za-z0-9_])sendVersionInfo[ \t]*\(/)
			calls[which]++
		o = gsub(/\{/, "{")
		c = gsub(/\}/, "}")
		depth += o - c
		if (o > 0) body = 1
		if (body && depth == 0) { inside = 0; body = 0; found[which] = 1 }
	}
	END {
		if (byfile) { print "check-version-answers.sh: the version file is answered with by name (SendFile), with every line it holds" > "/dev/stderr"; exit 1 }
		if (!found["version"] || !found["info"]) { print "check-version-answers.sh: VersionCGI or InfoCGI was not found, so the scan has stopped matching" > "/dev/stderr"; exit 1 }
		if (!found["send"]) { print "check-version-answers.sh: there is no sendVersionInfo for the version file to go out through" > "/dev/stderr"; exit 1 }
		if (calls["version"] != 1 || calls["info"] != 1) { print "check-version-answers.sh: VersionCGI and InfoCGI do not each call sendVersionInfo once" > "/dev/stderr"; exit 1 }
		if (reads != 1) { print "check-version-answers.sh: sendVersionInfo does not read the version file through readSentFile" > "/dev/stderr"; exit 1 }
		if (filters != 1) { print "check-version-answers.sh: sendVersionInfo does not pass the file through withoutSecretLines" > "/dev/stderr"; exit 1 }
		if (byname) { print "check-version-answers.sh: sendVersionInfo opens a file by its name itself" > "/dev/stderr"; exit 1 }
	}
'
