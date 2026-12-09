// Core domain model. Shared by the mock simulator, the HTTP adapter and the UI,
// so the UI never knows which source produced a reading.

/** Discrete alert level: 0 = NORMAL … 4 = BAHAYA. Never a physical height. */
export type Level = 0 | 1 | 2 | 3 | 4;

export type ChannelId = 1 | 2 | 3 | 4;

/** Where a reading came from. Demo data is never shown as device data. */
export type DataOrigin = 'demo' | 'device';

export type SignalState = 'ok' | 'stale' | 'fault' | 'unknown';

export interface SensorChannel {
  id: ChannelId;
  /** GPIO number for the active pin profile (see firmware pin_profile.h). */
  gpio: number;
  /** Electrode is wet (circuit conducting) after firmware debounce. */
  active: boolean;
  signal: SignalState;
  /** Epoch ms of the last state change, if known. */
  changedAt: number | null;
}

export interface LevelSnapshot {
  level: Level;
  sensors: SensorChannel[];
  /** False when an upper electrode is wet while a lower one is dry. */
  consistent: boolean;
  /** Epoch ms the reading was taken (device clock or demo clock). */
  timestamp: number;
  origin: DataOrigin;
}

export type ConnectionState = 'connecting' | 'online' | 'stale' | 'offline' | 'error';

/** How a device failure happened, so the UI can give kind-specific advice. */
export type DeviceErrorKind = 'contract' | 'timeout' | 'http' | 'unreachable';

export interface DeviceInfo {
  deviceId: string;
  connection: ConnectionState;
  /** Epoch ms of the last successful response or heartbeat. */
  lastContact: number | null;
  wifi: { mode: 'sta' | 'ap' | 'unknown'; ssid: string | null; rssi: number | null };
  uptimeS: number | null;
  firmware: string | null;
  ip: string | null;
  origin: DataOrigin;
  /** Human-readable reason for 'error' or 'offline'. */
  detail?: string;
  /** Kind of failure behind `detail`, when the source could classify it. */
  errorKind?: DeviceErrorKind;
}

export type Severity = 'info' | 'warning' | 'elevated' | 'high' | 'critical';

type AlertKind = 'level-rise' | 'level-fall' | 'sensor-fault' | 'connection-lost' | 'connection-restored';

export type Delivery = 'pending' | 'delivered' | 'queued' | 'failed' | 'not-configured';

export interface AlertEvent {
  id: string;
  kind: AlertKind;
  severity: Severity;
  level: Level | null;
  at: number;
  title: string;
  detail: string;
  acknowledgedAt: number | null;
  delivery: Delivery;
  origin: DataOrigin;
}

/** One step of the level history: the level holds from `t` until the next step. */
export interface LevelStep {
  t: number;
  level: Level;
}
