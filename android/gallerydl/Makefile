# SPDX-License-Identifier: BSD-3-Clause
#
# gallery-dl's zip for the APK, made by make in the style of yt-dlp's own
# Makefile (the user, 2026-12-20: "Faz o maestro compilar o gallerydl e
# ytpdl com o make"; gallery-dl's Makefile has no zip of its own).
# cmake/gallerydl_zipapp.py fetches gallery-dl and its pinned dependencies
# and runs this; then it writes the zip again for speed (bytecode, stored).
#
#   make -f android/gallerydl/Makefile SRC=<gallery-dl checkout> \
#        DEPS=<the dependencies' packages> OUT=<zip>
#
# SRC may be empty: offline, gallery-dl's pinned wheel is among DEPS.

SRC ?=
DEPS ?= deps
OUT ?= gallerydl.zip
ZIPDIR = $(OUT).dir

.PHONY: all
all: $(OUT)

# Every *.py of the gallery_dl package (not the tests, not setup.py), and
# every file of the dependencies' packages as their wheels have them; the
# times fixed, as yt-dlp's Makefile does (touch -t 200001010101).
.PHONY: $(OUT)
$(OUT):
	rm -rf $(ZIPDIR) $(OUT)
	mkdir -p $(ZIPDIR)
	if [ -n "$(SRC)" ]; then \
	  (cd $(SRC) && find gallery_dl -name '*.py' -print0 | \
	    xargs -0 cp -p --parents -t $(abspath $(ZIPDIR))) ; \
	fi
	cp -pPR $(DEPS)/. $(ZIPDIR)/
	(cd $(ZIPDIR) && find . -type f -exec touch -t 200001010101 {} +)
	(cd $(ZIPDIR) && zip -q -r -X $(abspath $(OUT)) .)
	rm -rf $(ZIPDIR)
