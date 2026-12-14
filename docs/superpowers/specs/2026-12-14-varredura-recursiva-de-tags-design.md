# Varredura recursiva de tags e as tags do banco na Info (desenho curto)

Aprovado pelo usuário em 2026-12-14 ("ok, ok e adicione …"), com o botão "Refazer tudo".

2026-12-14, thread "Build the tags window". Pedido do usuário: "ver as tags do video em si tambem" ("pode ser dentro da info"), "adiciona uma analise recursiva das tags ja existentes" (todas as subpastas, sem o limite do índice), "B e pode ficar nas configuracoes na aba arquivos", "vc tambem vai precisar do ibh para achar os posts online".

## Para quê

A janela de tags (`TagWindow.qml`, desenho de 2026-12-09) e a pesquisa por tags só enxergam o que está no `media.db`. Hoje ele recebe tags de dois jeitos: o `MediaIndex`, que lê as tags de dentro dos arquivos, mas só até 3 níveis de pasta nas 5 raízes de mídia; e o `TagScan` ("Buscar tags", na aba do Image Board Helper), que pergunta à API do rule34, mas só para os arquivos que o índice achou. Uma coleção guardada fundo (`Download/rule34/2025/artista/…`) fica de fora dos dois. E a Info de um vídeo mostra só as tags de dentro do arquivo, não as que o app guardou no banco (um download do ⬇ App cujas tags vieram do post).

## Objetivos

1. Uma varredura que desce em **todas** as subpastas de uma pasta escolhida (ou do armazenamento inteiro) e, para cada arquivo de mídia sem tags com tipo no banco:
   - lê as tags de dentro do arquivo (o mesmo `readFileTags` do índice) e as guarda (`putFileTags`);
   - se ainda faltar, acha o post online pela chave do rule34 que o Image Board Helper entrega (o `TagScan` de hoje: `keyOf` → `lookUp` → `importPost`, com 1 s entre pedidos).
2. O controle fica em **Configurações → Arquivos**: a pasta (ou "Todo o armazenamento"), o botão Buscar tags / Parar e o progresso.
3. A Info mostra as tags do arquivo **e** as do banco, juntas, sem repetir.

## Fora do escopo

- Editar tags à mão (fica para depois; o cartão foi fechado em "só ver e pesquisar primeiro").
- Mudar o `MediaIndex` (a abordagem A, abaixo).
- Como achar o post pelo nome do arquivo (o id, o md5): é da thread "Sincronizar repo OwlView" (`owl::library::post::postNamed`, branch `claude/project-thread-ru8orc`). Esta usa o `postNamed()` dela e não escreve expressões regulares novas.

## Abordagens

- **A. Esticar o `MediaIndex`:** tirar o limite de 3 níveis. Simples, mas toda caminhada do índice (a cada abertura do app) passaria a descer o armazenamento inteiro, e a Home ficaria mais lenta para todo mundo.
- **B. Uma varredura à parte, sob pedido (a escolhida pelo usuário):** o `TagScan` ganha uma fonte recursiva e a leitura das tags de dentro do arquivo. Só roda quando o usuário aperta o botão, numa thread própria; o índice não muda.

## O desenho (B)

**A fonte.** O `TagScan` deixa de receber a lista pronta do `media_index.media()` e passa a receber uma raiz: uma pasta escolhida pelo seletor de pastas do Android (o `TreePicker` com um propósito novo, como as pastas de download) ou o armazenamento inteiro (`FileBrowser::storagePath()`), guardada nas configurações. A caminhada é feita na thread do worker (nunca na da interface), com `QDirIterator` recursivo, sem seguir links simbólicos, pulando pastas ocultas (começam com `.`) e `Android/data` e `Android/obb`, e só com as extensões de mídia do índice. O `total` é conhecido ao fim da caminhada, antes do primeiro arquivo.

**Cada arquivo**, nesta ordem:
1. Já tem tags com tipo no banco (`typed(tagsOf)`): pula.
2. `tagsReadAt(path)` diferente do `modified` do arquivo: lê as tags de dentro (`readFileTags`) e as guarda (`putFileTags`). Se agora tem tags com tipo, conta como marcado, sem rede.
3. Com a chave do rule34: o caminho de hoje (`keyOf`, `lookUp`, `importPost` com `writeTags=true` e `TagWrite::kSafe`, 1 s entre pedidos). Sem chave, para no passo 2.

**A tela** (Configurações → Arquivos, `page-files`), sob um título "Tags":
- uma linha com a pasta ("Todo o armazenamento" ou o nome da pasta) que abre o seletor;
- o botão Buscar tags / Parar, sempre habilitado (as tags de dentro dos arquivos não pedem chave);
- o progresso: "%1 de %2 arquivos · %3 com tags", e, sem a chave, "Sem a chave do rule34: só as tags de dentro dos arquivos".
O "Buscar tags" de hoje, na aba do Image Board Helper, fica onde está (o usuário, 2026-12-14: "deixa o botao onde ja esta"), com a fonte de hoje (os arquivos do índice).

**Refazer tudo com um banco novo** (o usuário, 2026-12-14: "adicione um botao para refazer tudo com db novo"): um segundo botão na mesma seção, "Refazer tudo", com uma confirmação. Ele:
1. para a varredura e o índice se estiverem rodando;
2. fecha o `media.db`, renomeia-o para `media.db.bak` (substitui o `.bak` anterior; uma cópia só) e abre um banco novo, vazio, com o esquema atual (`MediaDb::reset()`, sob a trava, fora da thread da interface);
3. pede uma caminhada nova do índice e, quando ela acaba, roda a varredura recursiva da pasta escolhida.
O `.bak` é o caminho de volta se algo der errado: o banco guarda também os posts dos downloads do ⬇ App, que só voltam pelas tags de dentro dos arquivos ou pela busca online. O cache da janela de tags (`tags.json`) é refeito pelo carimbo do banco novo.

**A Info.** O `InfoReader::read` (que já roda fora da thread da interface) junta às tags de `fi::readTags` as de `MediaDb::tagsOf({path})`, sem repetir o par (tipo, nome); as de dentro do arquivo vêm primeiro.

**Testes** (regra do projeto: pela tela também):
- `tst_tagscan`: uma árvore em pasta temporária com 5 níveis, uma pasta oculta e um link simbólico; confere quais arquivos a caminhada acha, que as tags de dentro entram sem rede, que sem chave nenhum pedido sai, e que Parar para.
- uma prova pela tela em Configurações → Arquivos: o botão, o progresso e a troca para Parar.
- `tst_mediadb`: `reset()` deixa um banco vazio que aceita escrita e o antigo em `media.db.bak`.
- uma prova pela tela do "Refazer tudo": a confirmação, e que Cancelar não muda nada.
- `tst_inforeader` (ou o que lê a Info): um arquivo com tags no banco e outras dentro dele mostra as duas, sem repetir.

## Decisões minhas (para o usuário conferir)

- O padrão é "Todo o armazenamento" até o usuário escolher uma pasta.
- Arquivo que o post online não achou não é lembrado: a próxima varredura pergunta de novo (aprovado pelo usuário, "ok").
- Sem a chave, a varredura só lê as tags de dentro dos arquivos (aprovado, "ok").
- "Refazer tudo" guarda o banco antigo como `media.db.bak` em vez de apagá-lo.

## Para o construtor conferir

- A pesquisa (`MediaDb::candidates`) só devolve "os arquivos que uma caminhada achou". Um arquivo abaixo do nível 3 precisa do registro de fatos (`putFiles`) para a busca e a janela de tags o acharem; confira se a próxima caminhada do índice não o apaga por não tê-lo visto, e, se apagar, marque-o como da varredura.
- A ordem com a outra thread: ela muda só o `PostKey`, o fim do `keyOf()` e as linhas depois do `lookUp()`. Comece depois do merge dela, ou faça o merge do branch dela antes.
