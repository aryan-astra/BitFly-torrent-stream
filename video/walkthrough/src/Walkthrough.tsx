import { AbsoluteFill, Audio, Sequence, staticFile } from 'remotion';
import type { ReactNode } from 'react';
import '@fontsource-variable/dm-sans';
import '@fontsource-variable/newsreader/wght-italic.css';
import { ink, paper } from './Frames';
import { Insert, Intro, Library, Movie, Open, Pick } from './Playback';
import { Captions, End, Pieces, Preferences, Queue, Search, Tune, Update } from './Details';

const chapters: [number, string, ReactNode][] = [
  [0, 'Opening', <Intro />],
  [10, 'Magnet and torrent', <Open />],
  [18, 'Choose files', <Pick />],
  [26, 'Playback', <Movie />],
  [32, 'Seek priority', <Pieces />],
  [41, 'Light and dark', <Insert clip="theme" />],
  [49, 'Library and resume', <Library />],
  [57, 'Queue', <Queue />],
  [64, 'Search', <Search />],
  [70, 'Subtitles', <Captions />],
  [77, 'Missing tracks and Storage Saver', <Preferences />],
  [87, 'Rolling memory buffer', <Pieces saver />],
  [95, 'Settings', <Tune />],
  [103, 'Velopack', <Update />],
  [110, 'Open film credits', <Movie credits />],
  [114, 'Download and support', <End />],
];

const sounds: [number, string, number?][] = [
  [6, 'tick'],
  [18, 'tick'],
  [30, 'tick'],
  [42, 'tick'],
  [129, 'confirm'],
  [229, 'select'],
  [316, 'press'],
  [355, 'select'],
  [411, 'confirm'],
  [443, 'tick'],
  [550, 'select'],
  [694, 'tick'],
  [780, 'confirm'],
  [1055, 'press'],
  [1075, 'select'],
  [1276, 'light', 0.7],
  [1386, 'dark', 0.7],
  [1470, 'tick'],
  [1475, 'tick'],
  [1480, 'tick'],
  [1553, 'select'],
  [1644, 'confirm'],
  [1792, 'select'],
  [1858, 'back'],
  [1946, 'press'],
  [1980, 'confirm'],
  [2142, 'select'],
  [2346, 'tick'],
  [2512, 'confirm'],
  [2610, 'select'],
  [2663, 'tick'],
  [2716, 'tick'],
  [2769, 'tick'],
  [2849, 'press'],
  [2930, 'select'],
  [3010, 'select'],
  [3090, 'press'],
  [3300, 'back'],
  [3424, 'confirm'],
  [3455, 'select'],
];

export const Walkthrough = () => (
  <AbsoluteFill style={{ fontFamily: 'DM Sans Variable', color: ink, background: paper }}>
    {chapters.map(([start, name, scene], i) => (
      <Sequence
        key={name}
        name={name}
        from={start * 30}
        durationInFrames={((chapters[i + 1]?.[0] ?? 120) - start) * 30}
      >
        {scene}
      </Sequence>
    ))}
    <Audio src={staticFile('score.m4a')} />
    {sounds.map(([at, file, gain]) => (
      <Sequence key={at} name={file} from={at} durationInFrames={30}>
        <Audio src={staticFile('sounds/' + file + '.wav')} volume={gain ?? 0.6} />
      </Sequence>
    ))}
  </AbsoluteFill>
);
