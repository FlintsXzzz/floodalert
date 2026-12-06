# FLOODALERT

## PM2 Services

| Port | Name | Type |
|------|------|------|
| 5173 | floodalert-5173 | Vite |

**Terminal Commands:**
```bash
pm2 start ecosystem.config.cjs   # First time
pm2 start all                    # After first time
pm2 stop all / pm2 restart all
pm2 start floodalert-5173 / pm2 stop floodalert-5173
pm2 logs / pm2 status / pm2 monit
pm2 save                         # Save process list
pm2 resurrect                    # Restore saved list
```

## Build & test (FLOODALERT)
- Firmware: `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT`
- PlatformIO (sequential, one env at a time): `pio run -d firmware/FLOODALERT -e esp32dev`
- Native: `pio test -d tests/native -e native`
- Repo contracts: `node --test tests/repo/*.test.js`
- Dashboard (`dashboard/`): `npm run typecheck`, `npm run test`, `npm run build`; dev `npm run dev` (PM2 :5173)
- Gate definitions: `docs/QUALITY-BAR.md`; project rules: `AGENTS.md`
