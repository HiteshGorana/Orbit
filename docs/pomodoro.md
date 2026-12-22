# Pomodoro

[← Orbit](../README.md) · [All guides](../README.md#documentation) · [Shortcuts](../SHORTCUTS.md)

<img src="assets/pomodoro.png" width="291" alt="Focus timer and break settings">

Choose **Pomodoro** in the workspace menu to open the timer. Use **Settings → Show Pomodoro in Menu Bar** to control countdown visibility. With the countdown visible, right-click or Control-click anywhere on the Orbit badge to open the timer and press Play. A single ordinary click anywhere on the badge opens the workspace menu. Click outside the toolbar or settings to dismiss both and leave the countdown running. Pause preserves the remaining time. Reset, switching modes or changing the current duration returns the selected mode to its full duration and pauses it.

Use the single chevron beside the current mode to choose Focus, Short break or Long break. The gear turns blue while settings are open. Blue switches are on and gray switches are off. Click **−** or **+** for one step. Hold either button to repeat, accelerating to five at a time. You can also click the blue number, type a value and press Return or click away. Changes save automatically. Invalid entries restore the previous value.

## Timer settings

Focus defaults to 25 minutes, short breaks to 5 and long breaks to 15. Each duration accepts 1–90 minutes. Every fourth completed focus session selects a long break by default. Choose 1–10 sessions to change that interval. **Auto-start breaks** is off by default. After a break, press Play to start focusing again. **Sound** plays Glass at completion and starts enabled.

Hiding the countdown pauses it. Showing it again retains the remaining time until you quit. Orbit remembers visibility and settings across launches and starts with a fresh paused focus session.

## Verification

Run `make overview-test` for timer, mode label fit and control checks. Check both countdowns in Light and Dark Mode. Running focus is blue, running breaks are green and paused timers are gray. Switch modes with settings open and check that the toolbar stays aligned, the badge has no duplicate background and the switches retain their colors with another app active. For a manual check, hold each stepper button through acceleration to its limit. Type a value and reopen settings to check persistence. Set focus and short break to one minute, enable automatic breaks, start focus and close the toolbar. Click the workspace number to check the menu, then right-click the workspace number to reopen the controls. Repeat both clicks over the countdown. Open settings, click another app and verify the panel closes, the click reaches that app and the countdown continues. Switch workspaces, listen for both completion sounds and confirm the next focus waits for Play.
