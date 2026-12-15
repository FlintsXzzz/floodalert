# FLOODALERT Dashboard

An interactive monitoring dashboard for the FLOODALERT ESP32 flood sensor. It has an overview, per-electrode sensor monitoring, an alert center, device and connectivity details, and a step-chart history. It also has a built-in **DEMO MODE** that is always labelled, so simulated data is never mistaken for device data.

> The prototype runs on simulated data by default. The current firmware does **not** serve the API this dashboard expects. See [docs/API-CONTRACT.md](docs/API-CONTRACT.md).

## Quick start

```bash
npm install
npm run dev          # http://localhost:5173
npm test             # unit tests (level logic, API parser, alert rules)
npm run typecheck
npm run build        # static site in dist/
npm run build:single # one self-contained HTML file in dist-single/
```

Requirements: Node 20 or newer. Fonts load from Google Fonts, and the app falls back to system fonts when offline.

## Using it

- **Demo scenarios.** Use the sidebar on desktop, or the flask button in the header on mobile. The scenarios are Normal, Level 1 to Level 4, Disconnected and Sensor fault. Water moves one electrode every ~1.2 s, so you can watch alerts fire in sequence.
- **Live device.** Go to Device → Data source → Live device and enter the board's address (for example `http://192.168.1.42`). The dashboard polls `GET /api/status` every 2 s. It marks the link *Delayed* after 5 s and *Offline* after 9 s.
- **Theme.** Dark by default. The sun/moon button switches themes, and the light theme follows the OS setting until you choose one.
- **Routes.** `#overview`, `#sensors`, `#alerts`, `#device`, `#history`.

## Project structure

```
src/
  domain/          types.ts (shared model) · levels.ts (level rules, GPIO map, fault detection)
  data/
    source.ts      FloodSource interface: the provider abstraction + link timing
    mock/          simulator.ts (demo device, scenarios) · seed.ts (24 h of history)
    http/          httpSource.ts (ESP32 polling adapter) · parseStatus.ts (contract validation)
  state/           store.ts (app state, source wiring, watchdog) · alertEngine.ts (pure alert rules)
  hooks/           useNow.ts (shared clock, hash router)
  lib/format.ts    time and signal formatting
  components/      ui.tsx · LevelGauge · StepChart · LcdMirror · DemoPanel
  views/           Overview · Sensors · Alerts · Device · History
  App.tsx          shell: sidebar / bottom nav, critical banner, demo dialog
tests/             vitest unit tests
docs/              design and integration documents
```

## Documents

| Document | Contents |
| --- | --- |
| [REFERENCE-ANALYSIS.md](docs/REFERENCE-ANALYSIS.md) | What the build photos show and the constraints taken from them |
| [DESIGN-SYSTEM.md](docs/DESIGN-SYSTEM.md) | Design direction, tokens, type, severity colours, components, responsive rules |
| [INFORMATION-ARCHITECTURE.md](docs/INFORMATION-ARCHITECTURE.md) | Screens, navigation, states and data flow |
| [API-CONTRACT.md](docs/API-CONTRACT.md) | Proposed ESP32 endpoints and the firmware changes they need |
| [COMPATIBILITY.md](../../docs/COMPATIBILITY.md) | What each firmware build actually serves, endpoint map, and the "4-level build required" deploy rule |
| [QUALITY-AUDIT.md](docs/QUALITY-AUDIT.md) | What was verified, known limits and follow-ups |

## Swapping the data source

Every screen reads from `state/store.ts`. The store takes data from any `FloodSource` (`data/source.ts`):

```ts
interface FloodSource {
  origin: 'demo' | 'device';
  subscribeStatus(cb): unsubscribe;   // sensor data provider
  subscribeDevice(cb): unsubscribe;   // device status provider
  loadHistory(sinceMs): Promise<LevelStep[]>; // historical provider
  dispose(): void;
}
```

Alerts are derived in the store by `alertEngine.ts`, so they behave the same way for demo and device data. To add a WebSocket or MQTT transport, implement `FloodSource` and pass it to `connect()`.
