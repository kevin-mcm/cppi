#!/usr/bin/env bash
# Makes the reference of the public API: Doxygen's pages of include/cppi, the
# guide for games and the catalog of diagnostics, to open in a browser, and the
# changelog, in one file.
#
#   tools/reference.sh OUTPUT_DIR [SOURCE_TREE]
#
#   tools/reference.sh dist                 # dist/cppi-<version>-reference.tar.gz
#   tools/reference.sh dist ../cppi-1.0.0   # another version, with these settings
#
# `doxygen` alone documents the whole project, private parts included, for who
# works on cppi.
#
# Author: kevin-mcm
# Date:   2026-12-31
set -euo pipefail

if [[ $# -lt 1 ]]; then
  sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'
  exit 2
fi

root=$(cd "$(dirname "$0")/.." && pwd)
source=$(cd "${2:-$root}" && pwd)
mkdir -p "$1"
output=$(cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

version=$(sed -n 's/^ *VERSION \([0-9][0-9.]*\)$/\1/p' "$source/CMakeLists.txt" | head -n1)
name="cppi-$version-reference"

cp -r "$source/include" "$source/docs" "$work"
# CMake makes this header when it builds.
IFS=. read -r major minor patch <<<"$version"
sed -e "s/@PROJECT_VERSION_MAJOR@/$major/" -e "s/@PROJECT_VERSION_MINOR@/$minor/" \
  -e "s/@PROJECT_VERSION_PATCH@/$patch/" -e "s/@PROJECT_VERSION@/$version/" \
  "$work/include/cppi/Version.hpp.in" >"$work/include/cppi/Version.hpp"

cd "$work"
# The filter leaves the authors' addresses out of the pages.
{
  cat "$root/Doxyfile"
  cat <<SETTINGS
PROJECT_NUMBER         = $version
INPUT                  = include docs/integrating.md docs/diagnostics.md
USE_MDFILE_AS_MAINPAGE = docs/integrating.md
OUTPUT_DIRECTORY       = .
HTML_OUTPUT            = $name
INPUT_FILTER           = "sed -E 's/ <[^<> ]+@[^<> ]+>//'"
EXTRACT_PRIVATE        = NO
SOURCE_BROWSER         = NO
VERBATIM_HEADERS       = NO
WARN_IF_UNDOCUMENTED   = NO
WARN_AS_ERROR          = FAIL_ON_WARNINGS
SETTINGS
} | doxygen -

cp "$source/CHANGELOG.md" "$name"
tar -czf "$output/$name.tar.gz" "$name"
echo "Saved $output/$name.tar.gz"
