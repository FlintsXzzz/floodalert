import { isLevel } from '../../domain/levels';
import type { DeviceErrorKind, DeviceInfo, LevelSnapshot, LevelStep } from '../../domain/types';
import { LINK, type FloodSource } from '../source';
import { ContractError, parseStatus } from './parseStatus';

/** Thrown when the device answers with a non-OK HTTP status. */
export class HttpError extends Error {
  constructor(public readonly status: number, message?: string) {
    super(message || `Device answered HTTP ${status}`);
    this.name = 'HttpError';
  }
}

/** Single source mapping a poll failure to its kind + user-facing detail,
 * so the two can't drift. `base` only affects the unreachable detail text. */
export function errorDetail(err: unknown, base: string): { kind: DeviceErrorKind; detail: string } {
  if (err instanceof ContractError) return { kind: 'contract', detail: `Unexpected response: ${err.message}` };
  if (err instanceof SyntaxError) return { kind: 'contract', detail: `Unexpected response: response is not valid JSON: ${err.message}` };
  if (err instanceof HttpError) return { kind: 'http', detail: err.message };
  if (err instanceof DOMException && err.name === 'AbortError') return { kind: 'timeout', detail: 'No answer within 3 s' };
  return { kind: 'unreachable', detail: `Cannot reach ${base}. Check that this dashboard is on the same network as the device.` };
}

/** Pure classifier of fetch/poll failures into an error kind. */
export function classifyError(err: unknown): DeviceErrorKind {
  return errorDetail(err, '').kind;
}

/**
 * ESP32 adapter over HTTP polling. Polls only while the tab is visible and
 * backs off after failures, so an unreachable device costs almost nothing.
 * A WebSocket transport can implement the same FloodSource interface later.
 */
export function createHttpSource(baseUrl: string): FloodSource {
  const base = baseUrl.replace(/\/+$/, '');
  const statusSubs = new Set<(s: LevelSnapshot) => void>();
  const deviceSubs = new Set<(d: DeviceInfo) => void>();
  let lastSensors: LevelSnapshot['sensors'] | null = null;
  let lastContact: number | null = null;
  let timer: ReturnType<typeof setTimeout> | undefined;
  let failures = 0;
  let disposed = false;
  let inflight: AbortController | null = null;

  const emitDevice = (d: DeviceInfo) => deviceSubs.forEach((cb) => cb(d));

  const fail = (detail: string, kind: DeviceErrorKind) => {
    failures++;
    emitDevice({
      deviceId: 'FLOODALERT',
      connection: 'error',
      lastContact,
      wifi: { mode: 'unknown', ssid: null, rssi: null },
      uptimeS: null,
      firmware: null,
      ip: null,
      origin: 'device',
      detail,
      errorKind: kind,
    });
  };

  async function poll() {
    if (disposed) return;
    if (typeof document !== 'undefined' && document.hidden) return schedule(LINK.intervalMs);
    inflight = new AbortController();
    const abort = setTimeout(() => inflight?.abort(), 3000);
    try {
      const res = await fetch(`${base}/api/status`, { signal: inflight.signal, cache: 'no-store' });
      if (!res.ok) throw new HttpError(res.status);
      const now = Date.now();
      const parsed = parseStatus(await res.json(), now, lastSensors);
      failures = 0;
      lastContact = now;
      lastSensors = parsed.snapshot.sensors;
      statusSubs.forEach((cb) => cb(parsed.snapshot));
      emitDevice({ ...parsed.device, connection: 'online', lastContact: now, detail: parsed.warning });
    } catch (err) {
      if (disposed) return;
      const { kind, detail } = errorDetail(err, base);
      fail(detail, kind);
    } finally {
      clearTimeout(abort);
      inflight = null;
    }
    // Back off to at most 15 s between attempts while the device is unreachable.
    schedule(failures === 0 ? LINK.intervalMs : Math.min(15_000, LINK.intervalMs * 2 ** Math.min(failures, 3)));
  }

  function schedule(ms: number) {
    if (disposed) return;
    clearTimeout(timer);
    timer = setTimeout(poll, ms);
  }

  const onVisible = () => {
    if (!document.hidden) schedule(0);
  };
  if (typeof document !== 'undefined') document.addEventListener('visibilitychange', onVisible);

  queueMicrotask(() =>
    emitDevice({
      deviceId: 'FLOODALERT',
      connection: 'connecting',
      lastContact: null,
      wifi: { mode: 'unknown', ssid: null, rssi: null },
      uptimeS: null,
      firmware: null,
      ip: null,
      origin: 'device',
    }),
  );
  schedule(0);

  return {
    origin: 'device',
    subscribeStatus(cb) {
      statusSubs.add(cb);
      return () => statusSubs.delete(cb);
    },
    subscribeDevice(cb) {
      deviceSubs.add(cb);
      return () => deviceSubs.delete(cb);
    },
    async loadHistory(sinceMs) {
      try {
        const res = await fetch(`${base}/api/levels?since=${Math.floor(sinceMs / 1000)}`, { cache: 'no-store' });
        if (!res.ok) return [];
        const rows: unknown = await res.json();
        if (!Array.isArray(rows)) return [];
        return rows
          .filter((r): r is { t: number; level: number } => typeof r?.t === 'number' && isLevel(r?.level))
          .map((r) => ({ t: r.t * 1000, level: r.level }) as LevelStep);
      } catch {
        return [];
      }
    },
    dispose() {
      disposed = true;
      clearTimeout(timer);
      inflight?.abort();
      if (typeof document !== 'undefined') document.removeEventListener('visibilitychange', onVisible);
      statusSubs.clear();
      deviceSubs.clear();
    },
  };
}
