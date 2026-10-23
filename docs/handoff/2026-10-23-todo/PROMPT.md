Leia `CLAUDE.md`, `TODO.md` e `design_handoff_qtmediaplayer_todo/README.md` antes de começar.

A pasta `design_handoff_qtmediaplayer_todo/` traz um protótipo em HTML (`QtMediaPlayer.dc.html`, abra com `npx serve design_handoff_qtmediaplayer_todo`) e um README com medidas, cores, textos e comportamento de cada tela. O HTML é referência de design, não é código para copiar: implemente em QML/C++ seguindo os padrões do projeto (`Config/Config.qml`, `BarButton`, `CustomSlider`, `SmoothMenu`, `ErrorPopup`, `MediaTile`, `FolderRow`…). Mantenha o tema atual (`#121212`, Material, destaques cinza, Roboto); ignore o design system "Industry", que só estiliza a moldura do protótipo.

Faça nesta ordem, um commit por item, e marque cada um no `TODO.md`:

1. **Tela inicial** (README §0), nova `MediaPlayer/HomeScreen.qml`: abre em tela cheia quando o app inicia, acima do player. Barra inferior com três abas: For you (continuar assistindo com progresso, adicionados recentemente, recomendados), Folders (lista de pastas → grade da pasta; "Browse storage" abre o `FileBrowserPanel` atual) e Playlists (capa, contagem, duração, "New playlist"). Busca em todas as mídias no topo. Tocar numa mídia toca no player e esconde a Home. Use os modelos que já existem (playlist, pastas, posição salva para "continuar assistindo"); se faltar dado (recomendação, data de adição), deixe uma regra simples e anote no TODO.
2. **Botão X** no canto superior direito do player (README §1): para o vídeo, limpa o item atual e volta para a Home na aba Folders. Engrenagem e "i" passam para a esquerda dele (right 56 e 104); o cabeçalho das gavetas reserva 136 dp à direita.
3. Depois, os itens do TODO que o README cobre e ainda estão abertos (reduzir para 1080p, aba Conversões, menu do item, Downloads, miniaturas de links, prévia de cenas, barra para vídeo em pé, Info para imagens, adicionar pasta), conferindo cada tela com o protótipo.

Ao terminar cada item: `qmllint` sem avisos novos, build com `buildApk.py`, e teste em retrato e paisagem. Se algo do README conflitar com o código ou com o `TODO.md`, pergunte antes de decidir.
