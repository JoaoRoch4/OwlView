// SPDX-License-Identifier: BSD-3-Clause
/** The player: what plays, the queue behind it and the technical info. */

import { all, type Double, find, type Json, type Kind, type Values } from '../doubles.mts';
import {
  fileAt,
  KIND,
  links,
  type MediaFile,
  pictureOf,
  resolutionOf,
  row,
  rowsOf,
  sizeText,
  strings,
  thumbnailOf,
} from './files.mts';

const session = (): Double | undefined => all('PlayerSession')[0];
const player = (self: Double): Double | undefined => find(self.count('player'));
const queueOf = (self: Double): readonly string[] =>
  rowsOf(find(self.count('queue'))?.values['rows']).map((one) => String(one['source']));

/** What a player says of the source it was given. */
function load(media: Double, source: string): void {
  const link = links.find((one) => one.source === source);
  media.set('duration', Math.max(0, fileAt(source)?.durationMs ?? link?.durationMs ?? 0));
  media.set('picture', pictureOf(source));
}

/** Shows a source: a picture on the stage, anything else in the player. */
function open(self: Double, source: string): void {
  const file = fileAt(source);
  const image = file?.kind === KIND.image;
  const link = links.find((one) => one.source === source);
  self.set('currentSource', source);
  self.set('currentLink', link?.source ?? '');
  self.set('currentLinkName', link?.name ?? '');
  self.set('imageSize', { width: file?.width ?? 0, height: file?.height ?? 0 });
  self.set('imageLong', image && file.height >= 2 * file.width);
  self.set('videoAspect', image || file === undefined ? 0 : file.width / file.height);
  self.set('videoWide', !image && (file === undefined || file.width >= file.height));
  self.set('videoTall', !image && file !== undefined && file.width < file.height);
  self.set('videoFps', image ? 0 : 30);
  self.set('image', image ? thumbnailOf(source) : '');
  self.at('cover')?.set('source', file?.kind === KIND.audio ? thumbnailOf(source) : '');
  const media = player(self);
  media?.set('source', image ? '' : source);
  if (!image && media !== undefined) {
    load(media, source);
    media.set('playing', true);
  }
  self.set('shown', true);
  console.info('shell: a file is open');
  neighbours(self);
}

function neighbours(self: Double): void {
  const queue = queueOf(self);
  const at = find(self.count('queue'))?.count('currentIndex') ?? 0;
  const beside = self.at('neighbours');
  const show = (name: string, source: string | undefined): void =>
    beside?.set(name, source === undefined ? '' : thumbnailOf(source));
  show('nextPicture', queue[at + 1]);
  show('previousPicture', queue[at - 1]);
}

function play(self: Double, queue: readonly string[], at: number): void {
  const source = queue[at];
  if (source === undefined) return;
  self.set('queue', 'queue');
  const held = find(self.count('queue')) ?? self.at('queue');
  if (held !== undefined) {
    self.values['queue'] = held.number;
    held.set('rows', queue.map(row));
    held.set('currentIndex', at);
  }
  open(self, source);
}

function go(self: Double, by: number): void {
  const queue = queueOf(self);
  const at = find(self.count('queue'))?.count('currentIndex') ?? 0;
  if (queue.length > 0) play(self, queue, (at + by + queue.length) % queue.length);
}

const rowsIn = (list: Json | undefined): string[] =>
  rowsOf(find(Number(list))?.values['rows']).map((one) => String(one['source']));

function sections(file: MediaFile | undefined): Values[] {
  if (file === undefined) return [];
  const field = (label: string, value: string): Values => ({ label, value });
  const made: Values[] = [
    {
      title: 'Arquivo',
      rows: [
        field('Nome', `${file.name}.${file.ext}`),
        field('Pasta', decodeURI(file.folder.replace('file://', ''))),
        field('Tamanho', sizeText(file.bytes)),
      ],
    },
  ];
  if (file.kind === KIND.video) {
    made.push({
      title: 'Vídeo',
      rows: [
        field('Codec', 'H.264 High'),
        field('Resolução', `${file.width} × ${file.height}`),
        field('Quadros por segundo', '30'),
        field('Decodificador', 'MediaCodec'),
      ],
    });
  }
  if (file.kind !== KIND.image) {
    made.push({ title: 'Áudio', rows: [field('Codec', 'AAC LC'), field('Canais', 'Estéreo')] });
  }
  return made;
}

/** The file a picture or a source is of. */
const fileOf = (url: string): MediaFile | undefined =>
  fileAt(url.replace(/^image:\/\/thumb\//, '').replace(/\?shape=.*$/, ''));

/** The info window's page: the file's sections, then the ones given it. */
function inform(self: Double): void {
  const file = self.values['alone'] === true ? undefined : fileOf(self.text('source'));
  const given = rowsOf(self.values['extra']);
  if (file === undefined && given.length === 0) return;
  self.set('page', {
    title: file?.name ?? '',
    subtitle: file ? decodeURI(file.folder.replace('file:///storage/emulated/0/', '')) : '',
    facts: file
      ? [resolutionOf(file), sizeText(file.bytes), file.ext.toUpperCase()]
          .filter((one) => one !== '')
          .join(' · ')
      : '',
    chips: file ? ['praia', 'viagem 2026'] : [],
    sections: [...sections(file), ...given].map((one, index) => ({
      ...one,
      section: index,
      peek: '',
      open: index < 2,
      chips: [],
    })),
  });
}

export const playerKinds: Readonly<Record<string, Kind>> = {
  QMediaPlayer: {
    wrote: { source: (self, source) => load(self, String(source)) },
  },
  PlayerSession: {
    first: () => ({ loopMode: 0, shuffle: false, shown: false, videoWide: true }),
    calls: {
      playFrom: (self, [list, at]) => play(self, rowsIn(list), Number(at)),
      playInOrder: (self, [list, at, order]) => {
        const source = rowsIn(list)[Number(at)] ?? '';
        const queue = strings(order);
        play(self, queue, queue.indexOf(source));
      },
      playResults: (self, [list, at, results]) => {
        const source = rowsIn(list)[Number(at)] ?? '';
        const queue = strings(results);
        play(self, queue, queue.indexOf(source));
      },
      playAmong: (self, [source, sources]) => {
        const queue = strings(sources);
        play(self, queue, queue.indexOf(String(source)));
      },
      playOutside: (self, [source]) => play(self, [String(source)], 0),
      resumeQueue: (self, [queue]) => play(self, rowsIn(queue), 0),
      goTo: (self, [at]) => play(self, queueOf(self), Number(at)),
      next: (self) => go(self, 1),
      previous: (self) => go(self, -1),
      openLink: (self, [link]) => {
        play(self, [String(link)], 0);
        return true;
      },
      close: (self) => {
        player(self)?.set('source', '');
        self.set('image', '');
        self.set('currentSource', '');
        self.set('shown', false);
      },
      cycleLoopMode: (self) => self.set('loopMode', (self.count('loopMode') + 1) % 3),
      cropsToFill: (_, [video, screen]) => Math.abs(Number(video) - Number(screen)) < 0.4,
    },
  },
  StageStrip: {
    first: () => ({ rows: [], settling: false }),
    calls: { drag: () => false, step: () => false, swiped: () => false },
  },
  MediaInfo: { calls: { gather: (self, [url]) => sections(fileOf(String(url) || self.text('image'))) } },
  InfoReader: {
    first: () => ({ alone: false, missing: false }),
    wrote: { source: inform, extra: inform, alone: inform },
  },
  ScenePreview: {
    calls: {
      placeOf: () => -1,
      start: (self, [source]) => {
        console.debug('shell: a picture is held');
        self.set('source', source ?? '');
        self.set('frame', thumbnailOf(String(source)));
        self.set('playing', true);
      },
      stop: (self) => {
        self.set('playing', false);
        self.set('source', '');
        self.set('frame', '');
      },
    },
  },
  SeekPreview: {
    calls: {
      request: (self) => self.set('frame', thumbnailOf(session()?.text('currentSource') ?? '')),
      clear: (self) => self.set('frame', ''),
    },
  },
};
