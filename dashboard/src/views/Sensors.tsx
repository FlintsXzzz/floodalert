import { AlertTriangle, Droplet, DropletOff, Info } from 'lucide-react';
import { Card, OriginBadge, Skeleton } from '../components/ui';
import { levelDef } from '../domain/levels';
import type { Level, SensorChannel, SignalState } from '../domain/types';
import { useNow } from '../hooks/useNow';
import { clock, dateTime, iso, timeAgo } from '../lib/format';
import { useApp } from '../state/store';

const WIRE: Record<number, { name: string; css: string }> = {
  1: { name: 'green', css: '#22c55e' },
  2: { name: 'yellow', css: '#eab308' },
  3: { name: 'orange', css: '#f97316' },
  4: { name: 'red', css: '#dc2626' },
};

const SIGNAL: Record<SignalState, { label: string; tone: string }> = {
  ok: { label: 'Signal OK', tone: 'var(--ok)' },
  stale: { label: 'Stale', tone: 'var(--warn)' },
  fault: { label: 'Suspected fault', tone: 'var(--lv-2)' },
  unknown: { label: 'Unknown', tone: 'var(--muted)' },
};

function SensorCard({ s, stale, now }: { s: SensorChannel; stale: boolean; now: number }) {
  const d = levelDef(s.id as Level);
  const signal: SignalState = s.signal === 'fault' ? 'fault' : stale ? 'stale' : s.signal;
  const sg = SIGNAL[signal];
  const w = WIRE[s.id] as { name: string; css: string };
  return (
    <article className="card overflow-hidden" aria-labelledby={`e${s.id}-h`}>
      <div className="h-1" style={{ background: s.active ? d.tone : 'var(--line)' }} aria-hidden />
      <div className="p-4 sm:p-5">
        <header className="flex items-start justify-between gap-3">
          <div>
            <p className="eyebrow">Electrode {s.id}</p>
            <h3 id={`e${s.id}-h`} className="mt-1 font-mono text-lg font-semibold text-ink">
              GPIO{s.gpio}
            </h3>
          </div>
          <span
            className="inline-flex items-center gap-1.5 rounded-full border px-2.5 py-1 text-sm font-semibold"
            style={s.active ? { color: d.tone, borderColor: `color-mix(in srgb, ${d.tone} 50%, transparent)`, background: `color-mix(in srgb, ${d.tone} 12%, transparent)` } : { color: 'var(--text-2)', borderColor: 'var(--line)' }}
          >
            {s.active ? <Droplet size={14} aria-hidden /> : <DropletOff size={14} aria-hidden />}
            {s.active ? 'Wet' : 'Dry'}
          </span>
        </header>

        <dl className="mt-4 grid grid-cols-2 gap-x-4 gap-y-3 text-sm">
          <div>
            <dt className="eyebrow">Signal</dt>
            <dd className="mt-1 inline-flex items-center gap-1.5 font-medium" style={{ color: sg.tone }}>
              {signal === 'fault' && <AlertTriangle size={14} aria-hidden />}
              {sg.label}
            </dd>
          </div>
          <div>
            <dt className="eyebrow">Triggers</dt>
            <dd className="mt-1 font-medium text-ink">{d.label}</dd>
          </div>
          <div>
            <dt className="eyebrow">Last change</dt>
            <dd className="mt-1 text-ink" title={s.changedAt !== null ? new Date(s.changedAt).toISOString() : undefined}>
              {s.changedAt !== null ? (
                <>
                  {clock(s.changedAt)} <span className="text-muted">· {timeAgo(s.changedAt, now)}</span>
                </>
              ) : (
                <span className="text-muted">No change seen yet</span>
              )}
            </dd>
          </div>
          <div>
            <dt className="eyebrow">Wire</dt>
            <dd className="mt-1 inline-flex items-center gap-1.5 text-ink">
              <span className="h-2.5 w-2.5 rounded-full ring-1 ring-black/20" style={{ background: w.css }} aria-hidden />
              {w.name}
            </dd>
          </div>
        </dl>
        {signal === 'fault' && (
          <p className="mt-4 rounded-lg border px-3 py-2 text-[13px] text-ink-2" style={{ borderColor: 'color-mix(in srgb, var(--lv-2) 40%, transparent)' }}>
            Reads dry while a higher electrode is wet. Check this trace for residue, corrosion or a loose wire.
          </p>
        )}
      </div>
    </article>
  );
}

export function Sensors() {
  const snapshot = useApp((s) => s.snapshot);
  const connection = useApp((s) => s.connection);
  const now = useNow();

  if (!snapshot) {
    return (
      <div className="grid gap-4 sm:grid-cols-2" aria-busy="true">
        {[1, 2, 3, 4].map((i) => (
          <Skeleton key={i} className="h-48" />
        ))}
      </div>
    );
  }
  const stale = connection !== 'online';
  const ordered = [...snapshot.sensors].reverse();
  return (
    <div className="space-y-4">
      <div className="flex flex-wrap items-center gap-2 text-sm text-ink-2">
        <OriginBadge origin={snapshot.origin} />
        <time dateTime={iso(snapshot.timestamp)} title={iso(snapshot.timestamp)}>
          Updated {dateTime(snapshot.timestamp)} · {timeAgo(snapshot.timestamp, now)}
        </time>
        {stale && <span className="text-muted"> · link is down, values may be out of date</span>}
      </div>
      <div className="grid gap-4 sm:grid-cols-2">
        {ordered.map((s) => (
          <SensorCard key={s.id} s={s} stale={stale} now={now} />
        ))}
      </div>
      <Card title="How the probe reads" eyebrow="Hardware notes" id="probe">
        <ul className="space-y-2 text-sm text-ink-2">
          <li className="flex gap-2">
            <Info size={15} className="mt-0.5 shrink-0 text-accent" aria-hidden />
            Each electrode is a digital wet/dry input on its own GPIO. A shared common trace runs the full length of the strip. Electrode 1 is the longest trace, electrode 4 the shortest.
          </li>
          <li className="flex gap-2">
            <Info size={15} className="mt-0.5 shrink-0 text-accent" aria-hidden />
            The level is the highest wet electrode. If a lower electrode reads dry under a wet one, the reading is flagged as a suspected fault instead of being lowered.
          </li>
          <li className="flex gap-2">
            <Info size={15} className="mt-0.5 shrink-0 text-accent" aria-hidden />
            GPIO34 and GPIO35 are input-only on the ESP32 and have no internal pull-up, so those channels need external resistors. Thresholds and pull values are not yet validated on this board.
          </li>
        </ul>
      </Card>
    </div>
  );
}
