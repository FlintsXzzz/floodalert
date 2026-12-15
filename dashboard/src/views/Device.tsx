import { Cpu, FlaskConical, Monitor, Radio, Server } from 'lucide-react';
import { useState } from 'react';
import { Button, Card, ConnectionPill, ErrorNote, KV, OriginBadge, SignalBars, errorNoteByKind } from '../components/ui';
import { LINK } from '../data/source';
import { useNow } from '../hooks/useNow';
import { clock, duration, rssiQuality, timeAgo } from '../lib/format';
import { actions, useApp } from '../state/store';

export function Device() {
  const device = useApp((s) => s.device);
  const connection = useApp((s) => s.connection);
  const mode = useApp((s) => s.mode);
  const deviceUrl = useApp((s) => s.deviceUrl);
  const now = useNow();
  const [url, setUrl] = useState(deviceUrl);
  const q = rssiQuality(device?.wifi.rssi ?? null);

  return (
    <div className="grid gap-4 lg:grid-cols-2">
      <Card
        title="Connection"
        eyebrow={device?.deviceId ?? 'FLOODALERT'}
        id="conn"
        action={device && <OriginBadge origin={device.origin} />}
      >
        <div className="mb-4 flex flex-wrap items-center gap-3">
          <ConnectionPill state={connection} />
          <span className="text-sm text-muted">Last contact {timeAgo(device?.lastContact ?? null, now)}</span>
        </div>
        {connection === 'error' && device?.detail && (
          <ErrorNote {...errorNoteByKind(device.errorKind, device.detail)} />
        )}
        {connection !== 'error' && device?.detail && <ErrorNote title="Check the reading" body={device.detail} />}
        <dl className="mt-2">
          <KV k="Wi-Fi mode" v={device?.wifi.mode === 'sta' ? 'Station (joined a network)' : device?.wifi.mode === 'ap' ? 'Access point (setup)' : 'Unknown'} />
          <KV k="Network" v={device?.wifi.ssid ?? '—'} mono />
          <KV
            k="Signal"
            v={
              <span className="inline-flex items-center gap-2">
                <SignalBars bars={q.bars} label={q.word} />
                {device?.wifi.rssi != null ? `${device.wifi.rssi} dBm · ${q.word}` : '—'}
              </span>
            }
          />
          <KV k="IP address" v={device?.ip ?? '—'} mono />
          <KV k="Uptime" v={duration(device?.uptimeS ?? null)} />
          <KV k="Firmware" v={device?.firmware ?? '—'} mono />
        </dl>
        <p className="mt-3 text-xs text-muted">
          The dashboard expects an update every {LINK.intervalMs / 1000} s. It marks the link delayed after {LINK.staleAfterMs / 1000} s and offline after {LINK.offlineAfterMs / 1000} s.
        </p>
      </Card>

      <Card title="Data source" eyebrow="Where readings come from" id="source">
        <fieldset>
          <legend className="sr-only">Data source</legend>
          <div className="grid gap-2 sm:grid-cols-2">
            {(
              [
                { id: 'demo', icon: <FlaskConical size={16} aria-hidden />, title: 'Demo data', body: 'Built-in simulator. Use the scenario controls.' },
                { id: 'device', icon: <Radio size={16} aria-hidden />, title: 'Live device', body: 'Polls the ESP32 over the local network.' },
              ] as const
            ).map((o) => (
              <label key={o.id} className={`flex cursor-pointer gap-3 rounded-xl border p-3 has-[:focus-visible]:outline-2 has-[:focus-visible]:outline-offset-2 has-[:focus-visible]:outline-[var(--focus)] ${mode === o.id ? 'border-accent bg-accent-soft' : 'border-line bg-surface-2 hover:border-line-strong'}`}>
                <input type="radio" name="source" className="sr-only" checked={mode === o.id} onChange={() => actions.setMode(o.id)} />
                <span className={mode === o.id ? 'text-accent' : 'text-muted'}>{o.icon}</span>
                <span>
                  <span className="block text-sm font-semibold text-ink">{o.title}</span>
                  <span className="block text-xs text-muted">{o.body}</span>
                </span>
              </label>
            ))}
          </div>
        </fieldset>

        <form
          className="mt-4 space-y-2"
          onSubmit={(e) => {
            e.preventDefault();
            actions.setDeviceUrl(url.trim());
            if (mode !== 'device') actions.setMode('device');
          }}
        >
          <label htmlFor="dev-url" className="block text-sm font-medium text-ink">
            Device address
          </label>
          <div className="flex gap-2">
            <input id="dev-url" value={url} onChange={(e) => setUrl(e.target.value)} inputMode="url" spellCheck={false} className="min-w-0 flex-1 rounded-lg border border-line bg-surface-2 px-3 py-2 font-mono text-sm text-ink" placeholder="http://192.168.1.42" />
            <Button variant="primary" type="submit">
              Connect
            </Button>
          </div>
          <p className="text-xs text-muted">
            Reads <code className="font-mono">GET /api/status</code>. Live mode requires a firmware built with <code className="font-mono">FLOODALERT_MODE_4LEVEL</code>; the default single-threshold build is rejected with a contract error. See docs/API-CONTRACT.md.
          </p>
        </form>
      </Card>

      <Card title="Hardware" eyebrow="From the build photos" id="hw" className="lg:col-span-2">
        <div className="grid gap-x-8 sm:grid-cols-2">
          <dl>
            <KV k="Controller" v={<span className="inline-flex items-center gap-1.5"><Cpu size={14} className="text-muted" aria-hidden /> ESP32 dev board</span>} />
            <KV k="Level probe" v="4 electrodes + common" />
            <KV k="Inputs" v="GPIO32 · 33 · 34 · 35" mono />
            <KV k="Power" v="USB 5 V" />
          </dl>
          <dl>
            <KV k="Display" v={<span className="inline-flex items-center gap-1.5"><Monitor size={14} className="text-muted" aria-hidden /> LCD 20×4, I²C</span>} />
            <KV k="I²C pins" v="SDA 21 · SCL 22" mono />
            <KV k="Local alarm" v="4 LEDs + buzzer" />
            <KV k="Network" v={<span className="inline-flex items-center gap-1.5"><Server size={14} className="text-muted" aria-hidden /> Wi-Fi (on-chip)</span>} />
          </dl>
        </div>
        <p className="mt-3 text-xs text-muted">
          {device?.origin === 'demo' ? `Values on this page are DEMO DATA generated at ${clock(now)}. ` : ''}The board keeps its LEDs, buzzer and LCD running when the dashboard is closed or the network is down.
        </p>
      </Card>
    </div>
  );
}
