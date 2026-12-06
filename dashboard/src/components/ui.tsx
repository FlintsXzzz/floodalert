import { AlertTriangle, CircleSlash, FlaskConical, Radio, RefreshCw, WifiOff } from 'lucide-react';
import type { ReactNode } from 'react';
import { levelDef } from '../domain/levels';
import type { ConnectionState, DataOrigin, DeviceErrorKind, Level } from '../domain/types';

export function Card({ title, eyebrow, action, children, className = '', id }: { title?: ReactNode; eyebrow?: string; action?: ReactNode; children: ReactNode; className?: string; id?: string }) {
  return (
    <section className={`card min-w-0 ${className}`} aria-labelledby={id && title ? `${id}-h` : undefined}>
      {(title || action) && (
        <header className="flex items-start justify-between gap-3 px-4 pt-4 sm:px-5">
          <div className="min-w-0">
            {eyebrow && <p className="eyebrow mb-1">{eyebrow}</p>}
            {title && (
              <h2 id={id ? `${id}-h` : undefined} className="text-[15px] font-semibold text-ink">
                {title}
              </h2>
            )}
          </div>
          {action}
        </header>
      )}
      <div className="p-4 sm:p-5">{children}</div>
    </section>
  );
}

export function LevelChip({ level, size = 'md' }: { level: Level; size?: 'sm' | 'md' }) {
  const d = levelDef(level);
  return (
    <span
      className={`inline-flex items-center gap-1.5 rounded-full border font-mono font-semibold whitespace-nowrap ${size === 'sm' ? 'px-2 py-0.5 text-[11px]' : 'px-2.5 py-1 text-xs'}`}
      style={{ color: d.tone, borderColor: `color-mix(in srgb, ${d.tone} 45%, transparent)`, background: `color-mix(in srgb, ${d.tone} 12%, transparent)` }}
    >
      <span aria-hidden className="h-1.5 w-1.5 rounded-full" style={{ background: d.tone }} />
      L{level} · {d.label}
    </span>
  );
}

const CONN: Record<ConnectionState, { label: string; tone: string; icon: ReactNode }> = {
  connecting: { label: 'Connecting', tone: 'var(--muted)', icon: <RefreshCw size={13} className="animate-spin motion-reduce:animate-none" aria-hidden /> },
  online: { label: 'Online', tone: 'var(--ok)', icon: <span aria-hidden className="pulse-ring h-2 w-2 rounded-full bg-current" /> },
  stale: { label: 'Delayed', tone: 'var(--warn)', icon: <span aria-hidden className="h-2 w-2 rounded-full bg-current" /> },
  offline: { label: 'Offline', tone: 'var(--bad)', icon: <WifiOff size={13} aria-hidden /> },
  error: { label: 'Unreachable', tone: 'var(--bad)', icon: <CircleSlash size={13} aria-hidden /> },
};

export function ConnectionPill({ state, compact = false }: { state: ConnectionState; compact?: boolean }) {
  const c = CONN[state];
  return (
    <span
      className="inline-flex items-center gap-1.5 rounded-full border border-line bg-surface-2 px-2.5 py-1 text-xs font-medium whitespace-nowrap"
      style={{ color: c.tone }}
    >
      {c.icon}
      <span className={compact ? 'sr-only sm:not-sr-only' : ''}>
        <span className="sr-only">Connection: </span>
        {c.label}
      </span>
    </span>
  );
}

/** Title/body for an ErrorNote, chosen by failure kind. Falls back to the
 * generic "did not answer" wording when the kind is unknown or absent (e.g.
 * the mock demo source). */
export function errorNoteByKind(kind?: DeviceErrorKind, detail?: string): { title: string; body: string } {
  const body = detail ?? 'The device has not answered.';
  switch (kind) {
    case 'contract':
      return {
        title: 'Device answered in an unexpected format',
        body: `The firmware returned a shape this dashboard doesn't understand. It must serve the 4-level status shape described in docs/API-CONTRACT.md (sensors.level_1 to level_4 plus water_level from 0 to 4). ${body.replace(/^Unexpected response:\s*/, '')}`,
      };
    case 'http':
      return { title: 'Device answered with an error', body };
    case 'unreachable':
      return {
        title: 'Cannot reach the device',
        body: detail ?? 'Check the device address and that this dashboard is on the same network as the device.',
      };
    case 'timeout':
      return { title: 'The device did not answer in time', body };
    default:
      return { title: 'The device did not answer', body };
  }
}

/** Always visible next to any value that came from the simulator. */
export function OriginBadge({ origin, className = '' }: { origin: DataOrigin; className?: string }) {
  if (origin === 'demo') {
    return (
      <span className={`demo-hatch inline-flex items-center gap-1 rounded-md border px-1.5 py-0.5 font-mono text-[10px] font-semibold tracking-wider whitespace-nowrap ${className}`} style={{ color: 'var(--warn)', borderColor: 'color-mix(in srgb, var(--warn) 50%, transparent)' }}>
        <FlaskConical size={11} aria-hidden />
        DEMO DATA
      </span>
    );
  }
  return (
    <span className={`inline-flex items-center gap-1 rounded-md border border-accent/50 bg-accent-soft px-1.5 py-0.5 font-mono text-[10px] font-semibold tracking-wider text-accent whitespace-nowrap ${className}`}>
      <Radio size={11} aria-hidden />
      LIVE DEVICE
    </span>
  );
}

export function SignalBars({ bars, label }: { bars: number; label: string }) {
  return (
    <span className="inline-flex items-end gap-[3px]" role="img" aria-label={label}>
      {[1, 2, 3, 4].map((b) => (
        <span key={b} className="w-[4px] rounded-sm" style={{ height: 4 + b * 3, background: b <= bars ? 'var(--accent)' : 'var(--line-strong)' }} />
      ))}
    </span>
  );
}

export function Skeleton({ className = '' }: { className?: string }) {
  return <div aria-hidden className={`skeleton ${className}`} />;
}

export function EmptyState({ icon, title, body, action }: { icon: ReactNode; title: string; body?: string; action?: ReactNode }) {
  return (
    <div className="flex flex-col items-center gap-2 px-4 py-10 text-center">
      <div className="grid h-11 w-11 place-items-center rounded-full border border-line bg-surface-2 text-muted">{icon}</div>
      <p className="font-medium text-ink">{title}</p>
      {body && <p className="max-w-sm text-sm text-muted">{body}</p>}
      {action}
    </div>
  );
}

export function ErrorNote({ title, body, action }: { title: string; body: string; action?: ReactNode }) {
  return (
    <div role="alert" className="flex gap-3 rounded-xl border p-3.5 text-sm" style={{ borderColor: 'color-mix(in srgb, var(--bad) 45%, transparent)', background: 'color-mix(in srgb, var(--bad) 8%, transparent)' }}>
      <AlertTriangle size={18} className="mt-0.5 shrink-0" style={{ color: 'var(--bad)' }} aria-hidden />
      <div className="min-w-0 space-y-1">
        <p className="font-semibold text-ink">{title}</p>
        <p className="break-words text-ink-2">{body}</p>
        {action}
      </div>
    </div>
  );
}

export function Button({ children, onClick, variant = 'secondary', className = '', ...rest }: { children: ReactNode; onClick?: () => void; variant?: 'primary' | 'secondary' | 'ghost'; className?: string } & Omit<React.ButtonHTMLAttributes<HTMLButtonElement>, 'onClick'>) {
  const v =
    variant === 'primary'
      ? 'bg-accent text-accent-ink hover:brightness-110 border-transparent'
      : variant === 'ghost'
        ? 'border-transparent text-ink-2 hover:bg-surface-2 hover:text-ink'
        : 'border-line bg-surface-2 text-ink hover:border-line-strong hover:bg-surface-3';
  return (
    <button type="button" onClick={onClick} className={`inline-flex min-h-9 items-center justify-center gap-1.5 rounded-lg border px-3 text-sm font-medium transition-colors disabled:opacity-50 ${v} ${className}`} {...rest}>
      {children}
    </button>
  );
}

export function KV({ k, v, mono = false }: { k: string; v: ReactNode; mono?: boolean }) {
  return (
    <div className="flex items-baseline justify-between gap-4 border-b border-line py-2.5 last:border-0">
      <dt className="text-sm text-muted">{k}</dt>
      <dd className={`min-w-0 text-right text-sm break-words text-ink ${mono ? 'font-mono' : ''}`}>{v}</dd>
    </div>
  );
}
