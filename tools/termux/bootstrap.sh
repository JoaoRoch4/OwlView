#!/data/data/com.termux/files/usr/bin/bash
# The first command on a new Termux (2026-12-12, after the user's Termux was
# formatted): installs git and Python, clones the OwlView into
# ~/.cache/owlview-setup/OwlView and runs tools/termux/setup-termux.py from it,
# which does the rest. Run it in native Termux, not in a proot:
#
#   curl -fsSL https://raw.githubusercontent.com/JoaoRoch4/OwlView/main/tools/termux/bootstrap.sh | bash
#
# Arguments go to setup-termux.py (`| bash -s -- --list`); OWL_SETUP_REF picks
# another branch of the OwlView. Running it again updates the clone and goes
# on where the last run stopped.
set -euo pipefail

if [ -e /etc/fedora-release ]; then
  echo "this is the Fedora container: run it in native Termux" >&2
  exit 2
fi
ref=${OWL_SETUP_REF:-main}
clone=$HOME/.cache/owlview-setup/OwlView

# termux-change-repo's mirror stays as it is; only what the clone needs.
pkg install -y git python

if [ -d "$clone/.git" ]; then
  git -C "$clone" fetch --depth 1 origin "$ref"
  git -C "$clone" checkout -q --detach FETCH_HEAD
else
  mkdir -p "$(dirname "$clone")"
  git clone --depth 1 --branch "$ref" https://github.com/JoaoRoch4/OwlView "$clone"
fi
# stdin is the script itself under `curl | bash`: give the steps the
# terminal, so `gh auth login` and `pkg` can ask.
exec python3 "$clone/tools/termux/setup-termux.py" "$@" < /dev/tty
