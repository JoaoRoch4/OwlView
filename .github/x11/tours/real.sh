# The real pack (.github/x11/media/real, real.setup.sh): the Home
# ("For you") as the KTX2 pages arrive, then again once every page is on
# disk. Only scrolls: a tap on the grid opens the player.
sleep 10
shot for-you
swipe 360 1200 360 400
shot for-you-scrolled
# Every page is encoded in the background (1 to 4 s each on the runner).
sleep 60
swipe 360 400 360 1200
sleep 2
shot for-you-all-pages
swipe 360 1200 360 400
sleep 2
shot for-you-all-pages-scrolled
