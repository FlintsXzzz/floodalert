module.exports = {
  apps: [
    {
      name: 'floodalert-5173',
      cwd: './dashboard',
      script: 'node_modules/vite/bin/vite.js',
      args: '--port 5173',
      interpreter: 'C:/Program Files/nodejs/node.exe',
      env: { NODE_ENV: 'development' }
    }
  ]
}
