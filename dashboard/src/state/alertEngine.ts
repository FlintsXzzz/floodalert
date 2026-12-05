import { levelDef } from '../domain/levels';
import type { AlertEvent, ConnectionState, DataOrigin, Delivery, Level, SensorChannel } from '../domain/types';

export interface Observation {
  level: Level;
  consistent: boolean;
  sensors: SensorChannel[];
  connection: ConnectionState;
}

let seq = 0;
export const nextId = (at: number) => `a${at.toString(36)}-${(seq++).toString(36)}`;

function make(
  partial: Omit<AlertEvent, 'id' | 'acknowledgedAt' | 'delivery' | 'origin'>,
  origin: DataOrigin,
  delivery: Delivery,
): AlertEvent {
  return { ...partial, id: nextId(partial.at), acknowledgedAt: null, delivery, origin };
}

/**
 * Pure rule set: compares two observations and returns the alert events the
 * change produces. Both demo and device data flow through here.
 */
export function alertsForChange(prev: Observation | null, next: Observation, at: number, origin: DataOrigin): AlertEvent[] {
  const delivery: Delivery = origin === 'demo' ? 'pending' : 'not-configured';
  const out: AlertEvent[] = [];
  if (!prev) return out;

  if (next.level > prev.level) {
    const d = levelDef(next.level);
    out.push(make({ kind: 'level-rise', severity: d.severity, level: next.level, at, title: `Water rose to ${d.label}`, detail: `Level ${next.level} of 4. ${d.action}` }, origin, delivery));
  } else if (next.level < prev.level) {
    const d = levelDef(next.level);
    out.push(
      make(
        {
          kind: 'level-fall',
          severity: 'info',
          level: next.level,
          at,
          title: next.level === 0 ? 'Back to NORMAL' : `Water dropped to ${d.label}`,
          detail: next.level === 0 ? 'All electrodes read dry again.' : `Level ${next.level} of 4. ${d.action}`,
        },
        origin,
        delivery,
      ),
    );
  }

  if (prev.consistent && !next.consistent) {
    const suspect = next.sensors.filter((s) => s.signal === 'fault').map((s) => s.id);
    const which = suspect.length ? `Electrode ${suspect.join(' and ')}` : 'An electrode';
    out.push(
      make(
        {
          kind: 'sensor-fault',
          severity: 'elevated',
          level: null,
          at,
          title: 'Electrode readings disagree',
          detail: `${which} reads dry while a higher electrode is wet. The level shown uses the highest wet electrode. Check the probe for corrosion, residue or a broken wire.`,
        },
        origin,
        delivery,
      ),
    );
  }

  const wasUp = prev.connection === 'online' || prev.connection === 'stale';
  const isUp = next.connection === 'online' || next.connection === 'stale';
  if (wasUp && (next.connection === 'offline' || next.connection === 'error')) {
    out.push(
      make(
        {
          kind: 'connection-lost',
          severity: 'high',
          level: null,
          at,
          title: 'Device stopped responding',
          detail: 'The dashboard shows the last known reading. The device itself keeps running its local LEDs, buzzer and LCD.',
        },
        origin,
        origin === 'demo' ? 'delivered' : 'not-configured',
      ),
    );
  } else if (!wasUp && isUp && (prev.connection === 'offline' || prev.connection === 'error')) {
    out.push(make({ kind: 'connection-restored', severity: 'info', level: null, at, title: 'Device back online', detail: 'Readings are live again.' }, origin, origin === 'demo' ? 'delivered' : 'not-configured'));
  }
  return out;
}

/** Alerts that still need attention: unacknowledged and above "info". */
export function needsAttention(a: AlertEvent): boolean {
  return a.acknowledgedAt === null && a.severity !== 'info';
}
