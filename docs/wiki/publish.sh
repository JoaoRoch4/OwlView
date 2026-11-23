#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# Publishes docs/wiki/ to the repository's GitHub wiki (its own git
# repository, <origin>.wiki.git): the pages and images/ replace what the wiki
# has. In the repository a link names the file (Compilando.md), so GitHub's
# file view follows it; the wiki names the page (Compilando), so the copy
# drops the .md. The wiki's git repository only exists once its first page
# was made on the site (Wiki → Create the first page).
#
#   docs/wiki/publish.sh
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
origin=$(git -C "$here" remote get-url origin)
wiki=${origin%.git}.wiki.git
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

git clone -q "$wiki" "$work/wiki"
find "$work/wiki" -mindepth 1 -maxdepth 1 ! -name .git -exec rm -rf {} +
cp -r "$here"/. "$work/wiki/"
rm -f "$work/wiki/publish.sh"
sed -i -E 's/\]\(([A-Za-z0-9_-]+)\.md(#[^)]*)?\)/](\1\2)/g' "$work/wiki"/*.md

git -C "$work/wiki" add -A
if git -C "$work/wiki" diff --cached --quiet; then
  echo "the wiki is up to date"
  exit 0
fi
source=$(git -C "$here" rev-parse --short HEAD)
git -C "$work/wiki" commit -q -m "docs/wiki/ at $source"
git -C "$work/wiki" push -q origin HEAD
echo "published docs/wiki/ at $source"
