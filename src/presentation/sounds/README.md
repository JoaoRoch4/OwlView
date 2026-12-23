# Os sons do app

Uma pasta por situação (o usuário, 2026-12-23: "cria várias pastas para várias situações para colocar um som"). Ponha um `.mp3`, `.wav`, `.flac`, `.m4a` ou `.ogg` na pasta e rode o `maestro B`: ele faz o `.opus`, junta tudo na `libsounds.a` e ela vai no app. Nenhum código muda.

| Pasta | Quando toca |
|---|---|
| `advance/` | um passo à frente: uma aba, uma pasta, uma gaveta, o player |
| `back/` | um passo de volta |
| `click/` | um botão que não faz nada do resto desta tabela |
| `menu/` | um menu ou uma janela abre |
| `switch-on/` | uma chave das Configurações liga |
| `switch-off/` | uma chave das Configurações desliga |
| `downloaded/` | um download termina |
| `converted/` | uma conversão para 1080p termina |
| `removed/` | um arquivo ou uma pasta é apagado |
| `failed/` | um erro: a janela de erro, um download ou uma conversão que falha |
| `start/` | o app abre |

- **Pasta vazia:** a situação fica sem som próprio (um botão que abre um menu, por exemplo, faz o clique).
- **Mais de um som na pasta:** tocam um de cada vez, em ordem de nome. Para trocar um som, apague o `.opus` antigo.
- **O volume** é o app que nivela, e o silêncio das pontas o maestro corta.
- **No git** vai só o `.opus`; o áudio original fica no aparelho (o `.gitignore`), porque a licença do Pixabay não deixa distribuí-lo sozinho. Um som de outra pessoa pede uma linha de crédito no `README.md` do projeto.
- **Uma situação nova** é uma pasta, uma linha da tabela `kFolders` (`sounds.cpp`) e um `UiSounds.play(…)` onde ela acontece.
