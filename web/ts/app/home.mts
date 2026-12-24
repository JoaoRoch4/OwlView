// SPDX-License-Identifier: BSD-3-Clause
/** The home screen's lists, the file browser, the searches and the tags. */

import type { Double, Json, Kind, Values } from '../doubles.mts';
import {
  fileAt,
  files,
  folders,
  inFolder,
  KIND,
  type MediaFile,
  orders,
  resolutionOf,
  rowsOf,
  sizeText,
  thumbnailOf,
} from './files.mts';

const DAYS = ['Hoje', 'Ontem'];
const agoText = (age: number): string => DAYS[age] ?? `Há ${age} dias`;

function item(file: MediaFile, progress = -1): Values {
  return {
    $type: 'homeItem',
    source: file.source,
    name: file.name,
    subtitle: `${agoText(file.age)} · ${sizeText(file.bytes)}`,
    thumbnail: thumbnailOf(file.source),
    aspect: file.width / file.height,
    durationMs: file.durationMs,
    progress,
    isNew: file.age < 2,
    kind: file.kind,
    ext: file.ext,
    chip: file.ext.toUpperCase(),
    resolution: resolutionOf(file),
  };
}

function folderItem(url: string, name: string): Values {
  const held = inFolder(url);
  const bytes = held.reduce((sum, one) => sum + one.bytes, 0);
  return {
    $type: 'homeFolder',
    url,
    name,
    count: held.length,
    sizeBytes: bytes,
    summary: `${held.length} arquivos · ${sizeText(bytes)}`,
    isNew: held.some((one) => one.age < 2),
  };
}

const allFolders = (): Values[] => folders.map((one) => folderItem(one.url, one.name));

const itemRows = (all: readonly MediaFile[]): Values[] =>
  all.map((one) => ({ item: item(one), folder: null, aspect: one.width / one.height }));

const visible = files.filter((one) => one.kind !== KIND.audio);

function sort(all: readonly MediaFile[], feed: Double): MediaFile[] {
  const by = orders[feed.count('sortKey')] ?? (() => 0);
  const made = [...all].sort(by);
  return feed.values['ascending'] === false ? made.reverse() : made;
}

function fill(feed: Double, stream: string, all: readonly MediaFile[]): void {
  feed.at(stream)?.set('rows', itemRows(sort(all, feed)));
}

const found = (text: string): MediaFile[] =>
  files.filter((one) => `${one.name}.${one.ext}`.toLowerCase().includes(text.toLowerCase()));

/** HomeFeed's own arithmetic (homefeed.cpp): the masonry's columns on show. */
function layOut(feed: Double): void {
  const masonry = feed.count('view') === 0;
  const columns = feed.count('columns');
  const upright = feed.values['upright'] !== false;
  feed.set('masonry', masonry);
  feed.set('masonryColumns', masonry && !(columns > 1 && !upright) ? columns : 0);
}

const streams: Readonly<Record<string, () => Values[]>> = {
  recommendedStream: () => itemRows([...visible].sort(orders[4])),
  folderList: () => allFolders().map((one) => ({ item: null, folder: one, aspect: 1 })),
  // The last: the rows above it in For you are its header, which grows first.
  allMedia: () => itemRows([...visible].sort((a, b) => a.age - b.age)),
};

const sourcesIn = (self: Double): Json =>
  rowsOf(self.values['rows']).map((one) => {
    const held = one['item'];
    return held !== null && typeof held === 'object' && 'source' in held ? held.source : '';
  });

/** The browser's folders on show, each open or not. */
const opened = new Set<string>();

function browserRows(showHidden: boolean, text: string): Values[] {
  const rows: Values[] = [];
  for (const one of folders) {
    const held = inFolder(one.url).filter((file) =>
      `${file.name}.${file.ext}`.toLowerCase().includes(text.toLowerCase()),
    );
    if (text !== '' && held.length === 0) continue;
    const expanded = opened.has(one.url) || text !== '';
    rows.push({
      name: one.name,
      url: one.url,
      kind: KIND.folder,
      isFolder: true,
      depth: 0,
      expanded,
      count: held.length,
      thumbnail: '',
      aspect: 1,
      ext: '',
      duration: -1,
    });
    if (!expanded) continue;
    rows.push(
      ...held.map((file) => ({
        name: `${file.name}.${file.ext}`,
        url: file.source,
        kind: file.kind,
        isFolder: false,
        depth: 1,
        expanded: false,
        count: 0,
        thumbnail: thumbnailOf(file.source),
        aspect: file.width / file.height,
        ext: file.ext,
        duration: file.durationMs,
      })),
    );
  }
  void showHidden;
  return rows;
}

const browse = (self: Double): void =>
  self.set('rows', browserRows(self.values['showHidden'] === true, self.text('search')));

const TAGS: readonly (readonly [name: string, ns: string, uses: number])[] = [
  ['pôr do sol', 'general', 42],
  ['praia', 'general', 37],
  ['coruja', 'character', 18],
  ['estúdio aurora', 'creator', 12],
  ['viagem 2026', 'series', 64],
  ['preto e branco', 'general', 9],
  ['4k', 'meta', 21],
];

/** What the scan of the phone finds. */
const scanned = (): Values => ({
  continueWatching: visible
    .filter((one) => one.kind === KIND.video)
    .slice(0, 4)
    .map((one, index) => item(one, 0.2 + 0.17 * index)),
  recentlyAdded: visible.filter((one) => one.age < 9).map((one) => item(one)),
  recommended: [...visible].sort(orders[4]).map((one) => item(one)),
  folders: allFolders(),
  scanning: false,
});

export const homeKinds: Readonly<Record<string, Kind>> = {
  HomeFeed: {
    first: (self) => {
      // The files come after the first frame, as the app's scan brings them.
      setTimeout(() => {
        for (const [name, value] of Object.entries(scanned())) self.set(name, value);
        for (const name of Object.keys(streams)) self.at(name)?.set('rows', streams[name]?.() ?? []);
      }, 300);
      return {
      scanning: true,
      sortKey: 1,
      ascending: false,
      view: 0,
      columns: 0,
      upright: true,
      masonry: true,
      masonryColumns: 0,
      names: true,
      bare: false,
      minTerms: 0,
      searchKind: '',
      };
    },
    wrote: { view: layOut, columns: layOut, upright: layOut },
    calls: {
      showFolder: (self, [folder]) => fill(self, 'folderFiles', inFolder(String(folder))),
      searchFor: (self, [text]) => {
        fill(self, 'searchResults', found(String(text)));
        self.set('titleMatches', found(String(text)).length);
      },
      endSearch: (self) => self.at('searchResults')?.set('rows', []),
      sortBy: (self, [key, ascending]) => {
        self.set('sortKey', key ?? 0);
        self.set('ascending', ascending ?? true);
        fill(self, 'allMedia', visible);
      },
      nextView: (self) => {
        const order = [0, 6, 1, 3];
        self.set('view', order[(order.indexOf(self.count('view')) + 1) % order.length] ?? 0);
        layOut(self);
      },
      folder: (_, [folder]) => inFolder(String(folder)).map((one) => item(one)),
      search: (_, [text]) => found(String(text)).map((one) => item(one)),
      playlistSummary: (_, [count, ms]) => {
        const minutes = Math.round(Number(ms) / 60_000);
        const time = minutes >= 60 ? `${Math.floor(minutes / 60)} h ${minutes % 60} min` : `${minutes} min`;
        return Number(ms) > 0 ? `${Number(count)} itens · ${time}` : `${Number(count)} itens`;
      },
    },
  },
  HomeStream: {
    first: () => ({ rows: [], total: 0, hasMore: false }),
    calls: { allSources: sourcesIn, viewableSources: sourcesIn },
  },
  FileBrowser: {
    first: () => ({
      folderName: 'Armazenamento',
      folderUrl: 'file:///storage/emulated/0',
      canGoUp: false,
      places: [
        { name: 'Armazenamento', url: 'file:///storage/emulated/0', termux: false },
        { name: 'Cartão de memória', url: 'file:///storage/1234-ABCD', termux: false },
        { name: 'Termux', url: 'file:///data/data/com.termux/files/home', termux: true },
      ],
      place: 0,
      hasAccess: true,
      rows: browserRows(false, ''),
    }),
    wrote: { search: browse, showHidden: browse },
    calls: {
      toggle: (self, [at]) => {
        const url = String(rowsOf(self.values['rows'])[Number(at)]?.['url'] ?? '');
        if (!opened.delete(url)) opened.add(url);
        browse(self);
      },
      openPlace: (self, [at]) => self.set('place', at ?? 0),
      refresh: browse,
      shownFiles: (self) =>
        rowsOf(self.values['rows'])
          .filter((one) => one['isFolder'] !== true)
          .map((one) => one['url'] ?? ''),
    },
  },
  SavedSearches: {
    first: () => {
      const recent = ['praia', 'corujas', 'viagem'].map((text) => ({ text, kind: '', minTerms: 0 }));
      return { recent, favorites: recent.slice(0, 1), listed: recent };
    },
    calls: { isFavorite: (_, [search]) => JSON.stringify(search).includes('praia') },
  },
  TagBrowser: {
    first: () => ({
      rows: TAGS.map(([name, ns, uses]) => ({ name, label: name, ns, uses, mark: 0 })),
      spaces: ['general', 'creator', 'character', 'series', 'meta'].map((id) => ({
        id,
        count: TAGS.filter((one) => one[1] === id).length,
        on: false,
      })),
      total: TAGS.length,
      shown: TAGS.length,
    }),
  },
  TagSuggestions: {
    wrote: {
      text: (self, text) => {
        const last = String(text).split(/\s+/).at(-1) ?? '';
        self.set(
          'hints',
          TAGS.filter(([name]) => last !== '' && name.startsWith(last)).map(([name, ns, uses]) => ({
            name,
            ns,
            uses,
          })),
        );
      },
    },
  },
  FileActions: {
    calls: {
      actionsFor: (_, [url]) => actions(fileAt(String(url)) === undefined),
      actionsForMany: () => actions(false),
      durationOf: (_, [url]) => fileAt(String(url))?.durationMs ?? -1,
      fileName: (_, [url]) => decodeURI(String(url)).split('/').at(-1) ?? '',
    },
  },
};

function actions(folder: boolean): Json {
  const one = (key: string, text: string, icon = '', ask = '', danger = false): Values => ({
    key,
    text,
    icon,
    ask,
    question: ask === 'confirm' ? 'Apagar de vez? Não dá para desfazer.' : '',
    danger,
  });
  return [
    one('next', 'Tocar em seguida'),
    ...(folder ? [] : [one('addTo', 'Adicionar a uma playlist…')]),
    one('cut', 'Recortar', 'cut'),
    one('copy', 'Copiar', 'copy'),
    one('info', 'Informações', '', 'info'),
    one('rename', 'Renomear', '', 'name'),
    one('hide', 'Ocultar'),
    one('trash', 'Mover para a lixeira'),
    one('delete', 'Apagar de vez', '', 'confirm', true),
  ];
}
