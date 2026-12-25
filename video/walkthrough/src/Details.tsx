import { AbsoluteFill, useCurrentFrame } from 'remotion';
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

export const Pieces = ({ saver = false }: { saver?: boolean }) => {
  const f = useCurrentFrame();
  const jump = ease(f, 93, 24);
  const cursor = saver ? 0.08 + 0.78 * ramp(f, 7, 206) : 0.1 + 0.14 * ramp(f, 24, 185) + 0.51 * jump;
  const edge = saver ? cursor + 0.087 : 0.19 + 0.18 * ramp(f, 13, 211);
  const clock = Math.floor(3600 * cursor);
  const stamp = (v: number) => String(v).padStart(2, '0');
  const later = ease(f, saver ? 116 : 105, 12);
  return (
    <AbsoluteFill style={{ background: ink, color: paper }}>
      <div style={{ transform: 'translateY(80px)' }}>
        <Heading
          f={f}
          title={
            saver ? (
              <>
                A buffer that <Italic>moves with you.</Italic>
              </>
            ) : (
              <>
                Skip to the <Italic>good part.</Italic>
              </>
            )
          }
          desc={
            saver
              ? 'BitFly holds recent pieces in memory as you watch.'
              : 'Seeking tells BitFly which pieces to request next.'
          }
        />
      </div>
      {Array.from({ length: 92 }, (_, i) => {
        const x = i / 91;
        const end = 0.673 + ramp(f, 114, 105) * 0.24;
        const ready = saver
          ? x >= cursor - 0.067 && x <= edge
          : x < edge || (x > 0.665 && x <= end && f > 113);
        const p = out(f, 13 + i * 0.25, 25);
        const scale = 0.6 + 0.35 * Math.sin(i * 1.8) ** 2;
        const h = p * (ready ? 125 + 85 * scale : 57 + 35 * scale);
        const fade = saver ? ramp((x - cursor) * 100, -9, 5) * ramp((edge - x) * 100, -3, 4) : 1;
        return (
          <div
            key={i}
            style={{
              ...abs(133 + i * 18.02, 596 - h / 2, 12, h),
              background: ready ? (x < cursor ? '#9a9994' : paper) : '#464643',
              borderRadius: 9,
              opacity: ready ? 0.28 + fade * 0.72 : 1,
            }}
          />
        );
      })}
      <div
        style={{
          ...abs(136 + cursor * 1640, 444, 6, 304),
          background: orange,
          opacity: ramp(f, 9, 8),
          borderRadius: 9,
        }}
      >
        <div
          style={{
            ...abs(-74, -71, 154, 59),
            background: orange,
            color: ink,
            borderRadius: 34,
            fontSize: 32,
            fontVariantNumeric: 'tabular-nums',
            fontWeight: 660,
            display: 'grid',
            placeItems: 'center',
          }}
        >
          {stamp(Math.floor(clock / 60))}:{stamp(clock % 60)}
        </div>
      </div>
      <Lift
        f={f}
        delay={32}
        style={{ ...abs(0, 860, 1920), textAlign: 'center', fontSize: 40, letterSpacing: -1 }}
      >
        <div style={{ opacity: 1 - later }}>
          {saver
            ? 'Older pieces drop out to make room for new ones.'
            : 'The next few seconds take priority.'}
        </div>
        <div style={{ ...abs(0, 0, 1920), opacity: later }}>
          {saver ? 'Rewinding may download pieces again.' : 'Playback speed depends on available peers.'}
        </div>
      </Lift>
    </AbsoluteFill>
  );
};

export const Queue = () => {
  const f = useCurrentFrame();
  const swap = ease(f, 76, 24);
  const revert = ease(f, 141, 24);
  const delta = swap - revert;
  return (
    <>
      <Heading
        f={f}
        title={
          <>
            What plays <Italic>next?</Italic>
          </>
        }
        desc="In Queue, move a title with Alt + ↑ or Alt + ↓."
      />
      <Lift f={f} delay={3}>
        <div
          style={{
            ...abs(126, 302, 1668, 655),
            background: '#101010',
            borderRadius: 31,
            boxShadow: shadow,
            overflow: 'hidden',
          }}
        >
          <Screen name="queue" x={0} y={0} width={1668} crop={[0, 0, 1920, 207]} radius={0} />
          {[0, 1, 2, 3].map((i) => {
            const move = i === 1 ? delta : i === 2 ? -delta : 0;
            const lift = i === 1 ? Math.sin(delta * Math.PI) : 0;
            const top = 181 + 110 * (i + move);
            return (
              <div
                key={i}
                style={{
                  ...abs(0, top, 1668, 100),
                  zIndex: i === 1 ? 2 : 1,
                  transform: 'scale(' + (1 + lift * 0.04) + ')',
                }}
              >
                <Screen
                  name="queue"
                  crop={[70, 210 + i * 112, 1780, 107]}
                  x={61}
                  y={0}
                  width={1546}
                  radius={17}
                />
                <div
                  style={{
                    ...abs(79, 21, 60, 45),
                    background: i === 0 ? '#303030' : '#1c1c1c',
                    display: 'grid',
                    placeItems: 'center',
                    fontSize: 20,
                    color: paper,
                  }}
                >
                  0{Math.round(i + 1 + move)}
                </div>
                {i === 1 && (
                  <div
                    style={{
                      ...abs(60, 0, 1548, 94),
                      boxShadow: '0 0 0 4px ' + orange,
                      borderRadius: 18,
                      opacity: ease(f, 33, 12),
                    }}
                  />
                )}
              </div>
            );
          })}
        </div>
      </Lift>
    </>
  );
};

export const Search = () => {
  const f = useCurrentFrame();
  return (
    <>
      <Heading
        f={f}
        title={
          <>
            Search <Italic>in one place.</Italic>
          </>
        }
        desc="Find local titles, or connect Jackett or Prowlarr to search your indexers."
      />
      <div
        style={{
          ...abs(172, 306, 1576, 677),
          borderRadius: 27,
          overflow: 'hidden',
          background: '#101010',
          boxShadow: shadow,
          transform: 'translateY(' + (1 - out(f)) * 90 + 'px)',
        }}
      >
        <Screen name="search" width={1576} x={0} y={-115 - 181 * ease(f, 87, 64)} radius={0} />
        <div
          style={{
            ...abs(0, 145, 1576, 600),
            transform: 'translateY(' + 600 * ease(f, 21, 48) + 'px)',
            background: '#101010',
          }}
        />
      </div>
    </>
  );
};

export const Captions = () => {
  const f = useCurrentFrame();
  const p = ease(f, 41, 26);
  return (
    <AbsoluteFill style={{ background: '#101010', color: paper }}>
      <Heading
        f={f}
        title={
          <>
            Need <Italic>subtitles?</Italic>
          </>
        }
        desc="Choose CC to attach a file or find a match online."
      />
      <div style={{ opacity: 1 - p }}>
        <Screen name="sessions" crop={[35, 210, 604, 449]} width={820} x={550} y={310} />
        <div
          style={{
            ...abs(1251, 664, 104, 79),
            borderRadius: 68,
            boxShadow: '0 0 0 4px ' + orange,
            opacity: out(f, 14, 12),
          }}
        />
      </div>
      <Screen
        name="subtitles"
        crop={[463, 380, 994, 438]}
        width={1370}
        x={275}
        y={315 + 105 * (1 - p)}
        radius={37}
        style={{ opacity: p }}
      />
    </AbsoluteFill>
  );
};

export const Preferences = () => {
  const f = useCurrentFrame();
  const saver = f >= 180;
  const t = f % 180;
  const focus = ease(f, 137, 69);
  return (
    <AbsoluteFill style={{ background: paper }}>
      <Split
        f={t}
        tag="Settings  /  General"
        title={
          saver ? (
            <>
              Short on
              <br />
              <Italic>disk space?</Italic>
            </>
          ) : (
            <>
              Missing
              <br />
              <Italic>a track?</Italic>
            </>
          )
        }
        desc={
          saver
            ? 'Turn on Storage Saver before adding a new stream.'
            : 'Choose a language and opt in to look up missing subtitles.'
        }
      >
        <div />
      </Split>
      <div
        style={{
          ...abs(766, 182, 1054, 714),
          background: '#1c1c1c',
          boxShadow: shadow,
          borderRadius: 32,
          overflow: 'hidden',
          transform: 'translateX(' + (1 - out(f)) * 121 + 'px)',
        }}
      >
        <Screen
          name="general"
          crop={[632, 211, 912, 758]}
          width={1054}
          x={0}
          y={-176 + 168 * focus}
          radius={0}
        />
        <div
          style={{
            ...abs(17, 481 - 154 * focus, 1020, 144),
            border: '4px solid ' + orange,
            borderRadius: 22,
            opacity: out(f, 36, 24) * (1 - ease(f, 140, 17) + ease(f, 198, 18)),
          }}
        />
      </div>
    </AbsoluteFill>
  );
};

export const Tune = () => {
  const f = useCurrentFrame();
  const i = Math.min(2, Math.floor(f / 80));
  const shots = ['general', 'network', 'advanced'];
  return (
    <AbsoluteFill style={{ background: paper }}>
      <Heading
        f={f}
        title={
          <>
            Make it <Italic>yours.</Italic>
          </>
        }
        desc={
          <div key={i} style={{ opacity: out(f % 80, 0, 13) }}>
            {
              [
                'Set your player and download folder.',
                'Set rate limits and choose how to find peers.',
                'Adjust read-ahead and seeding. Inspect live stream details.',
              ][i]
            }
          </div>
        }
      />
      <div
        style={{ ...abs(415, 289, 1090, 716), boxShadow: shadow, borderRadius: 32, overflow: 'hidden' }}
      >
        {shots.map((name, j) => (
          <Screen
            key={name}
            name={name}
            crop={[365, 204, 1191, 779]}
            x={0}
            y={j ? 34 * (1 - out(f, j * 80, 17)) : 0}
            width={1090}
            style={{ opacity: j ? out(f, j * 80, 15) : 1 }}
          />
        ))}
      </div>
    </AbsoluteFill>
  );
};

export const Update = () => {
  const f = useCurrentFrame();
  return (
    <Split
      f={f}
      tag="Velopack  /  Installer"
      title={
        <>
          Updates
          <br />
          <Italic>on your time.</Italic>
        </>
      }
      desc={<>BitFly checks at launch. You choose when to download and restart.</>}
    >
      <Screen
        name="updates"
        crop={[365, 204, 1191, 779]}
        width={1050}
        x={767}
        y={143}
        style={{ boxShadow: shadow }}
      />
      <Lift f={f} delay={50} style={{ ...abs(770, 882, 1120), fontSize: 33, letterSpacing: -0.8 }}>
        Smaller updates when available. Update ZIPs manually.
      </Lift>
    </Split>
  );
};

export const End = () => {
  const f = useCurrentFrame();
  return (
    <AbsoluteFill style={{ background: paper }}>
      <Lift
        f={f}
        style={{
          ...abs(0, 133, 1920),
          display: 'flex',
          justifyContent: 'center',
          gap: 27,
          alignItems: 'center',
          fontSize: 139,
          letterSpacing: '-0.085em',
          fontWeight: 640,
        }}
      >
        <Mark size={113} />
        BitFly
      </Lift>
      <Lift
        f={f}
        delay={6}
        style={{
          ...abs(0, 389, 1920),
          textAlign: 'center',
          fontSize: 82,
          letterSpacing: '-0.06em',
          fontWeight: 530,
        }}
      >
        Download for <Italic>Windows.</Italic>
      </Lift>
      <Lift
        f={f}
        delay={13}
        style={{
          ...abs(0, 525, 1920),
          textAlign: 'center',
          fontWeight: 500,
          fontSize: 49,
          letterSpacing: '-0.035em',
        }}
      >
        aryan-astra.github.io/BitFly-torrent-stream/
      </Lift>
      <Lift
        f={f}
        delay={20}
        style={{ ...abs(0, 619, 1920), textAlign: 'center', fontSize: 31, color: '#625e57' }}
      >
        Stable release · x64 and ARM64 · Installer or portable ZIP
      </Lift>
      <Lift
        f={f}
        delay={33}
        style={{
          ...abs(451, 781, 1018, 119),
          display: 'flex',
          alignItems: 'center',
          background: ink,
          borderRadius: 80,
          color: paper,
          justifyContent: 'center',
          gap: 33,
        }}
      >
        <Screen name="general" crop={[394, 899, 210, 58]} width={251} x={25} y={25} radius={40} />
        <div style={{ marginLeft: 240, fontSize: 30, letterSpacing: -0.6, textAlign: 'center' }}>
          <b>Buy Me a Coffee</b>
          <br />
          buymeacoffee.com/ryanlovescaffeine
        </div>
      </Lift>
    </AbsoluteFill>
  );
};
