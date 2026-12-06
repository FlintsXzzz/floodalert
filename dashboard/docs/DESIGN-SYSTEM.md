# Design direction and design system

## Direction

**A calm instrument panel that gets loud only when it must.** The dark navy surfaces keep a wall-mounted or night-time screen comfortable to look at. Cyan is reserved for interaction, meaning links, focus and the selected state. Severity colour appears only where it carries meaning: the status headline, the water column, level chips and the alert banner. When the level is NORMAL, the screen is almost monochrome. At BAHAYA, a red banner is pinned above every page.

Principles:

1. **Status first.** On any screen size, the first thing you see answers "is it safe?" in words, with a level number and an action.
2. **Never colour alone.** Every severity colour is paired with text (`L3 · SIAGA TINGGI`), an icon or a position.
3. **Honest data.** Demo values carry a hatched DEMO DATA badge. When data is stale, the age is shown and the visuals are dimmed. Discrete levels are never drawn as smooth curves.
4. **Physical metaphor.** The water column mirrors the actual probe: four bands, lowest at the bottom, each labelled with its GPIO.

## Tokens (`src/index.css`)

| Token | Dark | Light | Use |
| --- | --- | --- | --- |
| `--bg` | `#0a1020` | `#eef2f8` | Page |
| `--surface` / `-2` / `-3` | `#0f1729` / `#152038` / `#1b2945` | `#fff` / `#f4f7fb` / `#e9eef6` | Cards, wells, hover |
| `--line` / `--line-strong` | `#22314f` / `#31446b` | `#d7dfeb` / `#b9c6da` | Borders |
| `--text` / `--text-2` / `--muted` | `#e8eef8` / `#a9b6cc` / `#7d8ba5` | `#0d1a30` / `#3a4a66` / `#5b6b86` | Text |
| `--accent` | `#22d3ee` | `#0e7490` | Interactive, focus |
| `--lv-0` NORMAL | `#34d399` | `#047857` | Safe |
| `--lv-1` WASPADA | `#fbbf24` | `#a16207` | Warning |
| `--lv-2` SIAGA | `#fb923c` | `#c2410c` | Elevated |
| `--lv-3` SIAGA TINGGI | `#f8603e` | `#c2311a` | High |
| `--lv-4` BAHAYA | `#ef4444` | `#b91c1c` | Critical |

In light mode, the level colours are darkened so that level text reaches at least 4.5:1 contrast on white.

Theme switching: dark values sit on `:root`. Light applies under `prefers-color-scheme: light` (unless `data-theme="dark"` is set) or when `data-theme="light"` is set. The header toggle stores the choice.

## Typography

- **IBM Plex Sans** for UI text. **IBM Plex Mono** for labels, GPIO names, timestamps and the LCD. Both have tabular figures.
- Scale: status headline 48/36 px bold · card title 15 px semibold · body 14–15 px · eyebrow 11 px mono uppercase with +0.08em tracking.

## Components

| Component | Notes |
| --- | --- |
| Status hero | Level name in level colour, level n/4, safe or not safe, an action sentence, a trend/changed/link/last-update grid and an electrode strip |
| Water column (`LevelGauge`) | Four bands. The current band is outlined. The fill is dimmed while the link is down. |
| `LevelChip` | `L{n} · LABEL` plus a dot. Used in tables, guides and alerts. |
| `ConnectionPill` | Online (pulsing dot) · Delayed · Offline · Unreachable · Connecting |
| `OriginBadge` | DEMO DATA (amber hatch, flask icon) or LIVE DEVICE (cyan, radio icon) |
| Critical banner | Sticky. Shows the highest unacknowledged high/critical alert. Pulses at BAHAYA. Has an Acknowledge button. |
| `AlertRow` | Kind icon · title · severity tag · detail · time · delivery state · origin · acknowledge |
| `StepChart` | SVG. Horizontal holds and vertical jumps, segments filled with the level colour, change markers, a hover readout, and the stale region shaded. Has an aria-label summary and a table alternative on the History page. |
| `LcdMirror` | A 20-column, 4-row character grid in LCD blue |
| Empty / loading / error | Icon and sentence empty states · shimmer skeletons · `role="alert"` error note with the reason |

## Responsive layout

| Width | Layout |
| --- | --- |
| < 640 px | Single column · bottom tab bar · demo scenarios in a modal · DEMO badge beside the page title |
| 640–1023 px | Two-column sensor grid · bottom tab bar |
| ≥ 1024 px | 272 px sidebar with navigation and an inline demo panel · 12-column content grid (hero 7 + gauge 5) |

Gutters are 16 px on mobile and 24 px on desktop, and content is capped at 1400 px. Horizontal overflow is checked at 390 px and 1440 px on every route.

## Motion and accessibility

- The water fill eases over 700 ms. The online dot and BAHAYA banner pulse. Everything is disabled under `prefers-reduced-motion`.
- Visible 2 px focus ring · skip link · focus moves to `<main>` on route change · `aria-current` on nav · tablist with arrow keys in the alert center · scenario and source pickers are native radio groups · active alerts announce through `aria-live`.
- Touch targets are ≥ 36 px, and the bottom nav items are full height.
