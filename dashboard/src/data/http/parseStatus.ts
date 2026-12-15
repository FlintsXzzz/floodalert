import { deriveLevel, isLevel, makeChannels } from '../../domain/levels';
import type { DeviceInfo, Level, LevelSnapshot, SensorChannel } from '../../domain/types';

/**
 * Parses the `GET /api/status` contract (docs/API-CONTRACT.md).
 * The firmware serves this endpoint, but the `sensors` block is only
 * present in a `FLOODALERT_MODE_4LEVEL` build; the default single-threshold
 * ADC status is rejected. Unknown shapes are rejected with a readable
 * reason instead of being guessed at.
 */
interface ParsedStatus {
  snapshot: LevelSnapshot;
  device: Omit<DeviceInfo, 'connection' | 'lastContact'>;
  /** Set when the reported level disagreed with the electrodes. */
  warning?: string;
}

export class ContractError extends Error {}

function bool(v: unknown, field: string): boolean {
  if (typeof v !== 'boolean') throw new ContractError(`"${field}" must be true or false`);
  return v;
}

function optNum(v: unknown): number | null {
  return typeof v === 'number' && Number.isFinite(v) ? v : null;
}

function optStr(v: unknown): string | null {
  return typeof v === 'string' && v.length > 0 && v.length <= 64 ? v : null;
}

export function parseStatus(json: unknown, receivedAt: number, prev: SensorChannel[] | null): ParsedStatus {
  if (typeof json !== 'object' || json === null) throw new ContractError('response is not a JSON object');
  const o = json as Record<string, unknown>;
  const sensors = o.sensors as Record<string, unknown> | undefined;
  if (typeof sensors !== 'object' || sensors === null) {
    throw new ContractError('missing "sensors"; this firmware may still use the single-sensor API');
  }
  const active = [1, 2, 3, 4].map((n) => bool(sensors[`level_${n}`], `sensors.level_${n}`));
  const reading = deriveLevel(active);

  const reported = o.water_level;
  if (!isLevel(reported)) throw new ContractError('"water_level" must be an integer from 0 to 4');

  // Safety first: never show a lower level than either the device or the
  // electrodes indicate.
  const level = Math.max(reported, reading.level) as Level;
  const agrees = reported === reading.level;

  let timestamp = receivedAt;
  if (typeof o.timestamp === 'string') {
    const t = Date.parse(o.timestamp);
    // Devices without NTP send boot-relative or bogus times; fall back to receipt time.
    if (Number.isFinite(t) && Math.abs(t - receivedAt) < 10 * 60_000) timestamp = t;
  }

  const wifi = (o.wifi ?? {}) as Record<string, unknown>;
  const mode = wifi.mode === 'sta' || wifi.mode === 'ap' ? wifi.mode : 'unknown';

  return {
    snapshot: {
      level,
      sensors: makeChannels(active, prev, timestamp),
      consistent: reading.consistent && agrees,
      timestamp,
      origin: 'device',
    },
    device: {
      deviceId: optStr(o.device_id) ?? 'FLOODALERT',
      wifi: { mode, ssid: optStr(wifi.ssid), rssi: optNum(wifi.rssi) },
      uptimeS: optNum(o.uptime_s),
      firmware: optStr(o.firmware),
      ip: optStr(o.ip),
      origin: 'device',
    },
    warning: agrees ? undefined : `Device reported level ${reported}, electrodes indicate ${reading.level}`,
  };
}
