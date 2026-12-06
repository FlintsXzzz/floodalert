import { LEVELS, levelDef } from '../domain/levels';
import type { Level, SensorChannel } from '../domain/types';

/**
 * The probe drawn as a column: four discrete electrode bands, lowest first.
 * Fill height is the discrete level (n/4), not a measured water height.
 */
export function LevelGauge({ level, sensors, stale }: { level: Level; sensors: SensorChannel[]; stale: boolean }) {
  const tone = levelDef(level).tone;
  const bands = [4, 3, 2, 1] as const;
  return (
    <div className="flex gap-3" role="img" aria-label={`Level ${level} of 4, ${levelDef(level).label}. ${sensors.filter((s) => s.active).length} of 4 electrodes wet.`}>
      {/* Tank */}
      <div className="relative w-24 shrink-0 overflow-hidden rounded-2xl border border-line-strong bg-surface-2 sm:w-28" style={{ height: 264 }}>
        <div
          className="fill-rise absolute inset-x-0 bottom-0"
          style={{
            height: `${(level / 4) * 100}%`,
            background: `linear-gradient(180deg, color-mix(in srgb, ${tone} 55%, transparent), color-mix(in srgb, ${tone} 22%, transparent))`,
            opacity: stale ? 0.45 : 1,
          }}
        >
          {level > 0 && <div className="absolute inset-x-0 top-0 h-[2px]" style={{ background: tone }} />}
        </div>
        {/* band separators */}
        {[1, 2, 3].map((n) => (
          <div key={n} className="absolute inset-x-0 border-t border-dashed border-line-strong/70" style={{ bottom: `${(n / 4) * 100}%` }} />
        ))}
        {bands.map((n) => (
          <div key={n} className="absolute inset-x-0 flex items-center justify-center font-mono text-[11px] text-ink-2" style={{ bottom: `${((n - 1) / 4) * 100}%`, height: '25%' }}>
            L{n}
          </div>
        ))}
      </div>

      {/* Electrode legend, aligned to the bands */}
      <ol className="relative flex min-w-0 flex-1 flex-col" style={{ height: 264 }} aria-hidden>
        {bands.map((n) => {
          const s = sensors[n - 1];
          const d = LEVELS[n] as (typeof LEVELS)[number];
          const current = n === level;
          const wet = s?.active ?? false;
          const fault = s?.signal === 'fault';
          return (
            <li key={n} className="flex flex-1 items-center">
              <div
                className={`flex w-full min-w-0 items-center gap-2.5 rounded-xl border px-3 py-2 transition-colors ${current ? '' : 'border-transparent'}`}
                style={current ? { borderColor: `color-mix(in srgb, ${d.tone} 55%, transparent)`, background: `color-mix(in srgb, ${d.tone} 10%, transparent)` } : undefined}
              >
                <span className="h-2.5 w-2.5 shrink-0 rounded-full border-2" style={{ borderColor: d.tone, background: wet ? d.tone : 'transparent' }} />
                <div className="min-w-0 flex-1">
                  <p className={`truncate text-[13px] font-semibold ${current ? 'text-ink' : 'text-ink-2'}`} style={current ? { color: d.tone } : undefined}>
                    {d.label}
                  </p>
                  <p className="truncate font-mono text-[11px] text-muted">
                    E{n} · GPIO{s?.gpio} · {fault ? 'FAULT?' : wet ? 'wet' : 'dry'}
                  </p>
                </div>
              </div>
            </li>
          );
        })}
      </ol>
    </div>
  );
}
