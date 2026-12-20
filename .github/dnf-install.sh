#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# Installs the Fedora packages a workflow lists (.github/dnf/<name>.txt, one
# or more per line, # comments) in its fedora:rawhide container, the cloud's
# since 2026-12-20 (the user: "faz o OwlView parar de usar o AQT, porque tanto
# o package quanto o DNF ele já tem o QT 6.12.1", "Aí você usa um container
# do Fedora aí na nuvem"). With a Qt version, it also checks that Fedora's Qt
# is that one: the host Qt has to be the Android Qt's version (qmlcachegen's
# code and bytecode are tied to it, CLAUDE.md), and Rawhide moves on without
# notice; a run on another Qt stops here, saying so.
#
# No cache of the .rpm files, as apt-install.sh kept the .debs: a container
# starts from the image every run, and dnf with weak dependencies off takes
# about half a minute.
#
#   .github/dnf-install.sh <list> [qt-version]
set -euo pipefail

list=$1
qt=${2:-}
mapfile -t packages < <(sed 's/#.*//' "$list" | xargs -n1)

# A Rawhide mirror once held dnf silent for 7 minutes (2026-12-20): a time
# limit, and another mirror on the next try.
for try in 1 2 3; do
  timeout 600 dnf install -y -q --setopt=install_weak_deps=False "${packages[@]}" && break
  echo "dnf: try $try failed or hung"
  [ "$try" = 3 ] && exit 1
  dnf clean metadata
done
echo "dnf: ${#packages[@]} packages from $list"

if [ -n "$qt" ]; then
  have=$(rpm -q --qf '%{VERSION}' qt6-qtbase)
  if [ "$have" != "$qt" ]; then
    echo "::error::Fedora's Qt is $have, the build wants $qt (QT_VERSION): the host Qt must be the Android Qt's version. Move QT_VERSION (and the phone, CLAUDE.md) to $have, or pin the container to an image with $qt."
    exit 1
  fi
  echo "dnf: Qt $have, as QT_VERSION"
fi
