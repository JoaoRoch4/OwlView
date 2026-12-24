// SPDX-License-Identifier: BSD-3-Clause
/** The phone the shell pretends to be on: folders and files that don't exist. */

import type { Json, Values } from '../doubles.mts';

/** ItemKind::Kind (src/media/formats/mediakind.h). */
export const KIND = { none: 0, video: 1, audio: 2, image: 3, link: 4, folder: 5 } as const;
export type KindNumber = (typeof KIND)[keyof typeof KIND];

export interface MediaFile {
  readonly source: string;
  readonly folder: string;
  /** The file's name, without its extension. */
  readonly name: string;
  readonly ext: string;
  readonly kind: KindNumber;
  readonly width: number;
  readonly height: number;
  readonly durationMs: number;
  readonly bytes: number;
  /** Days since it came. */
  readonly age: number;
}

export interface Folder {
  readonly url: string;
  readonly name: string;
}

const STORAGE = 'file:///storage/emulated/0';

function folder(path: string): Folder {
  return { url: `${STORAGE}/${path}`, name: path.slice(path.lastIndexOf('/') + 1) };
}

const MOVIES = folder('Movies');
const CAMERA = folder('DCIM/Camera');
const TRAVEL = folder('Pictures/Viagem');
const COMICS = folder('Pictures/Quadrinhos');
const DOWNLOAD = folder('Download');
const MUSIC = folder('Music');
export const folders: readonly Folder[] = [MOVIES, CAMERA, TRAVEL, COMICS, DOWNLOAD, MUSIC];

const MB = 1024 * 1024;

function video(
  where: Folder,
  name: string,
  size: readonly [number, number],
  seconds: number,
  age: number,
  ext = 'mp4',
): MediaFile {
  return {
    source: `${where.url}/${encodeURI(name)}.${ext}`,
    folder: where.url,
    name,
    ext,
    kind: KIND.video,
    width: size[0],
    height: size[1],
    durationMs: seconds * 1000,
    bytes: Math.round((seconds * size[0] * size[1]) / 2.4),
    age,
  };
}

function picture(
  where: Folder,
  name: string,
  size: readonly [number, number],
  age: number,
  ext = 'jpg',
): MediaFile {
  return {
    ...video(where, name, size, 0, age, ext),
    kind: KIND.image,
    durationMs: -1,
    bytes: Math.round((size[0] * size[1]) / 4),
  };
}

function song(name: string, seconds: number, age: number, ext = 'mp3'): MediaFile {
  return {
    ...video(MUSIC, name, [500, 500], seconds, age, ext),
    kind: KIND.audio,
    bytes: seconds * 32 * 1024,
  };
}

export const files: readonly MediaFile[] = [
  video(MOVIES, 'Pôr do sol na serra', [1920, 1080], 754, 0),
  video(MOVIES, 'Documentário das corujas', [3840, 2160], 5410, 3, 'mkv'),
  video(MOVIES, 'Curta de animação', [1280, 720], 312, 9, 'webm'),
  video(MOVIES, 'Show ao vivo', [1920, 804], 4275, 21),
  video(CAMERA, 'VID_20261203_181522', [1080, 1920], 47, 1),
  video(CAMERA, 'VID_20261119_092310', [1080, 1920], 23, 14),
  picture(CAMERA, 'IMG_20261222_170412', [3000, 4000], 0),
  picture(CAMERA, 'IMG_20261220_123301', [4000, 3000], 2),
  picture(CAMERA, 'IMG_20261214_080955', [3000, 4000], 8),
  picture(TRAVEL, 'Praia de manhã', [4000, 2250], 30),
  picture(TRAVEL, 'Trilha da cachoeira', [2250, 4000], 31),
  picture(TRAVEL, 'Mirante', [4000, 3000], 32, 'png'),
  picture(TRAVEL, 'Farol', [2000, 2000], 33, 'webp'),
  picture(TRAVEL, 'Centro histórico', [3600, 2400], 34),
  picture(COMICS, 'Capítulo 1', [900, 4800], 5, 'webp'),
  picture(COMICS, 'Capítulo 2', [900, 5400], 4, 'webp'),
  picture(DOWNLOAD, 'Dança do gato', [498, 280], 6, 'gif'),
  video(DOWNLOAD, 'Receita de pão', [1920, 1080], 605, 2),
  picture(DOWNLOAD, 'Papel de parede', [1080, 2400], 11, 'png'),
  song('Manhã de domingo', 214, 40),
  song('Noite na cidade', 187, 41, 'flac'),
  song('Chuva leve', 3600, 42, 'opus'),
];

export interface Link {
  readonly source: string;
  readonly name: string;
  readonly durationMs: number;
}
export const links: readonly Link[] = [
  { source: 'https://example.com/watch/aurora', name: 'Aurora boreal em 4K', durationMs: 612_000 },
  { source: 'https://example.com/watch/trem', name: 'Viagem de trem', durationMs: 5_400_000 },
  { source: 'https://example.com/live/radio', name: 'Rádio ao vivo', durationMs: -1 },
];

export function fileAt(source: string): MediaFile | undefined {
  return files.find((one) => one.source === source);
}

export function inFolder(url: string): readonly MediaFile[] {
  return files.filter((one) => one.folder === url);
}

export function folderAt(url: string): Folder | undefined {
  return folders.find((one) => one.url === url);
}

/** The picture drawn for a source (web/src/pictures.h). */
export function pictureOf(source: string): string {
  const file = fileAt(source);
  const [width, height] = file === undefined ? [1280, 720] : [file.width, file.height];
  return `${source}?shape=${width}x${height}`;
}

export function thumbnailOf(source: string): string {
  return `image://thumb/${pictureOf(source)}`;
}

export function resolutionOf(file: MediaFile): string {
  const short = Math.min(file.width, file.height);
  if (file.kind !== KIND.video) return '';
  if (short >= 2160) return '4K';
  return short >= 1080 ? '1080p' : `${short}p`;
}

export function sizeText(bytes: number): string {
  if (bytes >= 1024 * MB) return `${(bytes / (1024 * MB)).toFixed(1).replace('.', ',')} GB`;
  return `${Math.max(1, Math.round(bytes / MB))} MB`;
}

/** A row of a list of media: MediaList's roles. */
export function row(source: string): Values {
  const file = fileAt(source);
  const link = links.find((one) => one.source === source);
  return {
    source,
    name: file ? `${file.name}.${file.ext}` : (link?.name ?? source),
    isMovie: file === undefined || file.kind === KIND.video,
    thumbnail: thumbnailOf(source),
    duration: file?.durationMs ?? link?.durationMs ?? -1,
    aspect: file ? file.width / file.height : 16 / 9,
    ext: file?.ext ?? '',
    kind: file?.kind ?? KIND.link,
    isLink: file === undefined,
  };
}

export type Row = ReturnType<typeof row>;

export function rowsOf(value: Json | undefined): readonly Row[] {
  return Array.isArray(value) ? (value as readonly Row[]) : [];
}

export const strings = (value: Json | undefined): readonly string[] =>
  Array.isArray(value) ? value.map(String) : [];

export type By = (a: MediaFile, b: MediaFile) => number;

/** The order a list's sort menu asks for: by name, date, size, type… */
export const orders: readonly By[] = [
  (a, b) => a.name.localeCompare(b.name, 'pt', { numeric: true }),
  (a, b) => b.age - a.age,
  (a, b) => a.bytes - b.bytes,
  (a, b) => a.ext.localeCompare(b.ext),
  (a, b) => ((a.bytes * 7919) % 101) - ((b.bytes * 7919) % 101),
];
