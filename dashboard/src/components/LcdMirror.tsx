import { levelDef } from '../domain/levels';
import type { ConnectionState, LevelSnapshot } from '../domain/types';
import { clock } from '../lib/format';

const pad = (s: string) => s.slice(0, 20).padEnd(20, ' ');

/**
 * A 20×4 character preview of what the LCD could show for this state.
 * It is rendered here from dashboard data; it is NOT read back from the device.
 */
export function lcdLines(s: LevelSnapshot, connection: ConnectionState): string[] {
  const d = levelDef(s.level);
  const e = s.sensors.map((c) => (c.signal === 'fault' ? '?' : c.active ? '#' : '-')).join('');
  return [
    pad(`FLOODALERT  LV ${s.level}/4`),
    pad(s.consistent ? d.label : 'SENSOR FAULT'),
    pad(`E1-4 [${e}]  ${s.consistent ? 'OK' : 'CHK'}`),
    pad(`${connection === 'online' ? 'WiFi OK ' : 'WiFi -- '}  ${clock(s.timestamp)}`),
  ];
}

export function LcdMirror({ snapshot, connection }: { snapshot: LevelSnapshot; connection: ConnectionState }) {
  const lines = lcdLines(snapshot, connection);
  return (
    <figure className="m-0">
      <div className="overflow-hidden rounded-xl border-4 border-[#0c1a3d] p-3 shadow-inner" style={{ background: 'var(--lcd-bg)' }}>
        <pre className="m-0 overflow-hidden font-mono text-[11.5px] leading-[1.45] tracking-[0.06em] sm:text-[13px]" style={{ color: 'var(--lcd-ink)', textShadow: '0 0 6px rgb(224 236 255 / 0.35)' }} aria-label={lines.map((l) => l.trim()).join('. ')}>
          {lines.map((l, i) => (
            <div key={i} className="whitespace-pre">
              {l.split('').map((ch, j) => (
                <span key={j} className="inline-block w-[1ch] text-center" style={{ background: 'var(--lcd-dim)', marginRight: 1, borderRadius: 1 }}>
                  {ch === ' ' ? ' ' : ch}
                </span>
              ))}
            </div>
          ))}
        </pre>
      </div>
      <figcaption className="mt-2 text-xs text-muted">Suggested 20×4 layout, drawn by the dashboard. Not read back from the LCD.</figcaption>
    </figure>
  );
}
