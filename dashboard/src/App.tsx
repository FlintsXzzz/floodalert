import { Bell, Cpu, FlaskConical, Gauge, History as HistoryIcon, Moon, Siren, Sun, Waves, WifiOff, X } from 'lucide-react';
import { useEffect, useRef, useState, type ReactNode } from 'react';
import { DemoPanel } from './components/DemoPanel';
import { Button, ConnectionPill, OriginBadge } from './components/ui';
import { levelDef, severityRank } from './domain/levels';
import { useNow, useRoute, type Route } from './hooks/useNow';
import { timeAgo } from './lib/format';
import { needsAttention } from './state/alertEngine';
import { actions, useApp } from './state/store';
import { Alerts } from './views/Alerts';
import { Device } from './views/Device';
import { History } from './views/History';
import { Overview } from './views/Overview';
import { Sensors } from './views/Sensors';

const NAV: { id: Route; label: string; icon: ReactNode; title: string }[] = [
  { id: 'overview', label: 'Overview', icon: <Gauge size={18} aria-hidden />, title: 'Overview' },
  { id: 'sensors', label: 'Sensors', icon: <Waves size={18} aria-hidden />, title: 'Sensor monitoring' },
  { id: 'alerts', label: 'Alerts', icon: <Bell size={18} aria-hidden />, title: 'Alert center' },
  { id: 'device', label: 'Device', icon: <Cpu size={18} aria-hidden />, title: 'Device & connectivity' },
  { id: 'history', label: 'History', icon: <HistoryIcon size={18} aria-hidden />, title: 'History' },
];

function Brand() {
  return (
    <a href="#overview" className="flex items-center gap-2.5">
      <span className="grid h-9 w-9 place-items-center rounded-xl bg-accent-soft text-accent ring-1 ring-accent/30">
        <Waves size={19} aria-hidden />
      </span>
      <span className="leading-tight">
        <span className="block font-mono text-[13px] font-semibold tracking-[0.14em] text-ink">FLOODALERT</span>
        <span className="block text-[11px] text-muted">Water level monitor</span>
      </span>
    </a>
  );
}

function ThemeToggle() {
  const [theme, setTheme] = useState<'dark' | 'light' | null>(() => {
    try {
      const t = localStorage.getItem('floodalert:theme');
      return t === 'dark' || t === 'light' ? t : null;
    } catch {
      return null;
    }
  });
  useEffect(() => {
    if (theme) document.documentElement.dataset.theme = theme;
    else delete document.documentElement.dataset.theme;
  }, [theme]);
  const effective = theme ?? (window.matchMedia?.('(prefers-color-scheme: light)').matches ? 'light' : 'dark');
  const next = effective === 'dark' ? 'light' : 'dark';
  return (
    <button
      type="button"
      className="grid h-9 w-9 place-items-center rounded-lg border border-line bg-surface-2 text-ink-2 hover:text-ink"
      aria-label={`Switch to ${next} theme`}
      onClick={() => {
        setTheme(next);
        try {
          localStorage.setItem('floodalert:theme', next);
        } catch {
          /* ignore */
        }
      }}
    >
      {effective === 'dark' ? <Sun size={16} aria-hidden /> : <Moon size={16} aria-hidden />}
    </button>
  );
}

/** Pinned above every page while a high or critical alert is unacknowledged. */
function CriticalBanner() {
  const alerts = useApp((s) => s.alerts);
  const snapshot = useApp((s) => s.snapshot);
  const connection = useApp((s) => s.connection);
  const now = useNow();
  const top = alerts.filter((a) => needsAttention(a) && severityRank(a.severity) >= severityRank('high')).sort((a, b) => severityRank(b.severity) - severityRank(a.severity) || b.at - a.at)[0];

  if (top) {
    const tone = top.level !== null ? levelDef(top.level).tone : 'var(--lv-3)';
    const critical = top.severity === 'critical';
    return (
      <div role="alert" className="sticky top-0 z-30 border-b backdrop-blur" style={{ borderColor: tone, background: `color-mix(in srgb, ${tone} ${critical ? 22 : 14}%, var(--bg))` }}>
        <div className="mx-auto flex max-w-[1400px] flex-wrap items-center gap-x-3 gap-y-2 px-4 py-2.5 sm:px-6">
          <span className={`grid h-8 w-8 shrink-0 place-items-center rounded-full ${critical ? 'pulse-ring' : ''}`} style={{ color: tone, background: `color-mix(in srgb, ${tone} 20%, transparent)` }}>
            {top.kind === 'connection-lost' ? <WifiOff size={16} aria-hidden /> : <Siren size={16} aria-hidden />}
          </span>
          <div className="min-w-0 flex-1">
            <p className="text-sm font-semibold text-ink">
              {top.title}
              {snapshot?.origin === 'demo' && <span className="ml-2 font-mono text-[10px] font-semibold tracking-wider" style={{ color: 'var(--warn)' }}>DEMO</span>}
            </p>
            <p className="truncate text-xs text-ink-2">
              {top.detail} · {timeAgo(top.at, now)}
            </p>
          </div>
          <Button onClick={() => actions.acknowledge(top.id)} className="shrink-0">
            Acknowledge
          </Button>
        </div>
      </div>
    );
  }
  if (connection === 'offline' && snapshot) {
    return (
      <div role="status" className="sticky top-0 z-30 border-b border-line bg-surface-2/95 backdrop-blur">
        <p className="mx-auto flex max-w-[1400px] items-center gap-2 px-4 py-2 text-sm text-ink-2 sm:px-6">
          <WifiOff size={15} style={{ color: 'var(--bad)' }} aria-hidden /> Device offline. Showing the last reading from {timeAgo(snapshot.timestamp, now)}.
        </p>
      </div>
    );
  }
  return null;
}

function DemoDialog({ open, onClose }: { open: boolean; onClose: () => void }) {
  const ref = useRef<HTMLDialogElement>(null);
  useEffect(() => {
    const d = ref.current;
    if (!d) return;
    if (open && !d.open) d.showModal();
    if (!open && d.open) d.close();
  }, [open]);
  return (
    // Native <dialog> backdrop click (target is the dialog itself); keyboard users close via Esc (native) or the Close button below.
    /* eslint-disable-next-line jsx-a11y/click-events-have-key-events, jsx-a11y/no-noninteractive-element-interactions -- native dialog backdrop click; Esc and the Close button are the keyboard equivalents */
    <dialog ref={ref} onClose={onClose} onClick={(e) => e.target === ref.current && onClose()} aria-labelledby="demo-h" className="m-auto w-[min(420px,calc(100vw-32px))] rounded-2xl border border-line bg-surface p-0 text-ink shadow-2xl">
      <div className="flex items-center justify-between border-b border-line px-4 py-3">
        <h2 id="demo-h" className="flex items-center gap-2 font-semibold">
          <FlaskConical size={16} className="text-warn" aria-hidden /> Demo scenarios
        </h2>
        <button type="button" onClick={onClose} className="grid h-8 w-8 place-items-center rounded-lg text-muted hover:bg-surface-2 hover:text-ink" aria-label="Close">
          <X size={16} aria-hidden />
        </button>
      </div>
      <div className="p-4">
        <DemoPanel onPicked={onClose} />
      </div>
    </dialog>
  );
}

export default function App() {
  const route = useRoute();
  const mode = useApp((s) => s.mode);
  const connection = useApp((s) => s.connection);
  const alerts = useApp((s) => s.alerts);
  const snapshot = useApp((s) => s.snapshot);
  const [demoOpen, setDemoOpen] = useState(false);
  const [announce, setAnnounce] = useState('');
  const prevMode = useRef(mode);
  const open = alerts.filter(needsAttention).length;
  const page = NAV.find((n) => n.id === route) ?? (NAV[0] as (typeof NAV)[number]);

  const snapshotLevel = snapshot?.level;
  useEffect(() => {
    const lv = snapshotLevel !== undefined ? levelDef(snapshotLevel).label : '…';
    document.title = `${lv} · FLOODALERT${mode === 'demo' ? ' (demo)' : ''}`;
  }, [snapshotLevel, mode]);

  // Announce demo↔live origin switches to screen readers. connect() resets
  // snapshot/alerts in the store, so the switch would otherwise be silent.
  // The initial mount is deliberately not announced.
  useEffect(() => {
    if (prevMode.current === mode) return;
    setAnnounce(
      mode === 'device'
        ? 'Live device data. Demo alerts cleared.'
        : 'Demo data. Device alerts cleared.',
    );
    prevMode.current = mode;
  }, [mode]);

  const navLink = (n: (typeof NAV)[number], variant: 'side' | 'bottom') => {
    const current = n.id === route;
    const badge = n.id === 'alerts' && open > 0 ? open : null;
    if (variant === 'side') {
      return (
        <a key={n.id} href={`#${n.id}`} aria-current={current ? 'page' : undefined} className={`flex items-center gap-3 rounded-lg px-3 py-2 text-sm font-medium transition-colors ${current ? 'bg-surface-3 text-ink' : 'text-ink-2 hover:bg-surface-2 hover:text-ink'}`}>
          <span className={current ? 'text-accent' : ''}>{n.icon}</span>
          {n.label}
          {badge && <span className="ml-auto rounded-full px-1.5 py-px font-mono text-[11px] font-semibold" style={{ background: 'var(--lv-4)', color: '#fff' }}>{badge}<span className="sr-only"> open alerts</span></span>}
        </a>
      );
    }
    return (
      <a key={n.id} href={`#${n.id}`} aria-current={current ? 'page' : undefined} className={`relative flex min-w-0 flex-1 flex-col items-center gap-0.5 py-2 text-[11px] font-medium ${current ? 'text-accent' : 'text-muted'}`}>
        {n.icon}
        <span className="truncate">{n.label}</span>
        {badge && (
          <span className="absolute top-1 left-1/2 ml-2 min-w-4 rounded-full px-1 text-center font-mono text-[10px] leading-4 font-semibold" style={{ background: 'var(--lv-4)', color: '#fff' }}>
            {badge}
            <span className="sr-only"> open alerts</span>
          </span>
        )}
      </a>
    );
  };

  return (
    <div className="min-h-dvh">
      <a href="#main" className="sr-only focus:not-sr-only focus:fixed focus:top-2 focus:left-2 focus:z-50 focus:rounded-lg focus:bg-accent focus:px-3 focus:py-2 focus:text-accent-ink">
        Skip to content
      </a>

      <div className="lg:grid lg:grid-cols-[272px_minmax(0,1fr)]">
        {/* Sidebar (desktop) */}
        <aside className="sticky top-0 hidden h-dvh flex-col gap-6 overflow-y-auto border-r border-line bg-surface/60 p-4 lg:flex">
          <Brand />
          <nav aria-label="Main">
            <div className="space-y-1">{NAV.map((n) => navLink(n, 'side'))}</div>
          </nav>
          <section aria-labelledby="demo-side-h" className="mt-auto rounded-xl border border-line bg-surface p-3">
            <h2 id="demo-side-h" className="eyebrow mb-2.5 flex items-center gap-1.5">
              <FlaskConical size={12} aria-hidden /> Demo mode
            </h2>
            <DemoPanel />
          </section>
        </aside>

        <div className="min-w-0">
          <CriticalBanner />
          <header className="flex items-center gap-3 px-4 pt-4 sm:px-6 lg:pt-6">
            <div className="lg:hidden">
              <Brand />
            </div>
            <h1 className="hidden text-xl font-semibold tracking-tight text-ink lg:block">{page.title}</h1>
            <div className="ml-auto flex items-center gap-2">
              <span className="hidden sm:inline-flex">
                <OriginBadge origin={mode} />
              </span>
              <ConnectionPill state={connection} compact />
              {mode === 'demo' && (
                <button type="button" onClick={() => setDemoOpen(true)} className="grid h-9 w-9 place-items-center rounded-lg border text-warn lg:hidden" style={{ borderColor: 'color-mix(in srgb, var(--warn) 50%, transparent)' }} aria-label="Open demo scenarios">
                  <FlaskConical size={16} aria-hidden />
                </button>
              )}
              <ThemeToggle />
            </div>
          </header>
          <div className="flex items-center justify-between gap-3 px-4 pt-4 sm:px-6 lg:hidden">
            <h1 className="text-lg font-semibold tracking-tight text-ink">{page.title}</h1>
            <span className="sm:hidden">
              <OriginBadge origin={mode} />
            </span>
          </div>

          <main id="main" tabIndex={-1} className="mx-auto max-w-[1400px] px-4 pt-4 pb-28 outline-none sm:px-6 lg:pb-10">
            <p role="status" aria-live="polite" className="sr-only">
              {announce}
            </p>
            {route === 'overview' && <Overview />}
            {route === 'sensors' && <Sensors />}
            {route === 'alerts' && <Alerts />}
            {route === 'device' && <Device />}
            {route === 'history' && <History />}
            <footer className="mt-8 border-t border-line pt-4 text-xs text-muted">
              {mode === 'demo'
                ? 'DEMO MODE: every value on screen comes from a built-in simulator, not from the ESP32.'
                : 'LIVE DEVICE: values come from the configured device address.'}{' '}
              Levels are discrete electrode states, not measured heights.
            </footer>
          </main>
        </div>
      </div>

      {/* Bottom nav (mobile) */}
      <nav aria-label="Main" className="fixed inset-x-0 bottom-0 z-30 flex border-t border-line bg-surface/95 pb-[env(safe-area-inset-bottom)] backdrop-blur lg:hidden">
        {NAV.map((n) => navLink(n, 'bottom'))}
      </nav>

      <DemoDialog open={demoOpen} onClose={() => setDemoOpen(false)} />
    </div>
  );
}
