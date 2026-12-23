#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# Keeps only the newest cache of a kind on this branch. The workflows save
# their ccache under a key of the run's id, and
# the next run restores the newest by its prefix; nothing removed the old
# ones, which piled up past GitHub's 10 GB per repository, and GitHub then
# evicted what the builds needed: the Qt of one runner flavor, downloaded
# again for 8 minutes (2026-11-18). Called right after a save.
#
#   .github/prune-caches.sh <key prefix> <key just saved>
#
# Needs GH_TOKEN with actions: write; GITHUB_REPOSITORY and GITHUB_REF come
# from the run. A delete that fails (a race with another run) is skipped.
set -euo pipefail

# An empty key to keep deleted every one of them, after a configure that
# failed (2026-12-23: 40 min of libraries built again), so it is refused.
prefix=$1
keep=${2:?the key to keep: with none, every cache of the prefix would go}
gh cache list -R "$GITHUB_REPOSITORY" --ref "$GITHUB_REF" --key "$prefix" \
  --limit 100 --json id,key --jq ".[] | select(.key != \"$keep\") | .id" |
  while read -r id; do
    gh cache delete "$id" -R "$GITHUB_REPOSITORY" >/dev/null 2>&1 &&
      echo "deleted cache $id" || echo "cache $id: not deleted"
  done
