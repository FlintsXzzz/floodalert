# Brief — FLOODALERT dashboard redesign

## What to design

A visual redesign of the FLOODALERT water-level monitoring dashboard
(existing product: `dashboard/`, React/Vite, hash routes `#overview`,
`#sensors`, `#alerts`, `#device`, `#history`). This is a design experiment:
a standalone prototype exploring how far the dashboard's visual language can
be pushed. It does **not** modify `dashboard/` product code.

## Deliverable

One self-contained file: `gan-harness/index.html` (inline CSS/JS, no external
assets, no CDN — must render offline). Simulated data only; no backend,
no real device.

## Content the redesign must surface (from the real dashboard)

- App identity: FLOODALERT, water-level monitor, DEMO DATA badge
- Current status hero: level label NORMAL / WASPADA / SIAGA / SIAGA TINGGI /
  BAHAYA, `Level N / 4`, safe/not-safe message
- Four electrodes E1–E4 (bottom to top), wet/dry
- Water column / level gauge
- LCD 2004 mirror (4 lines × 20 chars ASCII)
- Open alerts list (alerts fire on level change)
- Navigation across Overview / Sensors / Alerts / Device / History concepts
- Link state (Online), last update, trend

## Audience and vibe

Indonesian school / community flood-warning context (SMAN Cahaya Madani,
physics practical exam). High-stakes readability: a BAHAYA state must be
unmissable at a glance, across the room. Dark, instrument-like, but with one
memorable creative leap — unusual layout, custom motion, distinctive color
work. Fingerprint-like, not a generic admin template.

## Constraints

- Indonesian UI copy (match real dashboard strings where they exist)
- Single file, works from `file://` or any static server
- Must still read clearly in its NORMAL state (design the calm state as
  carefully as the alarm state)
- No planner phase: this brief is the whole spec

## Harness parameters

- `--max-iterations 10` (default), stop early on pass or clear plateau
- `--pass-threshold 7.5` (default) weighted score, see `eval-rubric.md`
