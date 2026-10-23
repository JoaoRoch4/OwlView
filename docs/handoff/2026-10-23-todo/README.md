# Handoff: QtMediaPlayer, TODO items

## Overview
Design for the next batch of features in **QtMediaPlayer** (repo `JoaoRoch4/qtmobilemedia`, branch `main`), a Qt 6 / QML media player for Android. The existing UI was rebuilt from the QML source, and these TODO items were designed into it:

1. "Reduce to 1080p?" prompt when a video above 1080p60 opens, with a choice of where the copy goes
2. Conversions tab (queue, progress, cancel, play the result)
3. Add a whole folder to the playlist
4. Info panel for images
5. Scene preview when you hold a video thumbnail, plus a preview bubble over the seek bar
6. Control bar layout for portrait videos
7. Item context menu (cut / copy / paste, trash, rename, hide, open in Files, delete)
8. Downloads tab (large thumbnails, queue, quality, "download what's playing")
9. Thumbnails for link items
10. Info (i) button moved to the top-right corner, next to the settings gear
11. **Home screen** (full screen, shown when the app opens): For you (continue watching, recently added, recommended), Folders, Playlists, plus search
12. **Close (X) button** at the top right of the player: stops the video and returns to Home → Folders

The visual language stays the same as the current app: `#121212` ground, Material-style dark surfaces, grey (`#9E9E9E`) accents, Roboto. **Do not apply the "Industry" design system to the app.** It only styles the prototype's side panel (the jump menu outside the phone).

## About the design files
The files in this bundle are **design references made in HTML**: a working prototype that shows the intended look and behavior. They are not production code. Rebuild the designs in the existing QML codebase with its own patterns (`Config/Config.qml` constants, `BarButton`, `CustomSlider`, `SmoothMenu`, `ErrorPopup`, and so on). The "Screen map" at the end lists the QML/C++ files each screen corresponds to.

Open `QtMediaPlayer.dc.html` in a browser (serve the folder over a local server, e.g. `npx serve .`). The left panel has Portrait/Landscape buttons and a jump menu that opens each item directly. Everything on the phone responds to taps.

## Fidelity
**High fidelity.** Colors, sizes, copy and interactions are final. The phone screen is 360×760 dp in portrait and 800×360 dp in landscape. All pixel values below are dp.

---

## Screens / Views

### 0. Home (first open)
- Full-screen layer over the player (z-index above everything except dialogs), background `#121212`. Shown on launch; the side drawers still exist for use while watching.
- **Top bar**: 56px, padding `0 4 0 16`. Title 22px/500 ("For you" / "Folders" / folder name / "Playlists"), ellipsized. Search button on the right (44×44 circle, 22px icon, pressed `rgba(255,255,255,0.12)`). Inside a folder or search, a back arrow (24px) comes first.
- **Search mode**: the title is replaced by a 40px filled field (`rgba(255,255,255,0.09)`, radius `4 4 0 0`, 2px white bottom border), placeholder "Search all media", ✕ to clear. Results: a 2-column grid (5 in landscape) with the meta label "{n} results"; empty → "Nothing matches".
- **Section label**: 13px/500, uppercase, letter-spacing 0.06em, `#9a9a9a`.
- **Media tile** (all Home grids/rows): picture 16:9, radius 6, `#2a2a2a` behind (portrait media pillarboxed). Duration chip bottom-right (20px, radius 3, `rgba(0,0,0,0.7)`, 12px/500; images show the extension). Optional NEW badge top-left (18px, radius 3, `#9E9E9E` fill, `#121212` 10px/700 text). Optional 3px progress line at the bottom (`#9E9E9E` on `rgba(158,158,158,0.35)`). Below: name 14px (13px in folder grids) and a 12px `#9a9a9a` subtitle, both ellipsized, 2px apart, 6px under the picture. Pressed: opacity 0.7.
- **For you** (padding-top 8, sections 24px apart, 12px label→content):
  - Continue watching: horizontal scroll row, tiles 200px wide (220 landscape), 12px gap, 16px side padding; progress line + subtitle "{mm:ss} left".
  - Recently added: horizontal row, tiles 150px (180 landscape); subtitle = date ("Today", "Yesterday", "Oct 21"); NEW on the two newest.
  - Recommended: grid, 2 columns (4 landscape), gap 16×12; subtitle = folder.
- **Folders**: label "{n} folders", then 64px rows (padding 0 16, gap 16): 36px folder icon in `#9E9E9E`, name 16px, count 13px `#9a9a9a`, NEW badge when the folder has unseen files. Last row: "Browse storage" / "Every folder on the phone" (opens the existing file-browser drawer at Storage). Tapping a folder opens it in place: back arrow, title = folder name, meta "{n} files · {size}", 3-column grid (5 landscape) with the date as subtitle.
- **Playlists**: 10px-padded rows: a 120px 16:9 cover (first item's picture, radius 6) with a stacked-edge strip above it (4px, `#3a3a3a`, inset 8) and a right panel (42% wide, `rgba(0,0,0,0.72)`) holding the count (16px/700) and the playlist icon (18px). Name 16px, "{n} items · {total duration}" 13px `#9a9a9a`. Last row: dashed 1px `rgba(255,255,255,0.28)` box with "+", "New playlist". Tapping a playlist plays it from the first item (an empty one opens the playlist drawer).
- **Bottom nav**: 64px, 3 equal columns, `#1b1b1b`, top border `rgba(255,255,255,0.08)`. Each: a 56×28 pill (radius 14, `rgba(255,255,255,0.14)` when selected) holding a 22px icon, label 12px/500 under it, 4px gap. Selected `#ffffff`, others `#9a9a9a`. Tabs: For you (house), Folders (folder), Playlists (playlist icon). Tapping the selected Folders tab again returns to the folder list.
- Tapping any media opens it in the player and hides Home.

### 1. Player (portrait)
- Video picture is letterboxed to fit inside the area above the controls. With no media, the centered text is `Click here to open media file.` (24px, "here" in `#9E9E9E`); tapping it opens the file browser.
- **Bottom shadow**: `icons/Shadow.png`, 1194×139, centered at the bottom. It fades with the controls.
- **Seek bar** (compact): 40px tall row. Track 10px tall, radius 5, `rgba(158,158,158,0.25)`, inset 6px; filled part `#9E9E9E`; thumb 20px white circle. Under it, position and duration at 13px bold, padded 12px.
- **Transport row** (76px tall, centered): Shuffle · Previous · Play/Pause (64px icon) · Next · Loop. Each cell is 72×48. Shuffle and Loop show a 4px white dot under the icon when active. Loop cycles off → single (`Single_Loop.svg`) → playlist (`Loop_Playlist.svg`).
- **Bottom bar** (52px, 5 equal columns): Menu (opens browser) · Speed label e.g. `2.0x ▾` (15px) · Volume · Fullscreen · Playlist. Icons 20–24px.
- **Top right**, right to left: **Close (X)** at `right:8`, Settings gear at `right:56`, Info at `right:104`, all `top:8`. The X (24px icon) stops playback, clears the current item and shows Home on the Folders tab. Both are 44×44 circles with a 22px icon. The active one gets a `rgba(255,255,255,0.14)` fill. Both fade with the controls.
- Pressed state for icon buttons: a radial highlight `rgba(255,255,255,0.12)` (closest-side circle).
- **Auto-hide**: while playing, controls fade out (opacity, 1s) after 3s without input. They stay visible while any panel, popup or menu is open, or while seeking.

### 2. Player (landscape / fullscreen)
- One row: left group (Menu, speed label), centered transport (44px cells, 24px gap, 56px play), right group (mute icon, 76px horizontal volume slider, volume icon, Fullscreen, Playlist).
- Seek row above: `position — track — duration`, 14px bold, padded 20px.

### 3. Portrait-video control bar (TODO 6)
When the video is portrait (e.g. `portrait.mp4`, 1080×1920), the video fills the full height of the screen and the controls sit on top of it. A `#121212` band behind the controls fades in and out with them so they stay readable. Jump: "Portrait video, control bar".

### 4. Seek-bar preview bubble (TODO 5b)
While you drag the seek bar, a bubble shows above the thumb: 168px wide, radius 8, `rgba(0,0,0,0.8)`, padding 4/4/6. It holds a 160×90 frame (letterboxed) and the time below at 14px bold white. It stays inside the screen edges (clamped) and sits 48px above the bar in portrait, 44px in landscape.

### 5. Settings panel (gear)
- Floating card: `right:5, top:56`, width = 90% of the screen in portrait, bottom stops above the controls. Background `rgba(18,18,23,0.94)`, radius 16, shadow `0 10px 30px rgba(0,0,0,.55), 0 2px 8px rgba(0,0,0,.4)`.
- Title `Settings` 18px, 56px header, padding 16px. Body padding 15px, sections 18px apart, section title 15px bold `#9E9E9E`.
- Row: min-height 48, label 15px, optional subtitle 12px `#9a9a9a`. Pressed `rgba(255,255,255,0.08)`, radius 6.
- Toggle: 36×20; track 14px tall, radius 7; thumb 20px circle with a shadow; animates over 0.15s.
- Choice row: current value 14px `#bbbbbb` and a chevron that turns 180° when open. It expands inline into radio options (40px rows, 18px ring, 8px dot).
- Sections and copy:
  - **Playback**: Speed (0.5x–2.5x); "Resume where it was left" — "Reopening the app brings the playlist back, paused at its position."; "Keep the screen on while playing" — "Paused, it turns off as usual."
  - **Files**: "Show hidden files" — "Names starting with a dot."; "Hold to open the item menu" 0.4 s / 0.6 s / 1.0 s
  - **Downloads**: Quality 1080p / 720p / 480p / Audio — "Saved in Download, one at a time."
  - **Conversions**: "Offer a 1080p copy" — "When a video past 1080p60 opens."; "Where the copy goes": Ask each time / Beside the original / In place of the original / In Movies/Reduzidos
  - **Language**: English / Português (Brasil)

### 6. Info panel (i), videos and images (TODO 4, 10)
- Same card geometry as Settings, but background `rgba(18,18,23,0.72)` and it sits under the controls (z-order). Title `Info`.
- Top row: a `Copied` hint (fades in for 1.5s) and a `Copy all` text button (36px, radius 18). Tapping any row also copies it.
- Rows: label column 36% wide, `#aaaaaa`, ellipsized; value `#ffffff`, wraps anywhere; 15px.
- Video sections: **File** (Name, Format/Source, Duration, Size), **Video** (Codec, Resolution, frame rate, bit rate, Decoder: e.g. "Hardware (MediaCodec c2.qti.avc.decoder)" or "Software (FFmpeg)" for heavy files), **Audio** (Codec AAC, Bit rate, Decoder), **Rendering** (Graphics API: OpenGL).
- Image sections: **File** (Name, Format, Size, Folder), **Picture** (Resolution, Orientation "As taken (EXIF)", Animated Yes/No), **Rendering**.

### 7. Speed and volume popups
- Speed: 96px wide list, `#2b2b2b`, radius 4, 40px rows, 15px; the current rate has a highlighted background. It opens above the speed label. Tapping outside closes it.
- Volume (portrait): vertical 56×200 card, `rgba(18,18,23,0.95)`, radius 12, at `bottom:56` above the volume button. Vertical track 10px, thumb 20px.

### 8. Side panels (file browser & playlist)
- The player stays behind. The browser slides in from the **left**, the playlist from the **right**. Portrait: 90% of the width, radius `0 16 16 0` (left) / `16 0 0 16` (right), background `rgba(18,18,23,0.94)`, shadow `±10px 0 32px rgba(0,0,0,.6), ±3px 0 10px rgba(0,0,0,.45)`. Landscape: full width, `#121217`, no radius or shadow.
- Motion: `transform` translateX ±105% → 0, 250ms `cubic-bezier(0.215,0.61,0.355,1)`. Tapping the scrim outside closes the panel.
- Padding: portrait `6 12 12`, landscape `6 20 0`. Children are 6px apart.
- **Header**: 36px row of icon buttons (32px max, 24px min, radius 4, 20px icon drawn as a mask in `#ffffff`, or `#9a9a9a` when inactive, 0.45 opacity when disabled). Active tab: `rgba(255,255,255,0.08)`. When the header shares the top edge with the X, gear and info buttons, it keeps 136px clear on the right.
  - Browser: Back · Up · **Files tab** · **Downloads tab** (badge) · **Conversions tab** (badge) · Open link · Search* · Sort* · View mode · Add folder* · Paste (only when the clipboard has something)* · Clear finished (Downloads/Conversions, when anything has finished). *Files tab only.
  - Badge: 14px `#9E9E9E` circle at the top right, 9px bold `#121212` count of running + queued items.
  - Playlist: Back · title `Playlist (n)` (16px bold, centered) · Loop · Search · Sort · View mode · Clear · Add folder · Add file.
- **View mode** cycles large → medium → small → list (icons square / grid-2x2 / grid-3x3 / list). Row heights: small 80 (70 landscape), medium 160 (110), large 130 for files, 146 for the playlist, 200 for downloads.
- **Places** (Files tab): a horizontal chip row, 30px, 13px medium uppercase; the selected chip is `rgba(255,255,255,0.14)`. Places: Storage, Movies, Download, Pictures, Music, DCIM, Termux.
- **Playlist tabs**: chips with the name (uppercase 13px), count (12px `#9a9a9a`), small equalizer bars when that playlist is playing, and a ✕ (26px circle) that closes it (hidden when only one is left). A `+` at the end creates "Playlist n".
- **Search**: a 40px filled field, `rgba(255,255,255,0.09)`, 2px white bottom border, ⌕ glyph, ✕ to clear. Placeholders: "Search the files" / "Search the playlist".
- **Tiles**: picture fills the tile. Extension badge at the top right, bold, black outline (text-shadow). For videos, a `▶ duration` chip. Bottom bar `rgba(0,0,0,0.7)` with the name and detail, an equalizer for the current item, and actions on the right (`+` / `✓` to add, `✕` to remove). The current item gets a 2px white ring.
- **List rows**: min 48px, radius 6, a 64×40 thumbnail, name 14px, detail 12px, extension, duration, action. Playlist list rows have a `≡` drag handle.
- Empty states (15px `#9a9a9a`, centered): "Nothing to play yet" · "Nothing downloaded yet" · "Nothing matches" · "Nothing to play here".
- **Toast**: inside the panel, `bottom:20`, inset 12, `rgba(0,0,0,0.8)`, radius 8, 14px, centered. It lasts 2.6–3.2s.

### 9. Add folder to playlist (TODO 3)
- In the browser, each folder row has a `+` on the right. Tapping it swaps the `+` for a 20px spinner (border 2.5px, `#9E9E9E` top/right, 0.9s linear spin), then a `✓`. The toast reads `{n} files from {Folder} added to "{Playlist}"`.
- From the playlist header, Add folder opens the browser on Movies with the toast `Tap + on a folder to add it to "{Playlist}"`.
- Folder row: 40px (64px in the large "feed" mode in portrait), open/closed folder icon (white when open, `#9E9E9E` when closed), name, `n files`. Tapping it expands the folder in place, and its files are indented 20px.

### 10. Scene preview on hold (TODO 5a)
Hold a video's **picture** for 200ms: the thumbnail cycles through 10 scenes, one every 200ms. In the prototype each scene is the fill with `brightness(0.55 + i·0.09) hue-rotate(i·14°)`; real builds use frames sampled at 10 equal points. A time chip shows at the top left (11px, `rgba(0,0,0,0.7)`), and a 3px `#9E9E9E` progress line runs along the bottom. Releasing stops it. Holding elsewhere on the tile opens the item menu.

### 11. Item context menu (TODO 7)
- Opens on hold (0.4/0.6/1.0s from settings) with a 10ms vibration, at the touch point, clamped to the screen. Width 280, `#424242`, radius 4, padding 8 0, shadow `0 12px 32px rgba(0,0,0,.6), 0 3px 10px rgba(0,0,0,.45)`.
- Header: the item name, 16px bold, `rgba(255,255,255,0.38)`, then a 1px `rgba(255,255,255,0.12)` divider. Items are 48px, 16px; the optional icon sits in a 56px column (24px). Hover `0.06` white, pressed `0.12`.
- Items in the browser: Play next · Add to the end of the playlist · (folder) Show this folder alone · Cut · Copy · Paste here (when the clipboard has something) · Info · Reduce to 1080p (heavy videos only) · Rename · Open in Files · Hide / Show again · Move to the trash · **Delete for good** (danger red).
- Items in the playlist: Play next · Move to the top · Move to the end · Remove from the playlist · Download (links) · Info · then the file actions above.
- Links only get Info after the playlist actions.
- Confirm dialog (for delete): a question at 16px, then Cancel and a red `#d32f2f` button (pressed `#b71c1c`).
- Rename dialog: title 18px bold, a 56px outlined input (2px `#9E9E9E`, radius 4), Cancel and Rename (disabled at 0.45 opacity). Enter submits.
- Info dialog (from the menu): label 12px `#9a9a9a` above a 15px value; Copy all (with the copy icon) and Close.

### 12. Reduce-to-1080p prompt (TODO 1)
- A dialog in the style of `ErrorPopup`: scrim `rgba(255,255,255,0.6)`, card `#1b1b21`, radius 16, padding 20, gap 12, shadow `0 16px 44px rgba(0,0,0,.55), 0 4px 12px rgba(0,0,0,.35)`.
- Shown when a video above 1080p60 opens (and "Offer a 1080p copy" is on), when a download finishes as a heavy file, or from the menu item "Reduce to 1080p".
- Titles: "Too heavy for the hardware decoder" (on open) / "Downloaded, but too heavy for the hardware decoder" / "Reduce to 1080p" (from the menu).
- Body (14px `#9a9a9a`): `"{name}" is {w} × {h}, {fps} fps. The phone decodes up to 1080p60 in hardware, so this one plays on the CPU and may stutter. Make a 1080p copy, up to 60 fps? It takes longer than the video lasts; the Conversions tab shows how long.` From the menu: `A 1080p copy of "{name}", up to 60 fps. It takes longer than the video lasts; the Conversions tab shows how long.`
- "Where should the copy go?" then pill choices (40px min, radius 20): `Beside the original, as "… [1080p].mp4"` · `In place of the original (it goes to the trash)` · `In Movies/Reduzidos`. If the setting is not "Ask each time", only that choice is shown.
- Dismiss button: "Play it as it is" (on open; plays and won't ask again for this file) / "Keep it as it is" / "Cancel".
- Picking a choice queues a conversion and shows a toast.

### 13. Conversions tab (TODO 2)
- 64px rows: a 72×44 thumbnail (or the movie icon at 0.5 opacity), title 14px, detail 12px, a 4px progress bar while running, and ✕ on the right.
- Detail by status: running `37% · 0.61× · 11 min left` · queued `Waiting` · done `3840 × 2160, 60 fps → 1920 × 1080` · cancelled `Cancelled` · failed: the error in `#FF6B6B` (e.g. "The app has no software decoder for AV1 (AV1 and VP9 only decode in hardware).").
- ✕ cancels running/queued items and removes finished ones. Tapping a finished row plays it. One runs at a time; the next queued one starts automatically.
- Empty: "Videos past 1080p60 reduced to 1080p show here. Hold a video and pick "Reduce to 1080p", or answer when one opens."

### 14. Downloads tab (TODO 8)
- Link field: 40px, filled `rgba(255,255,255,0.09)`, 1px `#9a9a9a` bottom border, placeholder "Link to save (YouTube…)", and a paste icon button inside. A 40×40 `#9E9E9E` download button sits next to it (0.45 opacity when the field is empty). An invalid link shows "That isn't a link." in `#ff8a80`.
- Quality dropdown (1080p / 720p / 480p / Audio): a `#424242` menu with 44px rows.
- "Download what's playing: {name}" row (30px, download icon) when the current media is a link.
- Footnote: "Saved in Download, one at a time." (12px `#9a9a9a`).
- Items use the tile/list views with **large thumbnails** (200px rows in large mode). Detail: `42% of 312.4MiB · 4.12MiB/s · 0:44 left` · `Waiting` (tile at 0.55 opacity) · `Done · 48.2 MB` · `Cancelled` · the yt-dlp error text in `#ff8a80`. A 3px progress line runs on top of the tile bar. Finished items get `+` (add to playlist) next to ✕. Tapping a finished item plays it.

### 15. Link thumbnails (TODO 9)
Link items (e.g. YouTube) show the video's thumbnail in tiles and list rows, like local files. They show their duration chip and use the `mp4` badge. Jump: "Link thumbnails" (playlist, medium view).

### 16. Open link dialog
Title "Open a link" (18px, centered), a 56px outlined input with placeholder `https://…`, the error "That is not a link." in `#FF6B6B`, then Cancel and Open (`#9E9E9E`, 0.45 opacity when disabled).

### 17. Clear playlist dialog
"Clear the playlist?" with Cancel and Clear.

---

## Interactions & behavior (summary)
- Tapping the video toggles the controls. Any input resets the 3s hide timer.
- Seek: pointer down/move/up on the track; the bubble shows only while dragging.
- Hold timing: scene preview at 200ms (on the picture), item menu at the hold time from settings.
- Settings and Info are mutually exclusive, and opening either closes the side panels.
- Next/Prev follow shuffle and loop. At the end of the list it stops unless loop is set to playlist.
- Opening a heavy video pauses it and shows the reduce prompt, unless that file was already declined or the setting is off.
- Downloads and conversions are FIFO queues with one running at a time. The header badge counts running + queued.
- Cut/copy put the file in a clipboard, which shows the Paste header button and the "Paste here" menu item. Cut removes the source after the paste.

## State (as modeled in the prototype)
`home` (bool), `homeTab` (foryou / files / playlists), `homeFolder`, `homeSearch` (null = closed), `orient`, `fs`, `pls[] {name, items[]}`, `pl` (shown), `playPl`/`cur` (playing), `playing`, `pos`, `rate` (index into 0.5–2.5), `vol`, `shuffle`, `loop` (0/1/2), `ctrl` (visible), `settings`, `info`, `prefs {keepOn, resume, hold, offerReduce, dest, lang}`, `seek`, `ratePop`, `volPop`, `drawer` (null / browser / playlist), `tab` (0 files / 1 downloads / 2 conversions), `place`, `expanded{}`, `browserMode` and `playlistMode`, `searchOpen`/`search`, `clip {id, cut}`, `showHidden`, `scene {key, i}`, `toast`, `menu`, `sortMenu`, `popup {type: reduce|confirm|rename|info|url|clear}`, `downloads[] {status: running|queued|done|failed|cancelled, progress, size}`, `convs[]` (same statuses), `declined{}`, `added{}`, `adding{}`.

## Design tokens
- Ground `#121212`; panels `rgba(18,18,23,0.94)` (Info `0.72`); landscape panel `#121217`; dialog `#1b1b21`; menus `#424242`; speed popup `#2b2b2b`; thumbnail placeholder `#2a2a2a`
- Accent / filled `#9E9E9E`; track `rgba(158,158,158,0.25)`; text `#ffffff`; secondary `#9a9a9a`, `#aaaaaa`, `#bbbbbb`; disabled 0.45 opacity
- Overlays: hover `rgba(255,255,255,0.06)`, pressed `0.08–0.12`, selected `0.14`; dividers `0.12`; scrim `rgba(255,255,255,0.6)`; dark chips `rgba(0,0,0,0.7–0.8)`
- Errors `#FF6B6B` / `#ff8a80`; danger `#d32f2f` (pressed `#b71c1c`)
- Type: Roboto 400/500/700. Sizes 9, 11, 12, 13, 14, 15, 16, 18, 24
- Radii: 3 (chips), 4 (menus, buttons, inputs), 5 (tracks), 6 (rows), 8 (toasts, bubble), 12 (volume card), 16 (panels, dialogs), 18–20 (pill buttons)
- Touch targets ≥ 44 for icon buttons; menu rows 48
- Motion: panel slide 250ms `cubic-bezier(0.215,0.61,0.355,1)`; control fade 1s; toggles/chevrons 0.15s; "Copied" 0.2s

## Assets
`icons/house.svg` and `icons/x.svg` (Lucide) were added for Home and Close. `icons/` holds the app's own dark-theme SVGs (from the repo's icon set) plus a few Lucide-style line icons added for the new items (`cut`, `copy`, `paste`, `download`, `link`, `shrink`, `search`, `settings`, `chevron-down`, `arrow-left`, `arrow-up`, `folder_open/closed`, `grid-2x2`, `grid-3x3`, `square`, `list`). Prefer the repo's existing icons where they match. `Shadow.png` is the repo's bottom gradient. Media pictures are flat color/gradient stand-ins for the test files.

## Files
- `QtMediaPlayer.dc.html`: the prototype (template + logic in one file)
- `android-frame.jsx`: the device frame used only for presentation
- `support.js`: the prototype runtime
- `icons/`: icons used
- `_ds/…`: styles for the prototype's side panel only (not part of the app design; the page around the phone is shown in dark mode)

## Screen map (repo files)
- Home: new screen (suggested `MediaPlayer/HomeScreen.qml`), reusing `MediaTile.qml` / `FolderRow.qml` and the playlist model
- Player: `MediaPlayer/Main.qml`, `MediaControls/PlaybackControl.qml`, `PlaybackSeekControl.qml`, `BarButton.qml`, `CustomSlider.qml`, `PlaybackRateControl.qml`, `AudioControl.qml`, `Config/Config.qml`
- Settings / Info: `MediaPlayer/SettingsInfo.qml`, `MetadataInfo.qml`, `src/mediainfo.cpp`
- File browser: `FileBrowserPanel.qml`, `MediaTile.qml`, `MediaLine.qml`, `FolderRow.qml`, `HeaderButton.qml`, `ExtBadge.qml`, `SceneThumbnail.qml`, `SearchField.qml`, `ViewButton.qml`
- Playlist: `PlaylistInfo.qml`, `EqualizerBars.qml`
- Downloads: `DownloadsView.qml`, `src/downloadmanager.cpp`
- Conversions: `ReductionsView.qml`, `src/reducemanager.cpp`
- Menu & dialogs: `ItemActions.qml`, `SmoothMenu.qml`, `src/fileactions.cpp`, `ReducePrompt.qml`, `UrlPopup.qml`, `ErrorPopup.qml`
