#!/usr/bin/env bash
# biyuanbo PHP C extension one-click installer (Linux / macOS)
# All features are enabled by default; no php.ini [biyuanbo] settings required.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v phpize >/dev/null 2>&1; then
  echo "ERROR: phpize not found, install php-dev first" >&2
  exit 1
fi

phpize
./configure                    # enabled by default; no --enable-biyuanbo needed
make -j"$(nproc 2>/dev/null || echo 2)"
sudo make install

INI_FILE="$(php --ini | sed -n 's/^Loaded Configuration File: *//p' | head -n1)"
if [ -n "$INI_FILE" ] && [ -f "$INI_FILE" ]; then
  if ! grep -Eq '^[[:space:]]*extension[[:space:]]*=[[:space:]]*"?biyuanbo(\.so)?"?' "$INI_FILE"; then
    echo "extension=biyuanbo" | sudo tee -a "$INI_FILE" >/dev/null
    echo "Enabled extension=biyuanbo in $INI_FILE"
  fi
fi

echo "--- verification ---"
php -m | grep -i '^biyuanbo$' || echo "NOT LOADED YET (restart php-fpm / web server if needed)"
php --ri biyuanbo || true
