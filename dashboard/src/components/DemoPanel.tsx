import { FlaskConical } from 'lucide-react';
import { SCENARIOS } from '../data/mock/simulator';
import { actions, useApp } from '../state/store';

export function DemoPanel({ onPicked }: { onPicked?: () => void }) {
  const scenario = useApp((s) => s.scenario);
  const mode = useApp((s) => s.mode);

  if (mode !== 'demo') {
    return (
      <div className="space-y-3 text-sm text-ink-2">
        <p>Demo scenarios are off while the dashboard reads a real device.</p>
        <button type="button" className="font-medium text-accent underline underline-offset-4" onClick={() => { actions.setMode('demo'); onPicked?.(); }}>
          Switch back to demo data
        </button>
      </div>
    );
  }

  return (
    <fieldset className="min-w-0">
      <legend className="sr-only">Demo scenario</legend>
      <div className="grid grid-cols-2 gap-1.5">
        {SCENARIOS.map((s) => {
          const on = s.id === scenario;
          return (
            <label
              key={s.id}
              className={`flex cursor-pointer flex-col rounded-lg border px-2.5 py-2 text-left transition-colors has-[:focus-visible]:outline-2 has-[:focus-visible]:outline-offset-2 has-[:focus-visible]:outline-[var(--focus)] ${
                on ? 'border-accent bg-accent-soft' : 'border-line bg-surface-2 hover:border-line-strong'
              } ${s.id === 'sensor-fault' ? 'col-span-2' : ''}`}
            >
              <input
                type="radio"
                name="scenario"
                value={s.id}
                checked={on}
                onChange={() => {
                  actions.setScenario(s.id);
                  onPicked?.();
                }}
                className="sr-only"
              />
              <span className={`text-[13px] font-semibold ${on ? 'text-accent' : 'text-ink'}`}>{s.label}</span>
              <span className="text-[11px] leading-snug text-muted">{s.hint}</span>
            </label>
          );
        })}
      </div>
      <p className="mt-3 flex gap-1.5 text-[11px] leading-snug text-muted">
        <FlaskConical size={12} className="mt-px shrink-0" aria-hidden />
        Water moves one electrode about every 1.2 s, so you can watch alerts fire. Nothing here talks to the ESP32.
      </p>
    </fieldset>
  );
}
