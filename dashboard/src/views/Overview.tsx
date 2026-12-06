import { ArrowDownRight, ArrowRight, ArrowUpRight, CheckCircle2, Clock, ShieldAlert, ShieldCheck } from 'lucide-react';
import { LcdMirror } from '../components/LcdMirror';
import { LevelGauge } from '../components/LevelGauge';
import { StepChart } from '../components/StepChart';
import { Card, ConnectionPill, EmptyState, LevelChip, OriginBadge, Skeleton, errorNoteByKind } from '../components/ui';
import { levelDef } from '../domain/levels';
import type { ConnectionState, DeviceErrorKind, LevelStep } from '../domain/types';
import { useNow } from '../hooks/useNow';
import { clock, dateTime, iso, span, timeAgo } from '../lib/format';
import { needsAttention } from '../state/alertEngine';
import { RANGE_MS, useApp } from '../state/store';
import { AlertRow } from './Alerts';

function trendOf(steps: LevelStep[], now: number): { dir: 'up' | 'down' | 'steady'; since: number | null } {
  const last = steps[steps.length - 1];
  const prev = steps[steps.length - 2];
  if (!last) return { dir: 'steady', since: null };
  if (prev && now - last.t < 30 * 60_000) return { dir: last.level > prev.level ? 'up' : 'down', since: last.t };
  return { dir: 'steady', since: last.t };
}

export function Overview() {
  const snapshot = useApp((s) => s.snapshot);
  const connection = useApp((s) => s.connection);
  const device = useApp((s) => s.device);
  const steps = useApp((s) => s.steps);
  const alerts = useApp((s) => s.alerts);
  const historyStatus = useApp((s) => s.historyStatus);
  const now = useNow();

  if (!snapshot) return <OverviewLoading connection={connection} detail={device?.detail} errorKind={device?.errorKind} />;

  const d = levelDef(snapshot.level);
  const safe = snapshot.level === 0;
  const stale = connection !== 'online';
  const trend = trendOf(steps, now);
  const open = alerts.filter(needsAttention);
  const wet = snapshot.sensors.filter((s) => s.active).length;

  return (
    <div className="grid gap-4 lg:grid-cols-12">
      {/* Status hero */}
      <section className="card relative overflow-hidden lg:col-span-7" aria-labelledby="hero-h">
        <div aria-hidden className="absolute inset-x-0 top-0 h-1" style={{ background: d.tone }} />
        <div aria-hidden className="pointer-events-none absolute -top-24 -right-24 h-64 w-64 rounded-full opacity-25 blur-3xl" style={{ background: d.tone }} />
        <div className="relative p-5 sm:p-6">
          <div className="flex flex-wrap items-center gap-2">
            <p className="eyebrow">Current status</p>
            <OriginBadge origin={snapshot.origin} />
          </div>
          <div className="mt-4 flex flex-wrap items-end gap-x-5 gap-y-2">
            <h2 id="hero-h" className="text-4xl leading-none font-bold tracking-tight sm:text-5xl" style={{ color: d.tone }}>
              {d.label}
            </h2>
            <p className="pb-1 font-mono text-sm text-ink-2">
              Level <span className="text-ink">{snapshot.level}</span> / 4
            </p>
          </div>
          <p className="mt-3 flex items-start gap-2 text-[15px] text-ink">
            {safe ? <ShieldCheck size={20} className="mt-0.5 shrink-0" style={{ color: 'var(--ok)' }} aria-hidden /> : <ShieldAlert size={20} className="mt-0.5 shrink-0" style={{ color: d.tone }} aria-hidden />}
            <span>
              <strong className="font-semibold">{safe ? 'Safe.' : 'Not safe.'}</strong> {d.action}
            </span>
          </p>

          {!snapshot.consistent && (
            <p className="mt-3 rounded-lg border px-3 py-2 text-sm text-ink-2" style={{ borderColor: 'color-mix(in srgb, var(--lv-2) 45%, transparent)' }}>
              <strong className="text-ink">Readings disagree.</strong> A lower electrode reads dry under a wetter one. The level shown uses the highest wet electrode to stay on the safe side.
            </p>
          )}

          <dl className="mt-5 grid grid-cols-2 gap-3 sm:grid-cols-4">
            <Stat label="Trend">
              <span className="inline-flex items-center gap-1">
                {trend.dir === 'up' ? <ArrowUpRight size={16} style={{ color: 'var(--lv-3)' }} aria-hidden /> : trend.dir === 'down' ? <ArrowDownRight size={16} style={{ color: 'var(--ok)' }} aria-hidden /> : <ArrowRight size={16} className="text-muted" aria-hidden />}
                {trend.dir === 'up' ? 'Rising' : trend.dir === 'down' ? 'Falling' : 'Steady'}
              </span>
            </Stat>
            <Stat label={trend.dir === 'steady' ? 'Unchanged for' : 'Changed'}>{trend.since ? (trend.dir === 'steady' ? span(now - trend.since) : timeAgo(trend.since, now)) : '—'}</Stat>
            <Stat label="Link">
              <ConnectionPill state={connection} />
            </Stat>
            <Stat label="Last update">
              <time dateTime={iso(snapshot.timestamp)} title={iso(snapshot.timestamp)}>
                {clock(snapshot.timestamp)} · {timeAgo(snapshot.timestamp, now)}
              </time>
            </Stat>
          </dl>
          <div className="mt-5">
            <p className="eyebrow mb-2">Electrodes, bottom to top</p>
            <ol className="grid grid-cols-4 gap-2">
              {snapshot.sensors.map((c) => {
                const t = levelDef(c.id as 1).tone;
                return (
                  <li key={c.id} className="rounded-lg border px-2 py-1.5 text-center" style={c.active ? { borderColor: `color-mix(in srgb, ${t} 50%, transparent)`, background: `color-mix(in srgb, ${t} 12%, transparent)` } : { borderColor: 'var(--line)' }}>
                    <span className="block font-mono text-[11px] text-muted">E{c.id}</span>
                    <span className="block text-[13px] font-semibold" style={{ color: c.signal === 'fault' ? 'var(--lv-2)' : c.active ? t : 'var(--text-2)' }}>
                      {c.signal === 'fault' ? 'Fault?' : c.active ? 'Wet' : 'Dry'}
                    </span>
                  </li>
                );
              })}
            </ol>
          </div>
          {stale && (
            <p className="mt-3 flex items-center gap-1.5 text-xs text-muted">
              <Clock size={13} aria-hidden /> Showing the last reading from {clock(snapshot.timestamp)}. It may be out of date.
            </p>
          )}
        </div>
      </section>

      {/* Gauge */}
      <Card title="Water column" eyebrow={`${wet} of 4 electrodes wet`} className="lg:col-span-5" id="gauge">
        <LevelGauge level={snapshot.level} sensors={snapshot.sensors} stale={stale} />
        <p className="mt-3 text-xs text-muted">Discrete levels only. The probe reports which electrodes touch water, not a height in centimetres.</p>
      </Card>

      {/* Mini history */}
      <Card
        title="Last 6 hours"
        eyebrow="Level history"
        className="lg:col-span-7"
        id="mini"
        action={
          <a href="#history" className="text-sm font-medium text-accent hover:underline">
            Full history
          </a>
        }
      >
        {historyStatus === 'loading' ? <Skeleton className="h-[160px] w-full" /> : <StepChart steps={steps} from={now - RANGE_MS['6h']} to={now} height={170} compact staleAfter={stale ? snapshot.timestamp : null} />}
      </Card>

      {/* Attention */}
      <Card
        title="Needs attention"
        eyebrow={`${open.length} open`}
        className="lg:col-span-5"
        id="attn"
        action={
          <a href="#alerts" className="text-sm font-medium text-accent hover:underline">
            Alert center
          </a>
        }
      >
        {open.length === 0 ? (
          <EmptyState icon={<CheckCircle2 size={20} />} title="Nothing to acknowledge" body="New alerts appear here until someone acknowledges them." />
        ) : (
          <ul className="-my-2 divide-y divide-line">
            {open.slice(0, 3).map((a) => (
              <AlertRow key={a.id} alert={a} now={now} compact />
            ))}
          </ul>
        )}
      </Card>

      <Card title="Device display" eyebrow="LCD 20×4 · I²C" className="lg:col-span-5" id="lcd">
        <LcdMirror snapshot={snapshot} connection={connection} />
      </Card>

      <Card title="Level guide" eyebrow="What each level means" className="lg:col-span-7" id="guide">
        <ol className="grid gap-2 sm:grid-cols-2">
          {[0, 1, 2, 3, 4].map((n) => {
            const x = levelDef(n as 0);
            const cur = n === snapshot.level;
            return (
              <li key={n} className={`rounded-lg border p-3 ${cur ? '' : 'border-line'} ${n === 4 ? 'sm:col-span-2' : ''}`} style={cur ? { borderColor: x.tone, background: `color-mix(in srgb, ${x.tone} 8%, transparent)` } : undefined} aria-current={cur ? 'true' : undefined}>
                <div className="flex items-center justify-between gap-2">
                  <LevelChip level={n as 0} size="sm" />
                  {cur && <span className="font-mono text-[10px] tracking-wider text-ink-2">NOW</span>}
                </div>
                <p className="mt-1.5 text-[13px] text-ink-2">{x.meaning}. {x.action}</p>
              </li>
            );
          })}
        </ol>
        <p className="mt-3 text-xs text-muted">Last device report {dateTime(snapshot.timestamp)}.</p>
      </Card>
    </div>
  );
}

function Stat({ label, children }: { label: string; children: React.ReactNode }) {
  return (
    <div className="min-w-0 rounded-xl border border-line bg-surface-2/60 px-3 py-2.5">
      <dt className="eyebrow">{label}</dt>
      <dd className="mt-1 truncate text-sm font-medium text-ink">{children}</dd>
    </div>
  );
}

function OverviewLoading({ connection, detail, errorKind }: { connection: ConnectionState; detail?: string; errorKind?: DeviceErrorKind }) {
  const note = errorNoteByKind(errorKind, detail);
  return (
    <div className="grid gap-4 lg:grid-cols-12" aria-busy="true">
      <div className="card p-6 lg:col-span-7">
        <p className="eyebrow">Current status</p>
        {connection === 'error' ? (
          <div className="mt-4 space-y-2">
            <p className="text-2xl font-bold text-ink">{note.title}</p>
            <p className="text-sm text-ink-2">{note.body}</p>
            <p className="text-sm text-muted">Open the Device page to change the address, or switch back to demo data.</p>
            <a href="#device" className="inline-block text-sm font-medium text-accent hover:underline">
              Go to Device settings
            </a>
          </div>
        ) : (
          <div className="mt-4 space-y-3">
            <Skeleton className="h-12 w-56" />
            <Skeleton className="h-4 w-80 max-w-full" />
            <div className="grid grid-cols-2 gap-3 pt-2 sm:grid-cols-4">
              {[0, 1, 2, 3].map((i) => (
                <Skeleton key={i} className="h-14" />
              ))}
            </div>
            <p className="sr-only" role="status">
              Waiting for the first reading
            </p>
          </div>
        )}
      </div>
      <div className="card p-6 lg:col-span-5">
        <Skeleton className="h-[264px] w-full" />
      </div>
    </div>
  );
}
