import { AbsoluteFill, Img, staticFile } from 'remotion';
import { abs, ink, Italic, Mark, orange, paper } from './Frames';

export const Poster = () => (
  <AbsoluteFill style={{ fontFamily: 'DM Sans Variable', background: paper, color: ink }}>
    <div
      style={{
        ...abs(116, 114),
        display: 'flex',
        alignItems: 'center',
        gap: 18,
        letterSpacing: -5,
        fontWeight: 660,
        fontSize: 76,
      }}
    >
      <Mark size={68} />
      BitFly
    </div>
    <div
      style={{
        ...abs(110, 329),
        letterSpacing: '-0.078em',
        fontWeight: 540,
        fontSize: 149,
        lineHeight: 0.98,
      }}
    >
      Press play.
      <br />
      <Italic>Skip the wait.</Italic>
    </div>
    <div
      style={{
        ...abs(120, 818),
        display: 'flex',
        alignItems: 'center',
        fontSize: 36,
        fontWeight: 550,
        gap: 22,
        letterSpacing: -1,
      }}
    >
      <div
        style={{
          display: 'grid',
          placeItems: 'center',
          background: ink,
          borderRadius: 64,
          width: 92,
          height: 92,
        }}
      >
        <svg width={34} height={34} viewBox="0 0 34 34">
          <path
            d="M7 2L31 17 7 32Z"
            fill={paper}
            stroke={paper}
            strokeLinejoin="round"
            strokeWidth="3"
          />
        </svg>
      </div>
      Watch the preview <span style={{ color: '#696760' }}>2:00</span>
    </div>
    {['cosmos', 'bunny', 'sintel'].map((name, i) => {
      const d = i - 1;
      return (
        <Img
          key={name}
          src={staticFile('covers/' + name + '.png')}
          style={{
            ...abs(1130 + d * 200, 173 + Math.abs(d) * 49, 548, 721),
            borderRadius: 31,
            transform: 'rotate(' + d * 13 + 'deg)',
            zIndex: 2 - Math.abs(d),
            boxShadow: '0 24px 74px -22px #24190f88',
          }}
        />
      );
    })}
    <div style={{ ...abs(120, 695, 93, 7), borderRadius: 10, background: orange }} />
  </AbsoluteFill>
);
