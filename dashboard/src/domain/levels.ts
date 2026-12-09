import type { ChannelId, Level, SensorChannel, Severity } from './types';

interface LevelDef {
  level: Level;
  key: 'normal' | 'waspada' | 'siaga' | 'siaga-tinggi' | 'bahaya';
  /** Official status label (Indonesian early-warning terms). */
  label: string;
  /** Plain-language meaning shown next to the label. */
  meaning: string;
  /** What a person should do at this level. */
  action: string;
  severity: Severity;
  /** CSS custom property holding the level colour. */
  tone: string;
}

export const LEVELS: readonly LevelDef[] = [
  { level: 0, key: 'normal', label: 'NORMAL', meaning: 'No electrode is wet', action: 'No action needed.', severity: 'info', tone: 'var(--lv-0)' },
  { level: 1, key: 'waspada', label: 'WASPADA', meaning: 'Water reached electrode 1', action: 'Watch the water and check again soon.', severity: 'warning', tone: 'var(--lv-1)' },
  { level: 2, key: 'siaga', label: 'SIAGA', meaning: 'Water reached electrode 2', action: 'Prepare to move valuables and equipment.', severity: 'elevated', tone: 'var(--lv-2)' },
  { level: 3, key: 'siaga-tinggi', label: 'SIAGA TINGGI', meaning: 'Water reached electrode 3', action: 'Get ready to evacuate. Follow local instructions.', severity: 'high', tone: 'var(--lv-3)' },
  { level: 4, key: 'bahaya', label: 'BAHAYA', meaning: 'Water reached the top electrode', action: 'Evacuate now. Move to higher ground.', severity: 'critical', tone: 'var(--lv-4)' },
] as const;

export function levelDef(level: Level): LevelDef {
  return LEVELS[level] as LevelDef;
}

/**
 * GPIO mapping per firmware pin profile (firmware/FLOODALERT/pin_profile.h).
 * Electrode 1 is the lowest trace. VERIFIKASI: wiring order unconfirmed. See
 * docs/calibration.md §7. A repo contract test in tests/repo/firmware.test.js
 * enforces that both maps match the firmware profiles.
 */
export const CHANNEL_GPIO_DEFAULT: Record<ChannelId, number> = { 1: 32, 2: 33, 3: 34, 4: 35 };
export const CHANNEL_GPIO_MINIKIT: Record<ChannelId, number> = { 1: 25, 2: 18, 3: 27, 4: 32 };
/** Peta yang dipakai dashboard; ganti ke varian MiniKit bila firmware memakainya. */
export const CHANNEL_GPIO = CHANNEL_GPIO_DEFAULT;

interface LevelReading {
  level: Level;
  /** Water fills from the bottom, so active channels must be contiguous from 1. */
  consistent: boolean;
  /** Channels that should be wet (a higher channel is wet) but read dry. */
  suspect: ChannelId[];
}

/**
 * Derive the level from four electrode states.
 * Safety rule: the highest wet electrode decides the level, even when a lower
 * one reads dry. A dry lower electrode under a wet upper one is reported as a
 * suspected fault instead of lowering the level.
 */
export function deriveLevel(active: readonly boolean[]): LevelReading {
  let highest = 0;
  for (let i = 0; i < 4; i++) if (active[i]) highest = i + 1;
  const suspect: ChannelId[] = [];
  for (let i = 0; i < highest - 1; i++) if (!active[i]) suspect.push((i + 1) as ChannelId);
  return { level: highest as Level, consistent: suspect.length === 0, suspect };
}

/** Sensors for a level with a clean, contiguous pattern. */
export function channelsForLevel(level: Level): boolean[] {
  return [1, 2, 3, 4].map((n) => n <= level);
}

export function isLevel(v: unknown): v is Level {
  return v === 0 || v === 1 || v === 2 || v === 3 || v === 4;
}

export function severityRank(s: Severity): number {
  return ['info', 'warning', 'elevated', 'high', 'critical'].indexOf(s);
}

export function makeChannels(active: readonly boolean[], prev: SensorChannel[] | null, now: number): SensorChannel[] {
  const reading = deriveLevel(active);
  return ([1, 2, 3, 4] as ChannelId[]).map((id) => {
    const isActive = Boolean(active[id - 1]);
    const before = prev?.find((c) => c.id === id);
    const changed = !before || before.active !== isActive;
    return {
      id,
      gpio: CHANNEL_GPIO[id],
      active: isActive,
      signal: reading.suspect.includes(id) ? 'fault' : 'ok',
      changedAt: changed ? now : before.changedAt,
    };
  });
}
