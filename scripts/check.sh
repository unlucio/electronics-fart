#!/usr/bin/env bash
# The gate: every check must pass before a change counts as done.
set -euo pipefail
cd "$(dirname "$0")/.."

# Searches tracked and new (not ignored) text files. Prints the matches. A search error stops
# the gate; finding nothing is fine.
project_grep() {
  local status=0
  LC_ALL=C git grep --untracked -I -n "$@" || status=$?
  if [ "$status" -gt 1 ]; then
    echo "git grep failed ($status)" >&2
    return "$status"
  fi
}

fail_if_found() {
  local matches="$1"
  local message="$2"
  if [ -n "$matches" ]; then
    echo "$matches" >&2
    echo "$message" >&2
    exit 1
  fi
}

echo "== no em or en dashes"
dashes="$(project_grep -e $'\xe2\x80\x93' -e $'\xe2\x80\x94')"
fail_if_found "$dashes" "found em or en dashes"

echo "== no LAN addresses (192.168.69.2 and 192.168.69.0, the recovery network, are allowed)"
lan_pattern='(10\.[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}|172\.(1[6-9]|2[0-9]|3[01])\.[0-9]{1,3}\.[0-9]{1,3}|192\.168\.[0-9]{1,3}\.[0-9]{1,3})'
lan_addresses="$(project_grep -o -E -e "$lan_pattern" | awk -F: '$NF != "192.168.69.2" && $NF != "192.168.69.0"')"
fail_if_found "$lan_addresses" "found a LAN address"

echo "== unit tests"
pio test -e native

echo "== firmware build"
pio run -e esp32c3

echo "gate green"
