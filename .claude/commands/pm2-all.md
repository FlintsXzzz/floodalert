Start all services and open PM2 monitor.
```bash
cd "C:/Users/Hype/Documents/Github/floodalert" && pm2 start ecosystem.config.cjs && start wt.exe -d "C:/Users/Hype/Documents/Github/floodalert" pwsh -NoExit -c "pm2 monit"
```
