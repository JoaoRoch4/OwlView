// SPDX-License-Identifier: BSD-3-Clause
/**
 * What stands behind the interface, by the C++ class's name. A class with
 * nothing here works too: its values are empty and its functions do nothing.
 */

import type { Kind } from '../doubles.mts';
import { KIND, files, thumbnailOf } from './files.mts';
import { homeKinds } from './home.mts';
import { listKinds } from './lists.mts';
import { playerKinds } from './player.mts';

const videos = files.filter((one) => one.kind === KIND.video);

const ACCESS: readonly (readonly [key: string, title: string, detail: string, granted: boolean])[] = [
  ['media', 'Vídeos, músicas e imagens', 'Para mostrar e tocar as mídias do celular.', true],
  ['battery', 'Sem otimização de bateria', 'Para o Android não parar a reprodução em segundo plano.', true],
  ['allFiles', 'Todos os arquivos', 'Para renomear, ocultar, colar e apagar arquivos.', false],
  ['pictureInPicture', 'Picture-in-picture', 'Para manter o vídeo numa janela pequena.', true],
  ['shizuku', 'Shizuku', 'Para o que o Android só permite pelo Shizuku.', false],
];

const otherKinds: Readonly<Record<string, Kind>> = {
  DownloadManager: {
    first: () => ({
      active: 1,
      maxRunning: 3,
      hasFinished: true,
      videoFolderName: 'Movies',
      pictureFolderName: 'Pictures',
      rows: videos.slice(0, 3).map((one, index) => ({
        title: one.name,
        status: [1, 5, 2][index] ?? 0,
        progress: [0.42, 0.7, 1][index] ?? 0,
        detail: ['42% · 6,1 MB/s · faltam 2 min', 'Pausado em 70%', 'Salvo em Movies'][index] ?? '',
        file: index === 2 ? one.source : '',
        thumbnail: thumbnailOf(one.source),
        aspect: one.width / one.height,
        duration: one.durationMs,
        ext: one.ext,
      })),
    }),
    calls: {
      canRetry: () => false,
      canFillTags: () => false,
      pause: (self, [at]) => setStatus(self, Number(at), 5),
      resume: (self, [at]) => setStatus(self, Number(at), 1),
    },
  },
  ReduceManager: {
    first: () => ({
      active: 1,
      hasFinished: false,
      available: true,
      folderName: 'Movies/Reduzidos',
      rows: videos.slice(1, 2).map((one) => ({
        title: one.name,
        status: 1,
        progress: 0.31,
        detail: '31% · 4K para 1080p',
        source: one.source,
        output: '',
        thumbnail: thumbnailOf(one.source),
        aspect: one.width / one.height,
        duration: one.durationMs,
      })),
    }),
    calls: { choicesFor: () => [0, 1, 2], canPlaceBeside: () => true },
  },
  AppAccess: {
    first: () => ({
      items: ACCESS.map(([key, title, detail, granted]) => ({ key, title, detail, granted })),
    }),
  },
  AppInfo: {
    calls: {
      gather: () => [
        {
          title: 'App',
          rows: [
            { label: 'OwlView', value: 'casca da interface, no navegador' },
            // Held, it opens the cube, as the OpenGL ES line does in the app.
            { label: 'WebGPU', value: 'Dawn · segure aqui para ver o cubo', demo: true },
          ],
        },
        {
          title: 'Aparelho',
          rows: [
            { label: 'Navegador', value: navigator.userAgent },
            { label: 'Tela', value: `${screen.width} × ${screen.height} · ${devicePixelRatio}x` },
          ],
        },
      ],
    },
  },
  PictureInPicture: { first: () => ({ available: true }) },
  ScreenBrightness: { first: () => ({ level: 0.5 }) },
  ScreenRate: { first: () => ({ rate: 60 }) },
  BridgeServer: { first: () => ({ status: 'Desligado' }) },
  ThumbLevel: { calls: { forPixels: () => 0 } },
  StripImages: { first: () => ({ rows: 1 }) },
  LogModel: {
    first: () => ({
      shownLevels: 15,
      following: true,
      rows: ['a casca abriu', 'nada aqui é de verdade'].map((message, index) => ({
        seq: index,
        time: '12:00:00',
        level: 1,
        category: 'shell',
        message,
      })),
    }),
  },
};

function setStatus(self: Parameters<NonNullable<Kind['first']>>[0], at: number, status: number): void {
  const rows = self.values['rows'];
  if (!Array.isArray(rows)) return;
  self.set('rows', rows.map((one, index) => (index === at ? { ...one, status } : one)));
}

export const kinds: Readonly<Record<string, Kind>> = {
  ...listKinds,
  ...homeKinds,
  ...playerKinds,
  ...otherKinds,
};
