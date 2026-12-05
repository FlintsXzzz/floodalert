import { describe, expect, it } from 'vitest';
import { channelsForLevel, deriveLevel, makeChannels } from '../src/domain/levels';
import { ContractError, parseStatus } from '../src/data/http/parseStatus';
import { alertsForChange, type Observation } from '../src/state/alertEngine';

describe('deriveLevel', () => {
  it('maps contiguous electrodes to levels 0–4', () => {
    for (let lv = 0; lv <= 4; lv++) {
      expect(deriveLevel(channelsForLevel(lv as 0))).toEqual({ level: lv, consistent: true, suspect: [] });
    }
  });
  it('uses the highest wet electrode and flags dry ones below it', () => {
    expect(deriveLevel([true, false, true, false])).toEqual({ level: 3, consistent: false, suspect: [2] });
    expect(deriveLevel([false, false, false, true])).toEqual({ level: 4, consistent: false, suspect: [1, 2, 3] });
  });
  it('marks suspect channels as fault and keeps changedAt when unchanged', () => {
    const a = makeChannels([true, false, false, false], null, 100);
    const b = makeChannels([true, false, true, false], a, 200);
    expect(b[0]?.changedAt).toBe(100);
    expect(b[2]?.changedAt).toBe(200);
    expect(b[1]?.signal).toBe('fault');
  });
});

describe('parseStatus', () => {
  const ok = { device_id: 'FA-1', online: true, water_level: 2, status: 'SIAGA', sensors: { level_1: true, level_2: true, level_3: false, level_4: false } };
  it('accepts the documented contract', () => {
    const r = parseStatus(ok, 1000, null);
    expect(r.snapshot.level).toBe(2);
    expect(r.snapshot.consistent).toBe(true);
    expect(r.snapshot.origin).toBe('device');
    expect(r.device.deviceId).toBe('FA-1');
    expect(r.warning).toBeUndefined();
  });
  it('rejects the old single-sensor shape with a readable reason', () => {
    expect(() => parseStatus({ status: 'AMAN', adc: 120 }, 0, null)).toThrow(ContractError);
  });
  it('never shows a lower level than either source reports', () => {
    const r = parseStatus({ ...ok, water_level: 1 }, 0, null);
    expect(r.snapshot.level).toBe(2);
    expect(r.snapshot.consistent).toBe(false);
    expect(r.warning).toMatch(/reported level 1/);
  });
  it('ignores timestamps far from receipt time', () => {
    const r = parseStatus({ ...ok, timestamp: '1970-01-01T00:00:10Z' }, 5_000_000, null);
    expect(r.snapshot.timestamp).toBe(5_000_000);
  });
});

describe('alertsForChange', () => {
  const obs = (level: 0 | 1 | 2 | 3 | 4, connection: Observation['connection'] = 'online', consistent = true): Observation => ({
    level,
    consistent,
    sensors: makeChannels(channelsForLevel(level), null, 0),
    connection,
  });
  it('emits nothing for the first observation', () => {
    expect(alertsForChange(null, obs(4), 0, 'demo')).toEqual([]);
  });
  it('raises a critical alert on reaching level 4', () => {
    const [a] = alertsForChange(obs(3), obs(4), 1, 'demo');
    expect(a?.kind).toBe('level-rise');
    expect(a?.severity).toBe('critical');
    expect(a?.delivery).toBe('pending');
  });
  it('marks device alerts as dashboard-only', () => {
    const [a] = alertsForChange(obs(0), obs(1), 1, 'device');
    expect(a?.delivery).toBe('not-configured');
  });
  it('reports connection loss and recovery', () => {
    expect(alertsForChange(obs(1), obs(1, 'offline'), 1, 'demo')[0]?.kind).toBe('connection-lost');
    expect(alertsForChange(obs(1, 'offline'), obs(1), 2, 'demo')[0]?.kind).toBe('connection-restored');
  });
  it('reports a sensor fault once when readings start to disagree', () => {
    const bad = { ...obs(3), consistent: false, sensors: makeChannels([true, false, true, false], null, 0) };
    const out = alertsForChange(obs(3), bad, 1, 'demo');
    expect(out.map((a) => a.kind)).toEqual(['sensor-fault']);
    expect(out[0]?.detail).toMatch(/Electrode 2/);
    expect(alertsForChange(bad, bad, 2, 'demo')).toEqual([]);
  });
});
