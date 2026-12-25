import { AbsoluteFill, Img, staticFile, useCurrentFrame } from 'remotion';
import {
  abs,
  ease,
  Heading,
  ink,
  Italic,
  Lift,
  Mark,
  orange,
  out,
  paper,
  ramp,
  Screen,
  shadow,
  Split,
} from './Frames';

export const Intro = () => {
  const f = useCurrentFrame();
  const open = ease(f, 95, 26);
  const sweep = ease(f, 224, 41);
  const final = ease(f, 267, 31);
  return (
    <AbsoluteFill style={{ background: paper }}>
      <div
        style={{
          ...abs(0, 318, 1920),
          textAlign: 'center',
          fontSize: 166,
          fontWeight: 530,
          letterSpacing: '-0.078em',
          lineHeight: 1.1,
          opacity: 1 - open,
          transform: 'translateY(' + -90 * open + 'px)',
        }}
      >
        <div style={{ overflow: 'hidden' }}>
          <div style={{ transform: 'translateY(' + (1 - out(f, 0, 24)) * 180 + 'px)' }}>
            Why wait for <Italic>100%?</Italic>
          </div>
        </div>
      </div>
      {Array.from({ length: 56 }, (_, i) => {
        const p = out(f, i * 0.54, 20);
        const t = ease(f, 94 + Math.abs(i - 27.5) * 0.72, 31);
        const h = 4 + p * (64 + 12 * Math.sin(i * 0.46 + f * 0.09));
        return (
          <div
            key={i}
            style={{
              ...abs(240 + i * 26 + (27.5 - i) * 26 * t, 620 - 120 * t - h / 2, 18, h),
              borderRadius: 14,
              opacity: p * (1 - t),
              background: i < 3 + Math.min(f, 89) * 0.16 ? orange : '#dedcd3',
            }}
          />
        );
      })}
      <div
        style={{
          ...abs(0, 375, 1920),
          display: 'flex',
          gap: 36,
          alignItems: 'center',
          justifyContent: 'center',
          opacity: out(f, 128, 18) * (1 - ease(f, 226, 18)),
          transform: 'scale(' + (0.81 + 0.19 * out(f, 128, 26) + 0.025 * ramp(f, 155, 80)) + ')',
        }}
      >
        <Mark size={177} />
        <span style={{ fontSize: 215, fontWeight: 640, lineHeight: 1, letterSpacing: '-0.09em' }}>
          BitFly
        </span>
      </div>
      <Lift
        f={f}
        delay={148}
        style={{
          ...abs(0, 629, 1920),
          textAlign: 'center',
          fontSize: 48,
          letterSpacing: -1.7,
          opacity: ramp(f, 148, 15) * (1 - ease(f, 226, 18)),
        }}
      >
        Stream torrents on Windows.
      </Lift>
      <Lift
        f={f}
        delay={157}
        style={{
          ...abs(0, 948, 1920),
          textAlign: 'center',
          fontSize: 27,
          letterSpacing: 1.4,
          opacity: 0.7 * ramp(f, 157, 15) * (1 - ease(f, 226, 18)),
        }}
      >
        DEVELOPMENT PREVIEW
      </Lift>
      <div
        style={{
          ...abs(960 - 1120 * sweep, 540 - 640 * sweep, 2240 * sweep, 1280 * sweep),
          borderRadius: 720 * (1 - sweep),
          overflow: 'hidden',
        }}
      >
        <Screen
          name="light"
          width={1480 + 80 * final}
          x={-960 + 1120 * sweep + 220 - 40 * final}
          y={-540 + 640 * sweep + 77.5 - 25 * final}
          style={{ boxShadow: shadow }}
        />
      </div>
    </AbsoluteFill>
  );
};

export const Open = () => {
  const f = useCurrentFrame();
  const expand = out(f, 14, 30);
  const paste = out(f, 55, 17);
  const accept = ease(f, 103, 23);
  const w = 590 + 836 * expand;
  const filename = 'big-buck-bunny.torrent';
  return (
    <AbsoluteFill style={{ background: '#fafafa' }}>
      <div
        style={{ opacity: 1 - ease(f, 0, 22), transform: 'scale(' + (1 + ease(f, 0, 22) * 0.24) + ')' }}
      >
        <Screen name="light" width={1560} x={180} y={52.5} style={{ boxShadow: shadow }} />
      </div>
      <div style={{ opacity: ease(f, 1, 19) }}>
        <Heading
          f={f - 6}
          title={
            <>
              Start with a <Italic>link.</Italic>
            </>
          }
          desc="Paste a magnet into Home, or open a .torrent file."
        />
        <div
          style={{
            ...abs(960 - w / 2, 435, w, 155),
            background: 'white',
            boxShadow: shadow,
            borderRadius: 110,
            display: 'flex',
            alignItems: 'center',
            gap: 31,
            padding: '0 54px',
            boxSizing: 'border-box',
            border: '2px solid #e1e1de',
            overflow: 'hidden',
            whiteSpace: 'nowrap',
          }}
        >
          <svg width="65" height="65" viewBox="0 0 50 50" style={{ flexShrink: 0 }}>
            <g
              transform="rotate(40 25 25)"
              fill="none"
              stroke={ink}
              strokeWidth="3.6"
              strokeLinecap="round"
            >
              <path d="M12 9v19a13 13 0 0026 0V9h-8v19a5 5 0 01-10 0V9z" />
              <path d="M12 17h8m10 0h8" />
            </g>
          </svg>
          <div
            style={{
              fontSize: 47,
              letterSpacing: -1,
              overflow: 'hidden',
              textOverflow: 'ellipsis',
              color: paste ? ink : '#767670',
              opacity: 1 - accept,
            }}
          >
            {paste
              ? 'magnet:?xt=urn:btih:DD8255ECDC7CA55FB0BBF81323D87062DB1F6D1C'
              : 'Paste a magnet link'}
          </div>
          <div
            style={{
              ...abs(145, 44),
              fontSize: 49,
              letterSpacing: -1.5,
              opacity: accept,
              transform: 'translateY(' + 38 * (1 - accept) + 'px)',
            }}
          >
            Big Buck Bunny<span style={{ opacity: 0.48 }}>.mp4</span>
          </div>
          <div
            style={{
              ...abs(w - 132, 30, 94, 94),
              background: ink,
              borderRadius: 55,
              color: paper,
              textAlign: 'center',
              fontSize: 57,
              lineHeight: '94px',
              opacity: accept,
            }}
          >
            ✓
          </div>
        </div>
        <Lift
          f={f}
          delay={141}
          style={{
            ...abs(0, 730, 1920),
            display: 'flex',
            justifyContent: 'center',
            alignItems: 'center',
            gap: 25,
            fontSize: 40,
            letterSpacing: -1,
          }}
        >
          <svg
            width="58"
            height="52"
            viewBox="0 0 58 52"
            fill="none"
            stroke={ink}
            strokeWidth="3.8"
            strokeLinejoin="round"
          >
            <path d="M4 42V9Q4 5 9 5H22L29 12H48Q53 12 53 16V22M4 44L10 21H56L50 44Z" />
          </svg>
          {filename}
        </Lift>
      </div>
    </AbsoluteFill>
  );
};

export const Pick = () => {
  const f = useCurrentFrame();
  const p = out(f, 0, 33);
  const focus = ease(f, 104, 35);
  const width = 1050 + 154 * focus;
  return (
    <Split
      f={f}
      tag="Multiple videos"
      title={
        <>
          Pick one.
          <br />
          <Italic>Or a few.</Italic>
        </>
      }
      desc={
        <>
          Set the play order.
          <br />
          BitFly queues the rest.
        </>
      }
    >
      <Screen
        name="files"
        crop={[143, 54, 1634, 1090]}
        width={width}
        x={766 - 158 * focus}
        y={187 - 51 * focus + 80 * (1 - p)}
        style={{ boxShadow: shadow }}
      />
      <div
        style={{
          ...abs(
            764 - 158 * focus + width * 0.87,
            187 - 51 * focus + width * 0.605,
            0.116 * width,
            0.046 * width,
          ),
          opacity: ease(f, 152, 15),
          boxShadow: '0 0 0 5px ' + orange,
          borderRadius: 16,
        }}
      />
    </Split>
  );
};

export const Insert = ({ clip }: { clip: string }) => {
  const frame = useCurrentFrame();
  return (
    <Img
      src={staticFile('frames/' + clip + '-' + frame + '.jpg')}
      style={{ width: '100%', height: '100%', objectFit: 'cover' }}
    />
  );
};

export const Movie = ({ credits = false }: { credits?: boolean }) => {
  const f = useCurrentFrame();
  const p = out(f, 0, 28);
  return (
    <AbsoluteFill style={{ background: ink, color: paper }}>
      <AbsoluteFill
        style={{
          clipPath: 'inset(' + (1 - p) * 14 + '% ' + (1 - p) * 34 + '% round ' + (1 - p) * 58 + 'px)',
        }}
      >
        <Insert clip={credits ? 'bunny' : 'forest'} />
        <AbsoluteFill style={{ background: 'linear-gradient(transparent 37%,rgba(10,9,7,.86))' }} />
      </AbsoluteFill>
      <Lift
        f={f}
        delay={5}
        style={{
          ...abs(98, credits ? 769 : 723),
          fontSize: credits ? 79 : 100,
          fontWeight: 530,
          letterSpacing: '-0.06em',
        }}
      >
        {credits ? (
          <Italic>Big Buck Bunny</Italic>
        ) : (
          <>
            Play before it <Italic>finishes.</Italic>
          </>
        )}
      </Lift>
      <Lift
        f={f}
        delay={11}
        style={{ ...abs(104, 888), fontSize: credits ? 32 : 40, lineHeight: 1.32, letterSpacing: -0.6 }}
      >
        {credits ? (
          <>
            (c) copyright 2008, Blender Foundation / www.bigbuckbunny.org
            <br />
            Edited, muted excerpts · CC BY 3.0
          </>
        ) : (
          <>Open in VLC, mpv or MPC. Install your player separately.</>
        )}
      </Lift>
    </AbsoluteFill>
  );
};

const covers = ['caminandes', 'cosmos', 'bunny', 'sintel', 'steel'];
export const Library = () => {
  const f = useCurrentFrame();
  const p = ease(f, 80, 34);
  const stage = ease(f, 168, 24);
  return (
    <AbsoluteFill style={{ background: '#101010', color: paper }}>
      <div style={{ opacity: 1 - p }}>
        {covers.map((c, i) => {
          const d = i - 2;
          const k = out(f, Math.abs(d) * 4, 39);
          const s = 1 - 0.07 * Math.abs(d) * k;
          return (
            <Img
              key={c}
              src={staticFile('covers/' + c + '.png')}
              style={{
                ...abs(701 + d * k * 316, 182 + Math.abs(d) * k * 31, 518, 682),
                borderRadius: 24,
                zIndex: 4 - Math.abs(d),
                boxShadow: '0 20px 45px #0008',
                transform: 'rotate(' + d * 4 * k + 'deg) scale(' + s * (0.86 + 0.14 * k) + ')',
              }}
            />
          );
        })}
      </div>
      <div style={{ opacity: p }}>
        <Screen name="library" width={1680} x={120} y={13} radius={0} />
      </div>
      <div style={{ ...abs(0, 0, 1920, 1080), zIndex: 10, opacity: 1 - ease(f, 70, 15) }}>
        <Lift
          f={f}
          style={{ ...abs(0, 900, 1920), textAlign: 'center', fontSize: 76, letterSpacing: '-0.057em' }}
        >
          Your library, <Italic>in motion.</Italic>
        </Lift>
      </div>
      <div style={{ ...abs(0, 0, 1920, 1080), opacity: stage, background: 'rgba(8,8,8,0.96)' }}>
        <Screen
          name="sessions"
          crop={[34, 210, 605, 449]}
          x={136}
          width={800}
          y={242}
          style={{ transform: 'translateY(' + (1 - stage) * 70 + 'px)' }}
        />
        <div
          style={{
            ...abs(1054, 379),
            fontSize: 88,
            fontWeight: 510,
            letterSpacing: '-0.06em',
            lineHeight: 1.12,
          }}
        >
          Resume in VLC.
          <br />
          <Italic>
            Right where
            <br />
            you left off.
          </Italic>
        </div>
      </div>
    </AbsoluteFill>
  );
};
