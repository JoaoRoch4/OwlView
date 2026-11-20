# SPDX-License-Identifier: BSD-3-Clause
#
# The README's and the wiki's screenshots (readme.setup.sh gives the media
# and pt_BR): the home screen's tabs and views, the rail, the player, the
# drawers and the settings. The rail hides by itself now, so each step swipes
# it back in from the left edge before its tap; the rail's places are
# basic.sh's (720x1604: x=36; For you 202, Folders 282, Playlists 362,
# Search 442; the player's drawers from 684 down). Sourced by run.sh.

# The rail back on screen: a swipe in from the left edge.
rail_in() {
  swipe 4 800 260 800
}
# A rail item at y: the rail swiped in, then the tap.
rail() {
  rail_in
  tap 36 "$1" 2
}

sleep 8 # The index's first walk and the first thumbnails.
shot inicio
sleep 6 # The rail folds, then hides.
shot inicio-sem-trilho
rail_in
shot trilho
swipe 4 800 500 800 # A longer swipe: the rail opened with its names.
shot trilho-aberto
key XF86Back

rail 282
sleep 3
shot pastas
tap 360 500 3 # The first folder.
shot pasta-aberta
key XF86Back

rail 362
shot playlists

rail 442
type_text "Mandel"
sleep 2
shot busca
key XF86Back

rail 202
sleep 2
shot para-voce

# A video from For you, and the controls over it.
tap 200 520 4
shot player
tap 360 700 1
shot player-controles
tap 360 700 1

# The drawers down the rail, each closed by Back.
for y in 684 766 846 926 1006 1086 1166 1246; do
  rail "$y"
  shot "gaveta-$y"
  key XF86Back
done
shot fim
