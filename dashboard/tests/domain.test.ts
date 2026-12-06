import { describe, expect, it } from 'vitest';
import { channelsForLevel, deriveLevel, isLevel, levelDef, makeChannels, severityRank } from '../src/domain/levels';
import { ContractError, parseStatus } from '../src/data/http/parseStatus';
import { alertsForChange, needsAttention, type Observation } from '../src/state/alertEngine';
import { clock, dateTime, duration, iso, rssiQuality, span, timeAgo } from '../src/lib/format';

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
  it('validates level bounds, severity order and level definitions', () => {
    expect(isLevel(0)).toBe(true);
    expect(isLevel(4)).toBe(true);
    expect(isLevel(5)).toBe(false);
    expect(isLevel(-1)).toBe(false);
    expect(isLevel('2')).toBe(false);
    expect(isLevel(null)).toBe(false);
    expect(severityRank('critical')).toBeGreaterThan(severityRank('info'));
    expect(severityRank('warning')).toBeLessThan(severityRank('high'));
    expect(levelDef(4).key).toBe('bahaya');
    expect(levelDef(0).label).toBe('NORMAL');
    expect(levelDef(0)).toMatchObject({ key: 'normal', severity: 'info' });
    expect(levelDef(1)).toMatchObject({ key: 'waspada', label: 'WASPADA', severity: 'warning' });
    expect(levelDef(2)).toMatchObject({ key: 'siaga', label: 'SIAGA', severity: 'elevated' });
    expect(levelDef(3)).toMatchObject({ key: 'siaga-tinggi', label: 'SIAGA TINGGI', severity: 'high' });
    expect(levelDef(4)).toMatchObject({ label: 'BAHAYA', severity: 'critical' });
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
  it('accepts a device timestamp close to receipt time', () => {
    const received = 1_000_000;
    const ts = new Date(received + 1000).toISOString();
    expect(parseStatus({ ...ok, timestamp: ts }, received, null).snapshot.timestamp).toBe(received + 1000);
  });
  it('rejects non-objects, missing sensors, non-boolean electrodes and bad levels', () => {
    expect(() => parseStatus(null, 0, null)).toThrow(/not a JSON object/);
    expect(() => parseStatus({ water_level: 0 }, 0, null)).toThrow(/missing "sensors"/);
    expect(() => parseStatus({ ...ok, sensors: { ...ok.sensors, level_2: 'yes' } }, 0, null)).toThrow(/must be true or false/);
    expect(() => parseStatus({ ...ok, water_level: 5 }, 0, null)).toThrow(/water_level/);
    expect(() => parseStatus({ ...ok, water_level: 1.5 }, 0, null)).toThrow(ContractError);
  });
  it('never shows a lower level than the device reports (higher report wins)', () => {
    const r = parseStatus({ ...ok, water_level: 4 }, 0, null);
    expect(r.snapshot.level).toBe(4);
    expect(r.warning).toMatch(/reported level 4/);
    expect(r.snapshot.consistent).toBe(false);
  });
  it('falls back for bogus wifi mode, overlong device id and non-finite numbers', () => {
    const r = parseStatus({
      ...ok,
      device_id: 'x'.repeat(65),
      uptime_s: Number.NaN,
      wifi: { mode: 'bogus', ssid: 'LAB', rssi: -60 },
    }, 0, null);
    expect(r.device.deviceId).toBe('FLOODALERT');
    expect(r.device.wifi).toEqual({ mode: 'unknown', ssid: 'LAB', rssi: -60 });
    expect(r.device.uptimeS).toBeNull();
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
  it('reports level falls, to NORMAL and to an intermediate level', () => {
    const toZero = alertsForChange(obs(2), obs(0), 1, 'demo');
    expect(toZero.map((a) => a.kind)).toEqual(['level-fall']);
    expect(toZero[0]?.title).toBe('Back to NORMAL');
    const toMid = alertsForChange(obs(3), obs(2), 1, 'demo');
    expect(toMid[0]?.title).toBe('Water dropped to SIAGA');
    expect(toMid[0]?.severity).toBe('info');
  });
  it('falls back to a generic electrode wording when no channel is fault-flagged', () => {
    const bad = { ...obs(1), consistent: false };
    const out = alertsForChange(obs(1), bad, 1, 'demo');
    expect(out.map((a) => a.kind)).toEqual(['sensor-fault']);
    expect(out[0]?.detail).toMatch(/^An electrode/);
  });
  it('treats stale as up for loss, and error-to-online as restored', () => {
    const lost = alertsForChange(obs(1, 'stale'), obs(1, 'offline'), 1, 'demo');
    expect(lost.map((a) => a.kind)).toEqual(['connection-lost']);
    const restored = alertsForChange(obs(1, 'error'), obs(1, 'online'), 1, 'demo');
    expect(restored.map((a) => a.kind)).toEqual(['connection-restored']);
    expect(restored[0]?.delivery).toBe('delivered');
  });
  it('needsAttention only for unacknowledged alerts above info', () => {
    const [critical] = alertsForChange(obs(3), obs(4), 1, 'demo');
    const [info] = alertsForChange(obs(2), obs(0), 1, 'demo');
    expect(critical && needsAttention(critical)).toBe(true);
    expect(info && needsAttention(info)).toBe(false);
    expect(critical && needsAttention({ ...critical, acknowledgedAt: 2 })).toBe(false);
  });
});

describe('format helpers', () => {
  const now = 1_700_000_000_000;
  it('timeAgo covers never, future clamp, and each unit boundary', () => {
    expect(timeAgo(null, now)).toBe('never');
    expect(timeAgo(now + 60_000, now)).toBe('just now');
    expect(timeAgo(now - 2000, now)).toBe('just now');
    expect(timeAgo(now - 3000, now)).toBe('3 s ago');
    expect(timeAgo(now - 59_000, now)).toBe('59 s ago');
    expect(timeAgo(now - 60_000, now)).toBe('1 min ago');
    expect(timeAgo(now - 59 * 60_000, now)).toBe('59 min ago');
    expect(timeAgo(now - 60 * 60_000, now)).toBe('1 h 0 min ago');
    expect(timeAgo(now - 23 * 3_600_000, now)).toBe('23 h 0 min ago');
    expect(timeAgo(now - 24 * 3_600_000, now)).toBe('1 d ago');
  });
  it('duration and span cover null, sub-minute, hours and days', () => {
    expect(duration(null)).toBe('—');
    expect(duration(0)).toBe('0 min');
    expect(duration(3600)).toBe('1 h 0 min');
    expect(duration(90_000)).toBe('1 d 1 h');
    expect(span(20_000)).toBe('under a minute');
    expect(span(60_000)).toBe('1 min');
    expect(span(61 * 60_000)).toBe('1 h 1 min');
    expect(span(120 * 60_000)).toBe('2 h');
  });
  it('clock, dateTime and iso are local-time consistent', () => {
    const t = new Date(2026, 0, 2, 3, 4, 5).getTime();
    expect(clock(t)).toBe('03:04:05');
    expect(clock(t, false)).toBe('03:04');
    expect(iso(t)).toBe(new Date(t).toISOString());
    const todayNoon = new Date(); todayNoon.setHours(12, 0, 0, 0);
    expect(dateTime(todayNoon.getTime())).toBe(`Today ${clock(todayNoon.getTime(), false)}`);
    const y = new Date(todayNoon); y.setDate(y.getDate() - 1);
    expect(dateTime(y.getTime())).toBe(`Yesterday ${clock(y.getTime(), false)}`);
    const old = new Date(todayNoon); old.setDate(old.getDate() - 10);
    const rendered = dateTime(old.getTime());
    expect(rendered).not.toMatch(/^(Today|Yesterday)/);
    expect(rendered.endsWith(clock(old.getTime(), false))).toBe(true);
  });
  it('rssiQuality covers null and every threshold boundary', () => {
    expect(rssiQuality(null)).toEqual({ bars: 0, word: 'No signal' });
    expect(rssiQuality(-55)).toEqual({ bars: 4, word: 'Excellent' });
    expect(rssiQuality(-56).bars).toBe(3);
    expect(rssiQuality(-65).bars).toBe(3);
    expect(rssiQuality(-66).bars).toBe(2);
    expect(rssiQuality(-75).bars).toBe(2);
    expect(rssiQuality(-76)).toEqual({ bars: 1, word: 'Weak' });
  });
});
