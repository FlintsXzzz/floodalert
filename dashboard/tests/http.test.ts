import { describe, expect, it, vi } from 'vitest';
import { classifyError, createHttpSource, errorDetail, HttpError, parseHistoryRows } from '../src/data/http/httpSource';
import { ContractError, parseStatus } from '../src/data/http/parseStatus';
import { errorNoteByKind } from '../src/components/ui';
import type { DeviceInfo } from '../src/domain/types';

describe('classifyError', () => {
  it('maps ContractError to contract', () => {
    expect(classifyError(new ContractError('missing "sensors"'))).toBe('contract');
    expect(classifyError(new ContractError('"water_level" must be an integer from 0 to 4'))).toBe('contract');
  });
  it('maps a non-OK HTTP status to http', () => {
    expect(classifyError(new HttpError(500))).toBe('http');
    expect(classifyError(new HttpError(404, 'Device answered HTTP 404'))).toBe('http');
    expect(classifyError(new HttpError(503))).toBe('http');
  });
  it('maps AbortError to timeout', () => {
    expect(classifyError(new DOMException('', 'AbortError'))).toBe('timeout');
  });
  it('maps invalid JSON (SyntaxError) to contract with a not-valid-JSON detail', () => {
    expect(classifyError(new SyntaxError('Unexpected token <'))).toBe('contract');
    const d = errorDetail(new SyntaxError('Unexpected token <'), 'http://device');
    expect(d.kind).toBe('contract');
    expect(d.detail).toContain('not valid JSON');
  });
  it('maps a non-Abort DOMException to unreachable', () => {
    expect(classifyError(new DOMException('denied', 'SecurityError'))).toBe('unreachable');
  });
  it('maps every other fetch failure to unreachable', () => {
    expect(classifyError(new Error('Failed to fetch'))).toBe('unreachable');
    expect(classifyError(new TypeError('Failed to fetch'))).toBe('unreachable');
    expect(classifyError(null)).toBe('unreachable');
    expect(classifyError('boom')).toBe('unreachable');
  });
});

describe('errorDetail', () => {
  it('pins the ContractError kind and detail', () => {
    expect(errorDetail(new ContractError('missing "sensors"'), 'http://device')).toEqual({
      kind: 'contract',
      detail: 'Unexpected response: missing "sensors"',
    });
  });
  it('pins the HttpError(500) kind and detail', () => {
    expect(errorDetail(new HttpError(500), 'http://device')).toEqual({
      kind: 'http',
      detail: 'Device answered HTTP 500',
    });
  });
  it('pins the AbortError kind and detail', () => {
    expect(errorDetail(new DOMException('', 'AbortError'), 'http://device')).toEqual({
      kind: 'timeout',
      detail: 'No answer within 3 s',
    });
  });
});

describe('errorNoteByKind', () => {
  it('strips the "Unexpected response:" prefix from the contract body', () => {
    const { kind, detail } = errorDetail(new ContractError('missing "sensors"'), 'http://device');
    const note = errorNoteByKind(kind, detail);
    expect(note.title).toBe('Device answered in an unexpected format');
    expect(note.body).not.toContain('Unexpected response:');
    expect(note.body).toContain('missing "sensors"');
  });
  it('uses the timeout title for timeout failures', () => {
    const { kind, detail } = errorDetail(new DOMException('', 'AbortError'), 'http://device');
    const note = errorNoteByKind(kind, detail);
    expect(note.title).toBe('The device did not answer in time');
    expect(note.body).toBe('No answer within 3 s');
  });
  it('uses the http title for HTTP failures', () => {
    const { kind, detail } = errorDetail(new HttpError(500), 'http://device');
    const note = errorNoteByKind(kind, detail);
    expect(note.title).toBe('Device answered with an error');
    expect(note.body).toBe('Device answered HTTP 500');
  });
  it('uses the unreachable title for unreachable failures', () => {
    const { kind, detail } = errorDetail(new Error('Failed to fetch'), 'http://device');
    const note = errorNoteByKind(kind, detail);
    expect(note.title).toBe('Cannot reach the device');
    expect(note.body).toBe('Cannot reach http://device. Check that this dashboard is on the same network as the device.');
  });
});

describe('parseHistoryRows', () => {
  const now = 1_700_000_000_000;
  it('anchors firmware uptime rows to now and maps wet to a level', () => {
    const rows = [
      { t: 10, raw: 100, v: 0.5, wet: false },
      { t: 11, raw: 120, v: 0.6, wet: true },
      { t: 12, raw: 130, v: 0.7, wet: true },
    ];
    expect(parseHistoryRows(rows, now)).toEqual([
      { t: now - 2000, level: 0 },
      { t: now - 1000, level: 1 },
      { t: now, level: 1 },
    ]);
  });
  it('prefers the explicit firmware level over the wet lower bound', () => {
    // wet hanya berarti level > 0; level 3/4 harus menang, bukan dipaksa ke L1.
    const rows = [
      { t: 10, raw: 100, v: 0.5, wet: true, level: 1 },
      { t: 11, raw: 120, v: 0.6, wet: true, level: 3 },
      { t: 12, raw: 130, v: 0.7, wet: true, level: 4 },
    ];
    expect(parseHistoryRows(rows, now)).toEqual([
      { t: now - 2000, level: 1 },
      { t: now - 1000, level: 3 },
      { t: now, level: 4 },
    ]);
  });
  it('falls back to wet for old firmware rows mixed with level-aware ones', () => {
    const rows = [
      { t: 10, raw: 100, v: 0.5, wet: true }, // firmware lama: tanpa level
      { t: 11, raw: 120, v: 0.6, wet: true, level: 2 }, // firmware baru
    ];
    expect(parseHistoryRows(rows, now)).toEqual([
      { t: now - 1000, level: 1 },
      { t: now, level: 2 },
    ]);
  });
  it('drops rows from a previous boot when the uptime ring wrapped', () => {
    const rows = [
      { t: 900, wet: true },
      { t: 1, wet: false },
      { t: 2, wet: true },
    ];
    expect(parseHistoryRows(rows, now)).toEqual([
      { t: now - 1000, level: 0 },
      { t: now, level: 1 },
    ]);
  });
  it('prefers the proposed epoch-seconds rows when they carry a level', () => {
    const rows = [
      { t: 1764830400, level: 0 },
      { t: 1764832260, level: 3 },
    ];
    expect(parseHistoryRows(rows, now)).toEqual([
      { t: 1764830400 * 1000, level: 0 },
      { t: 1764832260 * 1000, level: 3 },
    ]);
  });
  it('ignores malformed rows and non-arrays', () => {
    expect(parseHistoryRows([], now)).toEqual([]);
    expect(parseHistoryRows([null, 'x', { t: 'y', wet: true }, { t: 3 }], now)).toEqual([]);
  });
  it('falls back to wet when a firmware level is present but invalid', () => {
    // isLevel() rejects out-of-range and non-number levels, so the row must
    // degrade to the wet lower bound instead of leaking an invalid level.
    const rows = [
      { t: 10, raw: 100, v: 0.5, wet: false, level: 9 },
      { t: 11, raw: 120, v: 0.6, wet: true, level: -1 },
      { t: 12, raw: 130, v: 0.7, wet: true, level: '2' },
    ];
    expect(parseHistoryRows(rows, now)).toEqual([
      { t: now - 2000, level: 0 },
      { t: now - 1000, level: 1 },
      { t: now, level: 1 },
    ]);
  });
  it('drops rows whose wet flag is not a boolean', () => {
    // "yes"/1 are truthy, but the firmware contract says boolean; a truthy
    // coercion here would invent a level from a malformed row.
    const rows = [{ t: 10, wet: 'yes' }, { t: 11, wet: 1 }, { t: 12, wet: false }];
    expect(parseHistoryRows(rows, now)).toEqual([{ t: now, level: 0 }]);
  });
});

describe('loadHistory', () => {
  it('requests /api/history and returns normalized rows within the range', async () => {
    const now = 1_700_000_000_000;
    vi.useFakeTimers();
    vi.setSystemTime(now);
    try {
      const fetchMock = vi.fn(async (url: string) => {
        expect(url).toBe('http://device/api/history');
        return {
          ok: true,
          status: 200,
          json: async () => [
            { t: 10, raw: 100, v: 0.5, wet: false },
            { t: 11, raw: 120, v: 0.6, wet: true },
          ],
        };
      });
      vi.stubGlobal('fetch', fetchMock);
      const src = createHttpSource('http://device');
      const steps = await src.loadHistory(now - 60_000);
      src.dispose();
      expect(fetchMock).toHaveBeenCalledTimes(1);
      expect(fetchMock.mock.calls[0]?.[0]).toBe('http://device/api/history');
      expect(steps).toEqual([
        { t: now - 1000, level: 0 },
        { t: now, level: 1 },
      ]);
    } finally {
      vi.unstubAllGlobals();
      vi.useRealTimers();
    }
  });
  it('surfaces a non-OK response as a device error instead of a silent empty list', async () => {
    vi.stubGlobal('fetch', vi.fn(async () => ({ ok: false, status: 500, json: async () => ({}) })));
    try {
      const src = createHttpSource('http://device');
      const devices: DeviceInfo[] = [];
      src.subscribeDevice((d) => devices.push(d));
      const steps = await src.loadHistory(Date.now() - 1000);
      src.dispose();
      expect(steps).toEqual([]);
      expect(devices[devices.length - 1]).toMatchObject({
        connection: 'error',
        errorKind: 'http',
        detail: 'Device answered HTTP 500',
      });
    } finally {
      vi.unstubAllGlobals();
    }
  });
});

describe('parseStatus contract', () => {
  const canonical = {
    device_id: 'FLOODALERT-01',
    online: true,
    water_level: 2,
    status: 'SIAGA',
    sensors: { level_1: true, level_2: true, level_3: false, level_4: false },
    timestamp: '2026-12-04T08:40:19Z',
    wifi: { mode: 'sta', ssid: 'LAB-FISIKA', rssi: -63 },
    uptime_s: 273600,
    firmware: '0.3.0',
    ip: '192.168.1.42',
  };
  it('rejects a status payload without the sensors block', () => {
    expect(() => parseStatus({ ...canonical, sensors: undefined }, Date.now(), null)).toThrow(ContractError);
    expect(() => parseStatus({ ...canonical, sensors: undefined }, Date.now(), null)).toThrow(/missing "sensors"/);
  });
  it('accepts the canonical 4-level payload', () => {
    const parsed = parseStatus(canonical, Date.now(), null);
    expect(parsed.snapshot.level).toBe(2);
    expect(parsed.snapshot.sensors.map((s) => s.active)).toEqual([true, true, false, false]);
    expect(parsed.device.deviceId).toBe('FLOODALERT-01');
    expect(parsed.device.wifi).toEqual({ mode: 'sta', ssid: 'LAB-FISIKA', rssi: -63 });
    expect(parsed.warning).toBeUndefined();
  });
  it('rejects type-confused level and electrode fields instead of coercing', () => {
    expect(() => parseStatus({ ...canonical, water_level: '3' }, Date.now(), null)).toThrow(/water_level/);
    expect(() => parseStatus({ ...canonical, sensors: { ...canonical.sensors, level_1: 'true' } }, Date.now(), null)).toThrow(
      /must be true or false/,
    );
    expect(() => parseStatus({ ...canonical, sensors: { ...canonical.sensors, level_2: 1 } }, Date.now(), null)).toThrow(
      ContractError,
    );
  });
  it('degrades when wifi, ip and device_id are absent rather than empty', () => {
    const bare = { ...canonical, device_id: undefined, ip: undefined, wifi: undefined };
    const parsed = parseStatus(bare, Date.now(), null);
    expect(parsed.device.deviceId).toBe('FLOODALERT');
    expect(parsed.device.ip).toBeNull();
    expect(parsed.device.wifi).toEqual({ mode: 'unknown', ssid: null, rssi: null });
    expect(parsed.snapshot.level).toBe(2);
  });
  it('treats a malformed wifi value as unknown metadata without hiding the level', () => {
    // wifi is optional metadata: a wrong type must not reject a valid reading.
    const parsed = parseStatus({ ...canonical, wifi: 'sta' }, Date.now(), null);
    expect(parsed.device.wifi).toEqual({ mode: 'unknown', ssid: null, rssi: null });
    expect(parsed.snapshot.level).toBe(2);
  });
  it('accepts a public payload without network identifiers', () => {
    // Firmware publishes /api/status without device_id/ssid/rssi/ip to
    // unauthenticated readers; the dashboard must degrade, not reject.
    const redacted = {
      ...canonical,
      device_id: undefined,
      ip: undefined,
      wifi: { mode: 'sta' },
    };
    const parsed = parseStatus(redacted, Date.now(), null);
    expect(parsed.device.deviceId).toBe('FLOODALERT');
    expect(parsed.device.wifi).toEqual({ mode: 'sta', ssid: null, rssi: null });
    expect(parsed.device.ip).toBeNull();
    expect(parsed.snapshot.level).toBe(2);
  });
});
