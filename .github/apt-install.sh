#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# Installs the Ubuntu packages a workflow lists (.github/apt/<name>.txt, one
# per line, # comments), keeping the .deb files it downloads in <debs>, which
# actions/cache keeps between runs under a key of the runner's image and the
# list. Every run used to download and install them again: about 25 s of
# apt-get update and 65 packages in each job (install-qt-action's own,
# 2026-11-18, the user's request). With the files there, nothing is
# downloaded and the package index isn't updated: dpkg installs them as they
# are. man-db's index, which apt rebuilt after every install, is switched
# off (nobody reads a man page on a runner), and so is dpkg's fsync.
#
#   .github/apt-install.sh <list> <debs>
set -euo pipefail

list=$1
debs=$2
mapfile -t packages < <(sed 's/#.*//' "$list" | xargs -n1)

sudo rm -f /var/lib/man-db/auto-update
# No fsync after each file: most of an install's time with the files at
# hand (Go's own sources, about 17 s), and a runner is thrown away anyway.
echo force-unsafe-io | sudo tee /etc/dpkg/dpkg.cfg.d/force-unsafe-io >/dev/null
export DEBIAN_FRONTEND=noninteractive

if [ -f "$debs/complete" ]; then
  shopt -s nullglob
  files=("$debs"/*.deb)
  echo "apt: ${#files[@]} packages from the cache"
  # As apt's own archives folder: with the files only named, apt still
  # fetched from the mirror each package its lists knew (100 of 262 MB, and
  # on 2026-12-23 the mirror stalled for 7 min). --no-download: never again.
  mkdir -p "$debs/partial"
  if [ ${#files[@]} -eq 0 ] ||
    sudo -E apt-get install -y --no-install-recommends --no-download \
      -o Dir::Cache::archives="$debs" "${files[@]}"; then
    exit 0
  fi
  # A cache that no longer fits the image: from the network, as on a miss
  # (the cache isn't saved again under the same key; a new image's is).
  echo "apt: the cached packages didn't install; downloading them"
  sudo rm -rf "$debs"
fi

# Downloaded into <debs>, not /var/cache/apt/archives, which the runner's
# apt cleans after each install.
mkdir -p "$debs/partial"
# A mirror that stalls is dropped and asked again.
net=(-o Acquire::http::Timeout=20 -o Acquire::https::Timeout=20 -o Acquire::Retries=3)
sudo apt-get "${net[@]}" update -qq
sudo -E apt-get "${net[@]}" install -y -o Dir::Cache::archives="$debs" "${packages[@]}"
sudo rm -rf "$debs/partial" "$debs/lock"
touch "$debs/complete"
echo "apt: $(find "$debs" -name '*.deb' | wc -l) packages downloaded"
