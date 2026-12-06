import type { Level, LevelStep } from '../../domain/types';

const MIN = 60_000;

/**
 * Deterministic 24 h of DEMO level history: two rain events and a quiet
 * night. Offsets are minutes before `now`. Ends at `current`.
 */
export function seedHistory(now: number, current: Level): LevelStep[] {
  const plan: [number, Level][] = [
    [24 * 60, 0],
    [19 * 60 + 10, 1],
    [18 * 60 + 35, 2],
    [18 * 60 + 5, 1],
    [17 * 60 + 20, 0],
    [6 * 60 + 40, 1],
    [6 * 60 + 15, 2],
    [5 * 60 + 55, 3],
    [5 * 60 + 41, 2],
    [5 * 60 + 5, 1],
    [4 * 60 + 10, 0],
    [52, 1],
    [38, 0],
  ];
  const steps = plan.map(([ago, level]) => ({ t: now - ago * MIN, level }));
  if (current !== 0) steps.push({ t: now - 14 * MIN, level: current });
  return steps;
}
