#!/bin/sh
# Build fifi's head firmware (Docker, no local ESP-IDF needed). Then: ./flash.sh
cd "$(dirname "$0")" && web/pack.sh && ./version.sh && docker run --rm -v "$PWD":/project -w /project -u "$(id -u):$(id -g)" -e HOME=/tmp \
  espressif/idf:v5.5.3 idf.py build "$@"
