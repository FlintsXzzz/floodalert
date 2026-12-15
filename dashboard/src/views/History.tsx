import { LineChart } from 'lucide-react';
import { useMemo, useState } from 'react';
import { StepChart, levelAt } from '../components/StepChart';
import { Card, EmptyState, LevelChip, OriginBadge, Skeleton } from '../components/ui';
import type { Level } from '../domain/types';
import { useNow } from '../hooks/useNow';
import { dateTime, iso, span } from '../lib/format';
import { RANGE_MS, useApp, type HistoryRange } from '../state/store';

export function History() {
  const steps = useApp((s) => s.steps);
  const status = useApp((s) => s.historyStatus);
  const mode = useApp((s) => s.mode);
  const connection = useApp((s) => s.connection);
  const snapshot = useApp((s) => s.snapshot);
  const now = useNow();
  const [range, setRange] = useState<HistoryRange>('24h');
  const from = now - RANGE_MS[range];

  const stats = useMemo(() => {
    const changes = steps.filter((s) => s.t > from);
    const timeAbove: number[] = [0, 0, 0, 0, 0];
    const pts = [{ t: from, level: levelAt(steps, from) }, ...changes];
    pts.forEach((p, i) => {
      const end = pts[i + 1]?.t ?? now;
      timeAbove[p.level] = (timeAbove[p.level] ?? 0) + (end - p.t);
    });
    const peak = Math.max(...pts.map((p) => p.level)) as Level;
    const wetMs = timeAbove.slice(1).reduce((a, b) => a + b, 0);
    return { changes, peak, wetMs, timeAbove };
  }, [steps, from, now]);

  const rows = [...stats.changes].reverse();

  return (
    <div className="space-y-4">
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div role="group" aria-label="Time range" className="inline-flex rounded-lg border border-line bg-surface p-1">
          {(['1h', '6h', '24h'] as HistoryRange[]).map((r) => (
            <button key={r} type="button" aria-pressed={range === r} onClick={() => setRange(r)} className={`rounded-md px-3 py-1.5 font-mono text-sm ${range === r ? 'bg-surface-3 text-ink' : 'text-muted hover:text-ink'}`}>
              {r}
            </button>
          ))}
        </div>
        {snapshot && <OriginBadge origin={snapshot.origin} />}
      </div>

      <Card title="Water level" eyebrow={`Last ${range}`} id="hist">
        {status === 'loading' ? (
          <Skeleton className="h-[260px] w-full" />
        ) : steps.length === 0 ? (
          <EmptyState icon={<LineChart size={20} />} title="No history yet" body={mode === 'device' ? 'The device has not provided /api/history yet. New readings are recorded here while this page is open.' : 'History will appear as readings arrive.'} />
        ) : (
          <StepChart steps={steps} from={from} to={now} height={260} staleAfter={connection !== 'online' && snapshot ? snapshot.timestamp : null} />
        )}
        <p className="mt-2 text-xs text-muted">Step chart: the level holds until an electrode changes state. Shaded colour shows the level during each period.</p>
      </Card>

      {status === 'ready' && steps.length > 0 && (
        <div className="grid gap-4 lg:grid-cols-3">
          <Card title="Summary" eyebrow={`Last ${range}`} id="sum">
            <dl className="grid grid-cols-2 gap-3">
              <div>
                <dt className="eyebrow">Peak</dt>
                <dd className="mt-1.5">
                  <LevelChip level={stats.peak} size="sm" />
                </dd>
              </div>
              <div>
                <dt className="eyebrow">Changes</dt>
                <dd className="mt-1 text-xl font-semibold text-ink">{stats.changes.length}</dd>
              </div>
              <div className="col-span-2">
                <dt className="eyebrow">Time with water on the probe</dt>
                <dd className="mt-1 text-xl font-semibold text-ink">{span(stats.wetMs)}</dd>
              </div>
            </dl>
          </Card>
          <Card title="Level changes" eyebrow={`${rows.length} events`} className="lg:col-span-2" id="changes">
            {rows.length === 0 ? (
              <p className="py-4 text-sm text-muted">No changes in this range.</p>
            ) : (
              <div className="-mx-1 max-h-72 overflow-auto px-1">
                <table className="w-full text-sm">
                  <caption className="sr-only">Level changes, newest first</caption>
                  <thead>
                    <tr className="text-left">
                      <th scope="col" className="eyebrow pb-2 font-normal">Time</th>
                      <th scope="col" className="eyebrow pb-2 font-normal">Level</th>
                      <th scope="col" className="eyebrow hidden pb-2 font-normal sm:table-cell">Direction</th>
                    </tr>
                  </thead>
                  <tbody className="divide-y divide-line">
                    {rows.map((r) => {
                      const before = levelAt(steps, r.t - 1);
                      return (
                        <tr key={r.t}>
                          <td className="py-2 pr-3 font-mono text-[12px] whitespace-nowrap text-ink-2">
                            <time dateTime={iso(r.t)}>{dateTime(r.t)}</time>
                          </td>
                          <td className="py-2 pr-3">
                            <LevelChip level={r.level} size="sm" />
                          </td>
                          <td className="hidden py-2 text-ink-2 sm:table-cell">{r.level > before ? `Rose from L${before}` : `Fell from L${before}`}</td>
                        </tr>
                      );
                    })}
                  </tbody>
                </table>
              </div>
            )}
          </Card>
        </div>
      )}
    </div>
  );
}
