import { useSyncExternalStore } from 'react';
import { levelDef } from '../domain/levels';
import type { AlertEvent, ConnectionState, DeviceInfo, LevelSnapshot, LevelStep } from '../domain/types';
import { createHttpSource } from '../data/http/httpSource';
import { createDemoSource, type DemoSource, type Scenario } from '../data/mock/simulator';
import { LINK, type FloodSource } from '../data/source';
import { alertsForChange, nextId, type Observation } from './alertEngine';

export type Mode = 'demo' | 'device';
export type HistoryRange = '1h' | '6h' | '24h';
export const RANGE_MS: Record<HistoryRange, number> = { '1h': 3_600_000, '6h': 21_600_000, '24h': 86_400_000 };

export interface AppState {
  mode: Mode;
  scenario: Scenario;
  deviceUrl: string;
  snapshot: LevelSnapshot | null;
  device: DeviceInfo | null;
  connection: ConnectionState;
  alerts: AlertEvent[];
  steps: LevelStep[];
  historyStatus: 'loading' | 'ready';
}

const MAX_ALERTS = 200;
const MAX_STEPS = 2000;

function readPref(key: string, fallback: string): string {
  try {
    return localStorage.getItem(`floodalert:${key}`) ?? fallback;
  } catch {
    return fallback;
  }
}
function writePref(key: string, value: string) {
  try {
    localStorage.setItem(`floodalert:${key}`, value);
  } catch {
    /* storage unavailable: preferences simply don't persist */
  }
}

let state: AppState = {
  mode: readPref('mode', 'demo') === 'device' ? 'device' : 'demo',
  scenario: 'level-1',
  deviceUrl: readPref('deviceUrl', 'http://floodalert.local'),
  snapshot: null,
  device: null,
  connection: 'connecting',
  alerts: [],
  steps: [],
  historyStatus: 'loading',
};

const listeners = new Set<() => void>();
function set(patch: Partial<AppState>) {
  state = { ...state, ...patch };
  listeners.forEach((l) => l());
}
export const getState = () => state;
function subscribe(l: () => void) {
  listeners.add(l);
  return () => listeners.delete(l);
}

/** Subscribe a component to one slice. Keep selectors returning stored references. */
export function useApp<T>(select: (s: AppState) => T): T {
  return useSyncExternalStore(subscribe, () => select(state), () => select(state));
}

// ---------------------------------------------------------------- source wiring

let source: FloodSource | null = null;
let unsubs: (() => void)[] = [];
let lastObs: Observation | null = null;
let deliveryTimers: ReturnType<typeof setTimeout>[] = [];

function observe(at: number) {
  const s = state.snapshot;
  if (!s) return;
  const obs: Observation = { level: s.level, consistent: s.consistent, sensors: s.sensors, connection: state.connection };
  const fresh = alertsForChange(lastObs, obs, at, s.origin);
  lastObs = obs;
  if (fresh.length) {
    set({ alerts: [...fresh.reverse(), ...state.alerts].slice(0, MAX_ALERTS) });
    fresh.filter((a) => a.delivery === 'pending').forEach(scheduleDelivery);
  }
}

/** Demo only: simulate the notification channel. Nothing is actually sent. */
function scheduleDelivery(a: AlertEvent) {
  deliveryTimers.push(
    setTimeout(() => {
      const up = state.connection === 'online' || state.connection === 'stale';
      updateAlert(a.id, { delivery: up ? 'delivered' : 'queued' });
    }, 900),
  );
}

function updateAlert(id: string, patch: Partial<AlertEvent>) {
  set({ alerts: state.alerts.map((a) => (a.id === id ? { ...a, ...patch } : a)) });
}

function onStatus(s: LevelSnapshot) {
  const prevLevel = state.steps[state.steps.length - 1]?.level;
  const steps = prevLevel === s.level ? state.steps : [...state.steps, { t: s.timestamp, level: s.level }].slice(-MAX_STEPS);
  set({ snapshot: s, steps });
  observe(s.timestamp);
}

function onDevice(d: DeviceInfo) {
  const prev = state.connection;
  set({ device: d, connection: d.connection });
  if (prev !== d.connection) {
    if (d.connection === 'online' && state.mode === 'demo') {
      // Flush notifications that waited for the link.
      set({ alerts: state.alerts.map((a) => (a.delivery === 'queued' ? { ...a, delivery: 'delivered' } : a)) });
    }
    observe(Date.now());
  }
}

/** Downgrade the link when updates stop arriving, whatever the source. */
function watchdog() {
  const d = state.device;
  if (!d || d.lastContact === null || state.connection === 'error' || state.connection === 'connecting') return;
  const age = Date.now() - d.lastContact;
  const next: ConnectionState = age > LINK.offlineAfterMs ? 'offline' : age > LINK.staleAfterMs ? 'stale' : 'online';
  if (next !== state.connection) {
    set({ connection: next, device: { ...d, connection: next } });
    observe(Date.now());
  }
}
setInterval(watchdog, 1000);

function seedDemoAlerts(steps: LevelStep[]): AlertEvent[] {
  const out: AlertEvent[] = [];
  for (let i = 1; i < steps.length; i++) {
    const a = steps[i - 1] as LevelStep;
    const b = steps[i] as LevelStep;
    const d = levelDef(b.level);
    const rise = b.level > a.level;
    const recent = Date.now() - b.t < 20 * 60_000;
    out.push({
      id: nextId(b.t),
      kind: rise ? 'level-rise' : 'level-fall',
      severity: rise ? d.severity : 'info',
      level: b.level,
      at: b.t,
      title: rise ? `Water rose to ${d.label}` : b.level === 0 ? 'Back to NORMAL' : `Water dropped to ${d.label}`,
      detail: b.level === 0 && !rise ? 'All electrodes read dry again.' : `Level ${b.level} of 4. ${d.action}`,
      acknowledgedAt: recent ? null : b.t + 4 * 60_000,
      delivery: 'delivered',
      origin: 'demo',
    });
  }
  return out.reverse();
}

/** Drop steps that repeat the previous level, so every step is a real change. */
export function compact(steps: LevelStep[]): LevelStep[] {
  return steps.filter((s, i) => i === 0 || s.level !== (steps[i - 1] as LevelStep).level);
}

export function connect(mode: Mode = state.mode) {
  unsubs.forEach((u) => u());
  unsubs = [];
  deliveryTimers.forEach(clearTimeout);
  deliveryTimers = [];
  source?.dispose();
  lastObs = null;
  writePref('mode', mode);
  set({ mode, snapshot: null, device: null, connection: 'connecting', alerts: [], steps: [], historyStatus: 'loading' });

  const src = mode === 'demo' ? createDemoSource(state.scenario === 'disconnected' ? 'normal' : state.scenario) : createHttpSource(state.deviceUrl);
  source = src;
  const since = Date.now() - RANGE_MS['24h'];
  void src.loadHistory(since).then((steps) => {
    if (source !== src) return;
    const merged = compact([...steps, ...state.steps.filter((s) => s.t > (steps[steps.length - 1]?.t ?? 0))]);
    set({ steps: merged, historyStatus: 'ready', alerts: mode === 'demo' ? [...state.alerts, ...seedDemoAlerts(steps)] : state.alerts });
  });
  unsubs.push(src.subscribeStatus(onStatus), src.subscribeDevice(onDevice));
}

// ---------------------------------------------------------------- actions

export const actions = {
  setScenario(s: Scenario) {
    set({ scenario: s });
    if (state.mode === 'demo') (source as DemoSource | null)?.setScenario(s);
  },
  setMode(mode: Mode) {
    if (mode !== state.mode) connect(mode);
  },
  setDeviceUrl(url: string) {
    writePref('deviceUrl', url);
    set({ deviceUrl: url });
    if (state.mode === 'device') connect('device');
  },
  acknowledge(id: string) {
    updateAlert(id, { acknowledgedAt: Date.now() });
  },
  acknowledgeAll() {
    const now = Date.now();
    set({ alerts: state.alerts.map((a) => (a.acknowledgedAt === null ? { ...a, acknowledgedAt: now } : a)) });
  },
};
