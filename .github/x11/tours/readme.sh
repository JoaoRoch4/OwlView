# SPDX-License-Identifier: BSD-3-Clause
#
# The README's and the wiki's screenshots (readme.setup.sh gives the media
# and pt_BR): the home screen's tabs and menus, the rail, the item menu, the
# drawers, the settings and the player. The rail hides by itself, so each
# step swipes it back in from the left edge (it opens with its names) before
# its tap. Places on the 720x1604 screen, read from the pictures of
# 2026-12-23 (an item or a button moved: look at trilho and para-voce, and
# mend them here): the rail's items at x=36, the y below; the top line's
# Sort 396 and View 482 at y=56. Sourced by run.sh.
FOR_YOU=134 FOLDERS=214 PLAYLISTS=294 SEARCH=374 TAGS=454
FILES=616 DOWNLOADS=696 OPEN_LINK=776 SETTINGS=856

# The rail back on screen, with its names: a swipe in from the left edge.
rail_in() {
  swipe 4 800 260 800
}
# A rail item at y: the rail swiped in, then the tap.
rail() {
  rail_in
  tap 36 "$1" 2
}
# For you from its top, its title line shown.
top() {
  swipe 540 500 540 1400
  swipe 540 500 540 1400
}

sleep 10 # The index's first walk and the pictures' thumbnails.
top
shot para-voce
rail_in
shot trilho
tap 36 $FOLDERS 3
shot pastas
rail $PLAYLISTS
shot playlists
rail $SEARCH
type_text "Mandel"
sleep 2
shot busca
key XF86Back
key XF86Back
rail $TAGS
shot tags

rail $FOR_YOU
sleep 1
top
tap 396 56 1
shot ordenar
key Escape
tap 482 56 1
shot visualizar
key Escape
hold 180 330 1.5 # A tile held: its menu.
shot menu-do-item
key Escape

rail $DOWNLOADS
shot downloads
key XF86Back
rail $OPEN_LINK
shot abrir-link
key Escape
rail $SETTINGS
shot configuracoes
tap 350 156 2 # Its Files tab.
shot configuracoes-2
key XF86Back

# The player, from the Files drawer: Movies/Fractais, its second video.
rail $FILES
shot arquivos
tap 270 504 2 # Movies
shot arquivos-movies
# The folder opens in place, and the drawer's header goes up out of the way.
tap 270 471 2 # Fractais
shot arquivos-fractais
tap 520 638 4
shot player
tap 360 791 1
shot player-controles
tap 623 1556 2 # The bar's playlist button.
shot playlist
key XF86Back
shot fim
