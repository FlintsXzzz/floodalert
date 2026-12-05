import { ArrowDownRight, ArrowUpRight, Bell, BellOff, Check, CheckCheck, Cpu, Inbox, Wifi, WifiOff } from 'lucide-react';
import { useState } from 'react';
import { Button, Card, EmptyState, OriginBadge } from '../components/ui';
import { levelDef, severityRank } from '../domain/levels';
import type { AlertEvent, Delivery, Severity } from '../domain/types';
import { useNow } from '../hooks/useNow';
import { dateTime, iso, timeAgo } from '../lib/format';
import { needsAttention } from '../state/alertEngine';
import { actions, useApp } from '../state/store';

const SEV_TONE: Record<Severity, string> = {
  info: 'var(--accent)',
  warning: 'var(--lv-1)',
  elevated: 'var(--lv-2)',
  high: 'var(--lv-3)',
  critical: 'var(--lv-4)',
};
const SEV_LABEL: Record<Severity, string> = { info: 'Info', warning: 'Warning', elevated: 'Elevated', high: 'High', critical: 'Critical' };

const DELIVERY: Record<Delivery, { label: string; tone: string; hint: string }> = {
  pending: { label: 'Sending…', tone: 'var(--muted)', hint: 'Simulated notification in progress' },
  delivered: { label: 'Delivered', tone: 'var(--ok)', hint: 'Simulated notification channel accepted it' },
  queued: { label: 'Queued', tone: 'var(--warn)', hint: 'Will send when the link is back' },
  failed: { label: 'Failed', tone: 'var(--bad)', hint: 'Notification could not be sent' },
  'not-configured': { label: 'Dashboard only', tone: 'var(--muted)', hint: 'No notification channel is set up; the alert exists only on this screen' },
};

function KindIcon({ a }: { a: AlertEvent }) {
  const p = { size: 16, 'aria-hidden': true } as const;
  switch (a.kind) {
    case 'level-rise':
      return <ArrowUpRight {...p} />;
    case 'level-fall':
      return <ArrowDownRight {...p} />;
    case 'sensor-fault':
      return <Cpu {...p} />;
    case 'connection-lost':
      return <WifiOff {...p} />;
    case 'connection-restored':
      return <Wifi {...p} />;
  }
}

export function AlertRow({ alert: a, now, compact = false }: { alert: AlertEvent; now: number; compact?: boolean }) {
  const tone = a.level !== null && a.kind === 'level-rise' ? levelDef(a.level).tone : SEV_TONE[a.severity];
  const dl = DELIVERY[a.delivery];
  const open = needsAttention(a);
  return (
    <li className={`flex gap-3 py-3 ${a.acknowledgedAt !== null ? 'opacity-75' : ''}`}>
      <span className="mt-0.5 grid h-8 w-8 shrink-0 place-items-center rounded-lg border" style={{ color: tone, borderColor: `color-mix(in srgb, ${tone} 40%, transparent)`, background: `color-mix(in srgb, ${tone} 10%, transparent)` }}>
        <KindIcon a={a} />
      </span>
      <div className="min-w-0 flex-1">
        <div className="flex flex-wrap items-center gap-x-2 gap-y-1">
          <p className="font-semibold text-ink">{a.title}</p>
          <span className="rounded px-1.5 py-px font-mono text-[10px] font-semibold tracking-wider uppercase" style={{ color: SEV_TONE[a.severity], background: `color-mix(in srgb, ${SEV_TONE[a.severity]} 12%, transparent)` }}>
            {SEV_LABEL[a.severity]}
          </span>
        </div>
        {!compact && <p className="mt-0.5 text-sm text-ink-2">{a.detail}</p>}
        <p className="mt-1 flex flex-wrap items-center gap-x-3 gap-y-1 font-mono text-[11px] text-muted">
          <time dateTime={iso(a.at)} title={iso(a.at)}>
            {dateTime(a.at)} · {timeAgo(a.at, now)}
          </time>
          {!compact && (
            <span title={dl.hint} className="inline-flex items-center gap-1" style={{ color: dl.tone }}>
              {a.delivery === 'not-configured' ? <BellOff size={11} aria-hidden /> : <Bell size={11} aria-hidden />}
              {dl.label}
              <span className="sr-only">: {dl.hint}</span>
            </span>
          )}
          {!compact && a.acknowledgedAt !== null && (
            <span className="inline-flex items-center gap-1">
              <Check size={11} aria-hidden /> Acknowledged {timeAgo(a.acknowledgedAt, now)}
            </span>
          )}
          {!compact && <OriginBadge origin={a.origin} />}
        </p>
      </div>
      {open && (
        <Button className="self-start" onClick={() => actions.acknowledge(a.id)} aria-label={`Acknowledge: ${a.title}`}>
          <Check size={15} aria-hidden />
          <span className="hidden sm:inline">Acknowledge</span>
        </Button>
      )}
    </li>
  );
}

type Tab = 'active' | 'history';
type Filter = 'all' | 'level' | 'sensor' | 'link';

export function Alerts() {
  const alerts = useApp((s) => s.alerts);
  const historyStatus = useApp((s) => s.historyStatus);
  const now = useNow();
  const [tab, setTab] = useState<Tab>('active');
  const [filter, setFilter] = useState<Filter>('all');

  const active = alerts.filter(needsAttention).sort((a, b) => severityRank(b.severity) - severityRank(a.severity) || b.at - a.at);
  const matches = (a: AlertEvent) =>
    filter === 'all' || (filter === 'level' && (a.kind === 'level-rise' || a.kind === 'level-fall')) || (filter === 'sensor' && a.kind === 'sensor-fault') || (filter === 'link' && a.kind.startsWith('connection'));
  const history = alerts.filter(matches);
  const list = tab === 'active' ? active : history;

  return (
    <div className="space-y-4">
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div role="tablist" aria-label="Alert lists" className="inline-flex rounded-lg border border-line bg-surface p-1">
          {(['active', 'history'] as Tab[]).map((t) => (
            <button
              key={t}
              role="tab"
              type="button"
              id={`tab-${t}`}
              aria-selected={tab === t}
              aria-controls="alert-panel"
              onClick={() => setTab(t)}
              onKeyDown={(e) => {
                if (e.key === 'ArrowRight' || e.key === 'ArrowLeft') {
                  const n: Tab = t === 'active' ? 'history' : 'active';
                  setTab(n);
                  document.getElementById(`tab-${n}`)?.focus();
                }
              }}
              tabIndex={tab === t ? 0 : -1}
              className={`rounded-md px-3 py-1.5 text-sm font-medium ${tab === t ? 'bg-surface-3 text-ink' : 'text-muted hover:text-ink'}`}
            >
              {t === 'active' ? `Active (${active.length})` : `History (${alerts.length})`}
            </button>
          ))}
        </div>
        {tab === 'active' && active.length > 1 && (
          <Button onClick={actions.acknowledgeAll}>
            <CheckCheck size={15} aria-hidden /> Acknowledge all
          </Button>
        )}
        {tab === 'history' && (
          <label className="flex items-center gap-2 text-sm text-muted">
            Show
            <select value={filter} onChange={(e) => setFilter(e.target.value as Filter)} className="rounded-lg border border-line bg-surface-2 px-2 py-1.5 text-sm text-ink">
              <option value="all">All events</option>
              <option value="level">Level changes</option>
              <option value="sensor">Sensor faults</option>
              <option value="link">Connection</option>
            </select>
          </label>
        )}
      </div>

      <Card className="" id="alerts-card">
        <div id="alert-panel" role="tabpanel" aria-labelledby={`tab-${tab}`}>
          {historyStatus === 'loading' && list.length === 0 ? (
            <p className="py-6 text-center text-sm text-muted" role="status">
              Loading alerts…
            </p>
          ) : list.length === 0 ? (
            tab === 'active' ? (
              <EmptyState icon={<CheckCheck size={20} />} title="All clear" body="No open alerts. Anything that needs a person's attention will stay here until it is acknowledged." />
            ) : (
              <EmptyState icon={<Inbox size={20} />} title="No events yet" body="Level changes, sensor faults and connection changes will be logged here." />
            )
          ) : (
            <ul className="-my-3 divide-y divide-line" aria-live={tab === 'active' ? 'polite' : undefined}>
              {list.map((a) => (
                <AlertRow key={a.id} alert={a} now={now} />
              ))}
            </ul>
          )}
        </div>
      </Card>
      <p className="text-xs text-muted">
        Delivery states are simulated in demo mode. The current firmware has no notification channel, so device alerts show as “Dashboard only”.
      </p>
    </div>
  );
}
