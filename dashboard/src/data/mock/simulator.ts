import { channelsForLevel, deriveLevel, makeChannels } from '../../domain/levels';
import type { DeviceInfo, LevelSnapshot, LevelStep, SensorChannel } from '../../domain/types';
import { LINK, type FloodSource } from '../source';
import { seedHistory } from './seed';

export type Scenario = 'normal' | 'level-1' | 'level-2' | 'level-3' | 'level-4' | 'disconnected' | 'sensor-fault';

export const SCENARIOS: { id: Scenario; label: string; hint: string }[] = [
  { id: 'normal', label: 'Normal', hint: 'All electrodes dry' },
  { id: 'level-1', label: 'Level 1', hint: 'WASPADA' },
  { id: 'level-2', label: 'Level 2', hint: 'SIAGA' },
  { id: 'level-3', label: 'Level 3', hint: 'SIAGA TINGGI' },
  { id: 'level-4', label: 'Level 4', hint: 'BAHAYA' },
  { id: 'disconnected', label: 'Disconnected', hint: 'Device stops answering' },
  { id: 'sensor-fault', label: 'Sensor fault', hint: 'Electrode 2 reads dry under a wet electrode 3' },
];

export interface DemoSource extends FloodSource {
  setScenario(s: Scenario): void;
  readonly scenario: Scenario;
}

const STEP_MS = 1200; // water crosses one electrode per step, so changes look physical

/** Simulated ESP32. Everything it emits is tagged origin: 'demo'. */
export function createDemoSource(initial: Scenario = 'level-1', now = Date.now()): DemoSource {
  const statusSubs = new Set<(s: LevelSnapshot) => void>();
  const deviceSubs = new Set<(d: DeviceInfo) => void>();
  const bootAt = now - 3 * 86_400_000 - 4 * 3_600_000; // "up" 3 d 4 h
  const history = seedHistory(now, initial === 'level-1' ? 1 : 0);

  let scenario: Scenario = initial;
  let active = channelsForLevel(history[history.length - 1]?.level ?? 0);
  let sensors: SensorChannel[] = makeChannels(active, null, history[history.length - 1]?.t ?? now);
  let rssi = -63;
  let connected = true;
  let lastContact = now;
  let stepTimer: ReturnType<typeof setInterval> | undefined;
  let beatTimer: ReturnType<typeof setInterval> | undefined;

  const snapshot = (t: number): LevelSnapshot => {
    const r = deriveLevel(active);
    return { level: r.level, sensors, consistent: r.consistent, timestamp: t, origin: 'demo' };
  };

  const device = (t: number): DeviceInfo => ({
    deviceId: 'FLOODALERT-01',
    connection: connected ? 'online' : 'offline',
    lastContact,
    wifi: { mode: 'sta', ssid: 'LAB-FISIKA', rssi: connected ? rssi : null },
    uptimeS: Math.floor((t - bootAt) / 1000),
    firmware: '0.3.0-demo',
    ip: '192.168.1.42',
    origin: 'demo',
  });

  function target(): boolean[] | null {
    switch (scenario) {
      case 'normal': return channelsForLevel(0);
      case 'level-1': return channelsForLevel(1);
      case 'level-2': return channelsForLevel(2);
      case 'level-3': return channelsForLevel(3);
      case 'level-4': return channelsForLevel(4);
      case 'sensor-fault': return [true, false, true, false];
      case 'disconnected': return null;
    }
  }

  /** Move one electrode per step toward the target, like rising or falling water. */
  function step() {
    const goal = target();
    if (!goal) return;
    const t = Date.now();
    const next = [...active];
    if (scenario === 'sensor-fault') {
      for (let i = 0; i < 4; i++) next[i] = goal[i] as boolean;
    } else {
      const cur = deriveLevel(active).level;
      const want = deriveLevel(goal).level;
      if (cur < want) next[cur] = true;
      else if (cur > want) next[cur - 1] = false;
      else for (let i = 0; i < 4; i++) next[i] = goal[i] as boolean; // repair any fault pattern
    }
    if (next.some((v, i) => v !== active[i])) {
      active = next;
      sensors = makeChannels(active, sensors, t);
    }
  }

  function beat() {
    if (!connected) return;
    const t = Date.now();
    rssi = Math.max(-78, Math.min(-52, rssi + Math.round((Math.random() - 0.5) * 4)));
    lastContact = t;
    statusSubs.forEach((cb) => cb(snapshot(t)));
    deviceSubs.forEach((cb) => cb(device(t)));
  }

  beatTimer = setInterval(beat, LINK.intervalMs);
  stepTimer = setInterval(() => {
    if (connected) {
      const before = active.join();
      step();
      if (active.join() !== before) {
        const t = Date.now();
        lastContact = t;
        statusSubs.forEach((cb) => cb(snapshot(t)));
      }
    }
  }, STEP_MS);

  return {
    origin: 'demo',
    get scenario() {
      return scenario;
    },
    setScenario(s) {
      scenario = s;
      const wasConnected = connected;
      connected = s !== 'disconnected';
      if (connected && !wasConnected) beat();
    },
    subscribeStatus(cb) {
      statusSubs.add(cb);
      queueMicrotask(() => cb(snapshot(lastContact)));
      return () => statusSubs.delete(cb);
    },
    subscribeDevice(cb) {
      deviceSubs.add(cb);
      queueMicrotask(() => cb(device(Date.now())));
      return () => deviceSubs.delete(cb);
    },
    async loadHistory(sinceMs) {
      // A short delay keeps the loading state honest and visible.
      await new Promise((r) => setTimeout(r, 450));
      return history.filter((s, i) => s.t >= sinceMs || history[i + 1] === undefined || (history[i + 1] as LevelStep).t > sinceMs);
    },
    dispose() {
      clearInterval(beatTimer);
      clearInterval(stepTimer);
      beatTimer = stepTimer = undefined;
      statusSubs.clear();
      deviceSubs.clear();
    },
  };
}

