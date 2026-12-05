# Information architecture

## Screens

```
FLOODALERT
├── Overview  #overview   Is it safe now? What changed? What needs attention?
│   ├── Status hero (level, safe/not safe, action, trend, link, last update, electrodes)
│   ├── Water column (4 bands, highest wet band outlined)
│   ├── Last 6 hours (step chart)          → History
│   ├── Needs attention (top 3 open alerts) → Alert center
│   ├── Device display (LCD 20×4 preview)
│   └── Level guide (meaning + action per level)
├── Sensors   #sensors    Is each electrode reading correctly?
│   ├── Electrode 4 → 1 cards: GPIO, wet/dry, signal (OK / stale / suspected fault), last change, wire colour
│   └── How the probe reads (hardware notes)
├── Alerts    #alerts     What happened and who has seen it?
│   ├── Active: unacknowledged warning+ alerts, most severe first · Acknowledge / Acknowledge all
│   └── History: every event, filter by level / sensor / connection, with delivery state
├── Device    #device     Is the device reachable and healthy?
│   ├── Connection: state, last contact, Wi-Fi mode, SSID, RSSI, IP, uptime, firmware
│   ├── Data source: Demo data ↔ Live device, device address
│   └── Hardware summary (from the build photos)
└── History   #history    How has the water behaved?
    ├── Range 1 h / 6 h / 24 h
    ├── Step chart with change markers
    ├── Summary: peak, number of changes, time with water on the probe
    └── Level change table
Global: critical banner (sticky) · DEMO/LIVE badge · connection pill · theme toggle · demo scenarios
```

## Navigation

- On desktop, a sidebar holds the five destinations plus the demo panel. On mobile, a bottom tab bar holds the same five, and demo scenarios open in a modal from the header.
- The Alerts tab shows a badge with the count of open alerts.
- Routes are plain hashes, so links work without a server and the back button behaves normally.

## States per screen

| State | Trigger | What the user sees |
| --- | --- | --- |
| Loading | No reading yet | Skeletons and `aria-busy`; screen readers hear "Waiting for the first reading" |
| Error | Live mode, device unreachable or wrong response | The reason ("Cannot reach … same network", "No answer within 3 s", or a contract error such as "missing sensors; this firmware may still use the single-sensor API"), with a link to Device settings |
| Stale | No update for > 5 s | Amber "Delayed" pill, dimmed water fill, "Showing the last reading from hh:mm:ss" |
| Offline | No update for > 9 s | Red "Offline" pill, an offline banner, a high-severity "Device stopped responding" alert, notifications queued |
| Sensor fault | Lower electrode dry under a wet one | "Readings disagree" note, FAULT? on the electrode, an elevated alert naming the electrode |
| Empty | No alerts or history | Icon, a sentence explaining what will appear, and next steps |

## Data flow

```
DemoSource ─┐                         ┌─ snapshot / device / connection
            ├─ FloodSource ─ store ───┼─ steps (history + live changes)
HttpSource ─┘        │                └─ alerts ← alertEngine(prev, next)
                 watchdog (1 s): online → stale (5 s) → offline (9 s)
```

The store is the only thing views read from. Views never import a source directly.

## Alert rules

| Event | Severity | Delivery (demo) | Delivery (device) |
| --- | --- | --- | --- |
| Level rises to n | The level's severity (L4 = critical) | pending → delivered, or queued while offline | Dashboard only |
| Level falls | info | same | Dashboard only |
| Electrodes disagree | elevated | same | Dashboard only |
| Link lost | high | delivered | Dashboard only |
| Link restored | info | delivered | Dashboard only |

"Delivered" in demo mode is simulated. The firmware has no notification channel today, so device alerts are labelled "Dashboard only" and the UI does not suggest they reached anyone.
