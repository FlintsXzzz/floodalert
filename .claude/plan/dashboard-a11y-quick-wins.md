# Plan — Dashboard accessibility + error-clarity quick wins (Solution A)

Source: /frontend Phase 1 research (designer audit) → Phase 2 ideation (Solution A
selected by user; Antigravity `agy` backend unavailable in this harness, synthesized
locally). Approved by user before execution.

## Scope (all inside dashboard/, no contract changes)

1. **Connection pill label** — `src/components/ui.tsx` `ConnectionPill` (~L48-56):
   add `role="img"` + `aria-label="Connection <state>"` to the root span (same pattern
   as `SignalBars` in the same file). Fixes color-only encoding in compact/mobile mode.
2. **Error-kind clarity** — add an error-kind discriminator to `DeviceInfo`
   (`src/domain/types.ts`); set it in `src/data/http/httpSource.ts` fail branches
   (`contract` for `ContractError`, `timeout`, `http` for non-OK status,
   `unreachable` otherwise). `parseStatus` untouched. Render kind-specific
   title/remediation in `src/views/Device.tsx` (~L30) and the Overview error note
   (~L195): contract → firmware must serve the 4-level status shape; unreachable →
   check address/same network. Unit-test the kind classifier.
3. **Absolute timestamps** — `src/views/Overview.tsx` (~L84) and
   `src/views/Sensors.tsx` (~L111): replace relative-time-only (mouse-only `title`)
   with the existing Alerts pattern `<time dateTime={iso(ts)}>{dateTime/clock} · {timeAgo}</time>`
   using helpers already in `src/lib/format.ts`.
4. **Mode-switch announcement** — polite `aria-live` announcer in the App shell so
   demo↔live switches (which reset snapshot/alerts in `store.ts` `connect()`) are
   announced instead of silent. No change to reset semantics; no confirm dialog.

## Guardrails

- Demo remains the default and clearly labelled (`OriginBadge`, hatch, title).
- API contract frozen: `parseStatus` still requires `sensors.level_1..4` +
  `water_level` 0-4; live mode still requires `FLOODALERT_MODE_4LEVEL` firmware.
- Token design system in `src/index.css` untouched; dashboard copy stays English.
- No new dependencies; no router/store restructuring.

## Verification

From `dashboard/`: `npm run typecheck`, `npm run test`, `npm run build`
(install with `npm install --no-package-lock` only if `node_modules` is absent).
Then a read-only review pass over the diff (a11y semantics, error-kind wiring,
announcer behavior).
