import { copyFileSync, cpSync, mkdirSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
mkdirSync('public', { recursive: true });
copyFileSync('../../qml/assets/bitfly-mark.png', 'public/logo.png');
cpSync('../../docs/screenshots/preview', 'public/captures', { recursive: true });
cpSync('../../sounds', 'public/sounds', { recursive: true });
// Pre-decode the short 30 fps inserts. Every render worker then reads the
// exact same frame, including out-of-order seeks in the Windows renderer.
mkdirSync('public/frames', { recursive: true });
for (const clip of ['forest', 'bunny', 'theme']) {
  execFileSync(
    'ffmpeg',
    [
      '-v',
      'error',
      '-y',
      '-i',
      `public/${clip}.mp4`,
      '-an',
      '-q:v',
      '2',
      '-start_number',
      '0',
      `public/frames/${clip}-%d.jpg`,
    ],
    { stdio: 'inherit' },
  );
}
