import { Img, staticFile } from 'remotion';
import type { CSSProperties, ReactNode } from 'react';

export const paper = '#f8f6ef';
export const ink = '#141412';
export const orange = '#ff653c';
export const abs = (left: number, top: number, width?: number, height?: number): CSSProperties => ({
  position: 'absolute',
  left,
  top,
  width,
  height,
});
export const ramp = (f: number, start: number, length: number) =>
  Math.min(1, Math.max(0, (f - start) / length));
export const out = (f: number, start = 0, length = 24) => 1 - Math.pow(1 - ramp(f, start, length), 4);
export const ease = (f: number, start: number, length: number) =>
  (1 - Math.cos(Math.PI * ramp(f, start, length))) / 2;

export function Mark({ size }: { size: number }) {
  return <Img width={size} height={size} src={staticFile('logo.png')} />;
}
export function Italic({ children }: { children: ReactNode }) {
  return (
    <i style={{ fontFamily: 'Newsreader Variable', fontWeight: 420, letterSpacing: '-0.048em' }}>
      {children}
    </i>
  );
}
export function Lift({
  f,
  children,
  style,
  delay = 0,
}: {
  f: number;
  children: ReactNode;
  style?: CSSProperties;
  delay?: number;
}) {
  const p = out(f, delay, 27);
  return (
    <div
      style={{ opacity: ramp(f, delay, 12), transform: 'translateY(' + (1 - p) * 66 + 'px)', ...style }}
    >
      {children}
    </div>
  );
}
export function Label({ children }: { children: ReactNode }) {
  return (
    <div
      style={{
        fontWeight: 640,
        fontSize: 25,
        display: 'flex',
        alignItems: 'center',
        gap: 15,
        letterSpacing: 2.2,
        textTransform: 'uppercase',
      }}
    >
      <span style={{ width: 14, height: 14, borderRadius: '50%', background: orange }} />
      {children}
    </div>
  );
}
type Shot = {
  name: string;
  crop?: number[];
  width: number;
  x: number;
  y: number;
  style?: CSSProperties;
  radius?: number;
};
export function Screen({ name, crop = [0, 0, 1920, 1200], width, x, y, style, radius = 23 }: Shot) {
  const [u, v, w, h] = crop;
  const s = width / w;
  return (
    <div style={{ ...abs(x, y, width, h * s), overflow: 'hidden', borderRadius: radius, ...style }}>
      <Img
        src={staticFile('captures/' + name + '.png')}
        style={abs(-u * s, -v * s, 1920 * s, 1200 * s)}
      />
    </div>
  );
}
export function Heading({ f, title, desc }: { f: number; title: ReactNode; desc: ReactNode }) {
  return (
    <>
      <Lift
        f={f}
        style={{
          ...abs(0, 65, 1920),
          textAlign: 'center',
          fontSize: 96,
          lineHeight: 1.13,
          fontWeight: 540,
          letterSpacing: '-0.065em',
        }}
      >
        {title}
      </Lift>
      <Lift
        f={f}
        delay={6}
        style={{
          ...abs(90, 194, 1740),
          textAlign: 'center',
          fontSize: 37,
          letterSpacing: '-0.024em',
          opacity: 0.8 * ramp(f, 6, 14),
        }}
      >
        {desc}
      </Lift>
    </>
  );
}
export const shadow = '0 32px 66px -28px rgba(20,15,10,0.4)';
export function Split({
  f,
  tag,
  title,
  desc,
  children,
}: {
  f: number;
  tag: string;
  title: ReactNode;
  desc: ReactNode;
  children: ReactNode;
}) {
  return (
    <>
      <div style={abs(105, 0, 625, 1080)}>
        <div
          style={{ display: 'flex', height: '100%', flexDirection: 'column', justifyContent: 'center' }}
        >
          <Lift f={f}>
            <Label>{tag}</Label>
          </Lift>
          <Lift
            f={f}
            delay={3}
            style={{
              fontSize: 104,
              lineHeight: 1.01,
              letterSpacing: '-0.07em',
              fontWeight: 540,
              marginTop: 45,
            }}
          >
            {title}
          </Lift>
          <Lift
            f={f}
            delay={9}
            style={{
              fontSize: 37,
              lineHeight: 1.32,
              letterSpacing: '-0.025em',
              marginTop: 27,
              width: 555,
            }}
          >
            {desc}
          </Lift>
        </div>
      </div>
      <div
        style={{
          ...abs(0, 0, 1920, 1080),
          opacity: ramp(f, 1, 14),
          transform: 'translateX(' + (1 - out(f, 1, 32)) * 145 + 'px)',
        }}
      >
        {children}
      </div>
    </>
  );
}
