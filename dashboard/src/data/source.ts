import type { DataOrigin, DeviceInfo, LevelSnapshot, LevelStep } from '../domain/types';

/**
 * The four provider roles the UI depends on. A transport (the demo simulator
 * or the ESP32 HTTP adapter) implements all of them; the UI only sees this
 * interface, so swapping REST for WebSocket later touches one file.
 *
 * - Sensor data provider   → subscribeStatus
 * - Device status provider → subscribeDevice
 * - Historical provider    → loadHistory
 * - Alert provider         → derived in the store from status + device changes
 *                            (see state/alertEngine.ts), so alerts behave the
 *                            same for demo and device data.
 */
export interface FloodSource {
  readonly origin: DataOrigin;
  subscribeStatus(cb: (s: LevelSnapshot) => void): () => void;
  subscribeDevice(cb: (d: DeviceInfo) => void): () => void;
  /** Level steps since `sinceMs`, oldest first. Empty when unsupported. */
  loadHistory(sinceMs: number): Promise<LevelStep[]>;
  dispose(): void;
}

/** Timing used to decide whether a device is still talking to us. */
export const LINK = {
  /** Expected interval between updates. */
  intervalMs: 2000,
  /** No update for this long → "stale" (amber). */
  staleAfterMs: 5000,
  /** No update for this long → "offline" (red). */
  offlineAfterMs: 9000,
} as const;
