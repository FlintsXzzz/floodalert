import { useEffect, useMemo, useRef, useState } from 'react';
import { levelDef } from '../domain/levels';
import type { Level, LevelStep } from '../domain/types';
import { clock } from '../lib/format';

interface Props {
  steps: LevelStep[];
  from: number;
  to: number;
  height?: number;
  compact?: boolean;
  /** Draw the line dashed after this time (device unreachable). */
  staleAfter?: number | null;
}

/** Level at time t: last step at or before t (0 when unknown). */
export function levelAt(steps: LevelStep[], t: number): Level {
  let lv: Level = 0;
  for (const s of steps) {
    if (s.t <= t) lv = s.level;
    else break;
  }
  return lv;
}

/**
 * Step chart of discrete levels. Levels never interpolate: the line holds
 * flat until the next electrode change, then jumps.
 */
export function StepChart({ steps, from, to, height = 220, compact = false, staleAfter = null }: Props) {
  const ref = useRef<HTMLDivElement>(null);
  const [width, setWidth] = useState(640);
  const [hover, setHover] = useState<number | null>(null);

  useEffect(() => {
    const el = ref.current;
    if (!el) return;
    const ro = new ResizeObserver(([e]) => e && setWidth(Math.max(240, Math.floor(e.contentRect.width))));
    ro.observe(el);
    return () => ro.disconnect();
  }, []);

  const pad = { l: compact ? 26 : 34, r: 10, t: 10, b: compact ? 20 : 26 };
  const w = width - pad.l - pad.r;
  const h = height - pad.t - pad.b;
  const x = (t: number) => pad.l + ((t - from) / (to - from)) * w;
  const y = (lv: number) => pad.t + h - (lv / 4) * h;

  const segs = useMemo(() => {
    const inRange = steps.filter((s) => s.t > from && s.t <= to);
    const start: LevelStep = { t: from, level: levelAt(steps, from) };
    const pts = [start, ...inRange];
    return pts.map((p, i) => ({ t0: p.t, t1: (pts[i + 1]?.t ?? to) as number, level: p.level }));
  }, [steps, from, to]);

  const path = segs.map((s, i) => `${i === 0 ? 'M' : 'L'}${x(s.t0).toFixed(1)},${y(s.level).toFixed(1)} H${x(s.t1).toFixed(1)}`).join(' ');
  const ticks = useMemo(() => {
    const n = width < 420 ? 3 : 5;
    return Array.from({ length: n + 1 }, (_, i) => from + ((to - from) * i) / n);
  }, [from, to, width]);

  const changes = segs.slice(1);
  const hoverT = hover === null ? null : from + ((hover - pad.l) / w) * (to - from);
  const hoverLv = hoverT === null ? null : levelAt(steps, hoverT);

  const peak = Math.max(0, ...segs.map((s) => s.level)) as Level;
  const summary = `Water level from ${clock(from, false)} to ${clock(to, false)}. Peak level ${peak} (${levelDef(peak).label}). ${changes.length} level changes.`;

  return (
    <div ref={ref} className="relative w-full select-none">
      <svg
        width={width}
        height={height}
        role="img"
        aria-label={summary}
        className="block max-w-full touch-pan-y"
        onPointerMove={(e) => {
          const r = (e.currentTarget as SVGSVGElement).getBoundingClientRect();
          const px = e.clientX - r.left;
          setHover(px >= pad.l && px <= pad.l + w ? px : null);
        }}
        onPointerLeave={() => setHover(null)}
      >
        {/* level bands */}
        {[1, 2, 3, 4].map((lv) => (
          <g key={lv}>
            <line x1={pad.l} x2={pad.l + w} y1={y(lv)} y2={y(lv)} stroke="var(--line)" strokeDasharray="2 4" />
            <text x={pad.l - 8} y={y(lv) + 4} textAnchor="end" fontSize="10" fontFamily="var(--font-mono)" fill={levelDef(lv as Level).tone}>
              L{lv}
            </text>
          </g>
        ))}
        <line x1={pad.l} x2={pad.l + w} y1={y(0)} y2={y(0)} stroke="var(--line-strong)" />
        <text x={pad.l - 8} y={y(0) + 4} textAnchor="end" fontSize="10" fontFamily="var(--font-mono)" fill="var(--muted)">
          0
        </text>

        {/* filled segments, coloured by level */}
        {segs.map((s, i) =>
          s.level > 0 ? <rect key={i} x={x(s.t0)} y={y(s.level)} width={Math.max(0, x(s.t1) - x(s.t0))} height={y(0) - y(s.level)} fill={levelDef(s.level).tone} opacity="0.16" /> : null,
        )}
        <path d={path} fill="none" stroke="var(--accent)" strokeWidth="2" strokeLinejoin="round" />
        {staleAfter !== null && staleAfter < to && (
          <rect x={x(Math.max(from, staleAfter))} y={pad.t} width={x(to) - x(Math.max(from, staleAfter))} height={h} fill="var(--bg)" opacity="0.55" />
        )}

        {/* change markers */}
        {!compact &&
          changes.map((s, i) => (
            <circle key={i} cx={x(s.t0)} cy={y(s.level)} r="3.5" fill="var(--surface)" stroke={levelDef(s.level).tone} strokeWidth="2" />
          ))}

        {/* time axis */}
        {ticks.map((t, i) => (
          <text key={i} x={x(t)} y={height - 6} textAnchor={i === 0 ? 'start' : i === ticks.length - 1 ? 'end' : 'middle'} fontSize="10" fontFamily="var(--font-mono)" fill="var(--muted)">
            {clock(t, false)}
          </text>
        ))}

        {hover !== null && hoverLv !== null && (
          <line x1={hover} x2={hover} y1={pad.t} y2={y(0)} stroke="var(--text-2)" strokeDasharray="3 3" />
        )}
      </svg>
      {hover !== null && hoverT !== null && hoverLv !== null && (
        <div
          className="pointer-events-none absolute top-1 rounded-lg border border-line bg-surface-3 px-2 py-1 font-mono text-[11px] whitespace-nowrap text-ink shadow"
          style={{ left: Math.min(Math.max(hover - 60, 0), width - 130) }}
        >
          {clock(hoverT, false)} · <span style={{ color: levelDef(hoverLv).tone }}>L{hoverLv} {levelDef(hoverLv).label}</span>
        </div>
      )}
    </div>
  );
}
