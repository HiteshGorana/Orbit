const { app, BrowserWindow } = require('electron')
app.setActivationPolicy('accessory')
app.setPath('userData', process.env.FIXTURE_PROFILE)
const windows = []
app.whenReady().then(() => {
  for (let i = 0; i < 3; ++i) {
    const win = new BrowserWindow({
      x: 100 + 40 * i, y: 180, width: 460, height: 320, minWidth: 240, minHeight: 160,
      opacity: 0.02, show: false, title: process.env.FIXTURE_ID,
      webPreferences: { sandbox: true, nodeIntegration: false }
    })
    win.setIgnoreMouseEvents(true)
    win.on('page-title-updated', e => e.preventDefault())
    win.loadURL('data:text/html,<h1>Orbit</h1>')
    win.showInactive()
    windows.push(win)
  }
  console.error(process.versions.electron, process.versions.chrome)
})
