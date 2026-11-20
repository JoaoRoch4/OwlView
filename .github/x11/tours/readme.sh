# SPDX-License-Identifier: BSD-3-Clause
#
# The README's and the wiki's screenshots (readme.setup.sh gives the media
# and pt_BR): the home screen's tabs and menus, the rail, the item menu, the
# drawers, the settings and the player. The rail hides by itself, so each
# step swipes it back in from the left edge (it opens with its names) before
# its tap. Places on the 720x1604 screen, read from the first run's
# pictures (2026-11-20): the rail's items at x=36, y 134 For you, 213
# Folders, 292 Playlists, 372 Search, 454 Playlist, 533 Files, 616
# Downloads, 695 Open link, 774 Settings; the top line's Sort 482 and View
# 571 at y=52. Sourced by run.sh.

# The rail back on screen, with its names: a swipe in from the left edge.
rail_in() {
  swipe 4 800 260 800
}
# A rail item at y: the rail swiped in, then the tap.
rail() {
  rail_in
  tap 36 "$1" 2
}

sleep 10 # The index's first walk and the pictures' thumbnails.
shot para-voce
rail_in
shot trilho
tap 36 213 3
shot pastas
rail 292
shot playlists
rail 372
type_text "Mandel"
sleep 2
shot busca
key XF86Back
key XF86Back

rail 134
sleep 1
tap 482 52 1
shot ordenar
key Escape
tap 571 52 1
shot visualizar
key Escape
hold 180 330 1.5 # A tile held: its menu.
shot menu-do-item
key Escape

rail 616
shot downloads
key XF86Back
rail 695
shot abrir-link
key Escape
rail 774
shot configuracoes
swipe 360 1300 360 400
sleep 1
shot configuracoes-2
key XF86Back

# The player, from the Files drawer: Movies/Fractais, its second video.
rail 533
shot arquivos
tap 165 475 2
shot arquivos-fractais
tap 360 1118 4
shot player
tap 360 791 1
shot player-controles
rail 454
shot playlist
key XF86Back
shot fim
