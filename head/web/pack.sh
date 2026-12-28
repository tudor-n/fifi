#!/bin/sh
# page.html -> page.html.gz, which goes into the display's firmware (build.sh runs this)
cd "$(dirname "$0")" && gzip -9nc page.html > page.html.gz
