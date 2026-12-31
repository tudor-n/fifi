#!/bin/sh
# page.html with the scripts it names put inside -> page.html.gz, which goes into the display's firmware (build.sh runs this)
set -e
cd "$(dirname "$0")"
one=$(mktemp)
trap 'rm -f "$one"' EXIT
awk '/^<script src="\/[^"]*"><\/script>$/ {
  f = $0; sub(/^<script src="\//, "", f); sub(/".*/, "", f)
  print "<script>"
  while ((r = (getline l < f)) > 0) {
    if (tolower(l) ~ /<\/script|<!--/) { print "pack.sh: " f " has </script or <!--, which would break the page" > "/dev/stderr"; exit 1 }
    print l }
  if (r < 0) { print "pack.sh: no " f > "/dev/stderr"; exit 1 }
  close(f); print "</script>"; next }
{ print }' page.html > "$one"
gzip -9nc < "$one" > page.html.gz
