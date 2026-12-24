// SPDX-License-Identifier: BSD-3-Clause
/** The drawer's lists: history, online, device, the playlists, their search. */

import { type Double, find, type Json, type Kind, type Values } from '../doubles.mts';
import { fileAt, files, KIND, links, orders, row, rowsOf, strings } from './files.mts';

const sources = (list: Double): string[] => rowsOf(list.values['rows']).map((one) => String(one['source']));

function show(list: Double, all: readonly string[]): void {
  list.set('rows', all.map(row));
  if (list.kind === 'PlaylistModel') refreshLibrary(list.parent);
}

function refreshLibrary(library: Double | undefined): void {
  if (library?.kind === 'PlaylistLibrary') library.set('rows', playlists.map(playlistRow));
}

function moved(list: Double, from: number, to: number): void {
  const all = sources(list);
  const [taken] = all.splice(from, 1);
  if (taken === undefined) return;
  all.splice(to, 0, taken);
  show(list, all);
}

function sorted(list: Double, key: number, ascending: boolean): string[] {
  const by = orders[[0, 0, 1, 2, 3, 3, 4][key] ?? 0];
  const all = sources(list).sort((a, b) => {
    const [first, second] = [fileAt(a), fileAt(b)];
    return first && second && by ? by(first, second) : 0;
  });
  return ascending ? all : all.reverse();
}

/** What every list answers. */
export const listCalls: NonNullable<Kind['calls']> = {
  source: (self, [at]) => sources(self)[Number(at)] ?? '',
  name: (self, [at]) => rowsOf(self.values['rows'])[Number(at)]?.['name'] ?? '',
  indexOf: (self, [source]) => sources(self).indexOf(String(source)),
  remove: (self, [at]) => show(self, sources(self).filter((_, index) => index !== Number(at))),
  clear: (self) => show(self, []),
  move: (self, [from, to]) => moved(self, Number(from), Number(to)),
};

function list(title: string, all: readonly string[], more: Values = {}): Values {
  return { title, reorderable: false, clearable: true, addable: false, rows: all.map(row), ...more };
}

interface Playlist {
  name: string;
  readonly role: string;
  readonly start: readonly string[];
}
const pick = (test: (one: (typeof files)[number]) => boolean): string[] =>
  files.filter(test).map((one) => one.source);
const playlists: Playlist[] = [
  { name: 'Para ver depois', role: 'playlist0', start: pick((one) => one.kind === KIND.video) },
  { name: 'Viagem', role: 'playlist1', start: pick((one) => one.folder.includes('Viagem')) },
  { name: 'Música', role: 'playlist2', start: pick((one) => one.kind === KIND.audio) },
];
let made = playlists.length;

function playlistRow(one: Playlist): Values {
  const held = lists.get(one.role);
  const all = held === undefined ? one.start : sources(held);
  return {
    name: one.name,
    count: all.length,
    durationMs: all.reduce((sum, source) => sum + Math.max(0, fileAt(source)?.durationMs ?? 0), 0),
    cover: all[0] === undefined ? '' : String(row(all[0])['thumbnail']),
    isPlaying: held !== undefined && held.values['currentIndex'] !== -1,
  };
}

/** The playlists' objects, by their name in the library. */
const lists = new Map<string, Double>();

const queueCalls: NonNullable<Kind['calls']> = {
  ...listCalls,
  append: (self, [more]) => {
    const all = sources(self);
    show(self, [...all, ...strings(more)]);
    return all.length;
  },
  appendNew: (self, [more]) => {
    const all = sources(self);
    const added = strings(more).filter((one) => !all.includes(one));
    show(self, [...all, ...added]);
    return added.length;
  },
  holds: (self, [source]) => sources(self).includes(String(source)),
  insertAfterCurrent: (self, [source]) => {
    const all = sources(self);
    const at = self.count('currentIndex') + 1;
    all.splice(at, 0, String(source));
    show(self, all);
    return at;
  },
  sort: (self, [key, ascending]) => show(self, sorted(self, Number(key), ascending === true)),
  shuffleOrder: (self) => show(self, sorted(self, 6, true)),
  reverse: (self) => show(self, sources(self).reverse()),
};

function entries(library: Double | undefined): Json {
  const playlistTabs = library === undefined ? [] : playlists.map(playlistRow);
  return [
    { key: 'history', title: 'Histórico', icon: 'history', count: -1 },
    { key: 'online', title: 'Online', icon: 'globe', count: -1 },
    { key: 'device', title: 'Dispositivo', icon: 'smartphone', count: -1 },
    ...playlistTabs.map((one, index) => ({
      key: String(index),
      title: String(one['name']),
      icon: '',
      count: Number(one['count']),
    })),
  ];
}

function showTab(self: Double, tab: string): void {
  const library = find(self.count('library'));
  const list =
    tab === 'history' || tab === 'online' || tab === 'device'
      ? self.at(tab)
      : playlistAt(library, Number(tab));
  self.set('shownTab', tab);
  self.set('current', tab);
  self.set('shownList', list?.number ?? 0);
  self.set('addTarget', list?.kind === 'PlaylistModel' ? list.number : 0);
}

function playlistAt(library: Double | undefined, at: number): Double | undefined {
  const one = playlists[at];
  if (library === undefined || one === undefined) return undefined;
  if (!lists.has(one.role)) library.set('shown', one.role);
  return lists.get(one.role);
}

function shownBySearch(self: Double): string[] {
  const list = find(self.count('list'));
  const text = self.text('text').toLowerCase();
  return rowsOf(list?.values['rows'])
    .filter((one) => String(one['name']).toLowerCase().includes(text))
    .map((one) => String(one['source']));
}

export const listKinds: Readonly<Record<string, Kind>> = {
  HistoryList: {
    first: () =>
      list('Histórico', [
        ...pick((one) => one.age < 5),
        ...links.slice(0, 1).map((one) => one.source),
      ]),
    calls: listCalls,
  },
  OnlineList: { first: () => list('Online', links.map((one) => one.source)), calls: listCalls },
  DeviceList: {
    first: () => list('Dispositivo', pick(() => true), { clearable: false }),
    calls: listCalls,
  },
  MediaList: { calls: listCalls },
  PlayQueue: { first: () => list('Fila', [], { currentIndex: -1 }), calls: queueCalls },
  SnapshotQueue: { first: () => list('Fila', [], { currentIndex: -1 }), calls: queueCalls },
  PlaylistModel: {
    first: (self) => {
      const one = playlists.find((held) => held.role === self.role);
      if (one !== undefined) lists.set(one.role, self);
      return list(one?.name ?? '', one?.start ?? [], {
        reorderable: true,
        addable: true,
        currentIndex: -1,
        viewTop: 0,
      });
    },
    calls: queueCalls,
  },
  PlaylistLibrary: {
    first: () => ({ rows: playlists.map(playlistRow), shownIndex: 0, playingIndex: -1, playing: 0 }),
    calls: {
      at: (_, [at]) => playlists[Number(at)]?.role ?? '',
      create: (self) => {
        playlists.push({ name: `Playlist ${made + 1}`, role: `playlist${made}`, start: [] });
        made += 1;
        refreshLibrary(self);
        return playlists.length - 1;
      },
      close: (self, [at]) => {
        playlists.splice(Number(at), 1);
        refreshLibrary(self);
        return true;
      },
      rename: (self, [at, name]) => {
        const one = playlists[Number(at)];
        if (one === undefined) return false;
        one.name = String(name);
        lists.get(one.role)?.set('title', one.name);
        refreshLibrary(self);
        return true;
      },
      show: (self, [at]) => {
        self.set('shownIndex', Number(at));
        self.set('shown', playlists[Number(at)]?.role ?? 0);
      },
      setPlaying: (self, [at]) => {
        self.set('playingIndex', Number(at));
        self.set('playing', playlists[Number(at)]?.role ?? 0);
      },
      holds: (_, [at, source]) => {
        const held = lists.get(playlists[Number(at)]?.role ?? '');
        return held !== undefined && sources(held).includes(String(source));
      },
    },
  },
  MediaLists: {
    first: () => ({ entries: entries(undefined), shownList: 0, addTarget: 0 }),
    wrote: {
      library: (self, library) => {
        self.set('entries', entries(find(Number(library))));
        showTab(self, 'history');
      },
      current: (self, tab) => showTab(self, String(tab)),
    },
    calls: {
      showTab: (self, [tab]) => {
        self.set('entries', entries(find(self.count('library'))));
        showTab(self, String(tab));
      },
    },
  },
  PlaylistSearch: {
    first: () => ({ text: '', ordered: false }),
    calls: { orderedSources: shownBySearch, shownSources: shownBySearch },
  },
};
