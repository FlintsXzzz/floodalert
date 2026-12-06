# Final quality audit

Audit date: 2026-12-04. Scope: this dashboard prototype. The firmware was not changed and the upstream repository was not touched.

## Verified

| Check | Result | How |
| --- | --- | --- |
| Type safety | Pass | `tsc --noEmit` with `strict` and `noUncheckedIndexedAccess` |
| Unit tests | 12/12 pass | `vitest`: level derivation, fault detection, the contract parser (valid, legacy shape, disagreement, bad timestamp) and the alert rules |
| Build | Pass | `vite build` and the single-file build (~294 kB, ~88 kB gzip) |
| Runtime errors | None | Playwright run of every route in both themes. The only console errors are blocked Google Fonts requests in the sandbox. |
| Horizontal scroll | None | `scrollWidth` checked on all 5 routes at 390 px and 1440 px |
| Scenarios | Pass | Normal → L4 walks through every level and fires one alert per level. Sensor fault shows FAULT? on E2 and one alert. Disconnected goes Delayed at 5 s, then Offline at 9 s, raising the offline banner and a high alert. Reconnect flushes queued notifications. |
| Demo labelling | Pass | DEMO DATA appears in the header, the hero, sensors, every alert, the device card and history. The footer states the data source on every page. |
| Discrete levels | Pass | No heights or percentages. The chart is a step line, and the gauge fills in quarters with the note "Discrete levels only". |

## Accessibility review (manual)

- The level is always given in text as well as colour. Light-theme level colours are darkened for contrast on white.
- Keyboard: a skip link and a visible focus ring. Nav, the scenario radios, the source radios, the alert tabs (arrow keys), the acknowledge buttons and the history range are all reachable. The demo dialog uses native `<dialog>`, which traps focus and closes on Esc.
- Screen readers: the gauge and chart have descriptive `aria-label`s, the history has a table equivalent, banners use `role="alert"`, and active alerts are announced through `aria-live`.
- Reduced motion turns off the pulse, fill and shimmer animations.

Not yet done: an audit with a real screen reader (NVDA or VoiceOver), and automated contrast scanning with axe.

## Known limits

1. **Live mode cannot work against today's firmware.** The endpoint and payload are proposals (docs/API-CONTRACT.md). The adapter fails safely with a readable reason.
2. **HTTPS and mixed content.** A dashboard hosted on HTTPS cannot poll `http://` devices. Serve it from the LAN or from the ESP32.
3. **History in live mode** depends on the optional `/api/levels`. Without it, history covers only the time the page has been open.
4. **Alert state is in memory.** Acknowledgements are lost on reload, and there is no multi-user sync or real notification channel.
5. **4-state vs 5-state.** The upstream `logic4.h` maps electrode 1 alone to NORMAL. This dashboard follows the brief (WASPADA). It would flag that as a reading disagreement, but the model should be settled in firmware.
6. **Hardware assumptions not validated:** the wire colour order, the pull resistors on GPIO34/35 and the LCD address 0x27 all come from photos.
7. **LED colour order on the board** (white, yellow, green, red) conflicts with green = safe. Reordering is recommended.

## Suggested next steps

1. Implement `/api/status` in firmware (see the contract's "Firmware work needed") and serve `dist/` from LittleFS.
2. Add a real notification channel (for example Telegram or a webhook) and keep its delivery state in the alert record.
3. Persist alerts and acknowledgements on the device or a small backend.
4. Run axe and a screen-reader pass, and test on a real phone in sunlight (check that the light theme is readable).
