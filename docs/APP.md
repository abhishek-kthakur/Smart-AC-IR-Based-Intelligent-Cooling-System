# App guide

Expo SDK 58 · Expo Router (file-based routes) · TypeScript strict · Jest · ESLint + Prettier.

## Run in development

```bash
cd app
npm ci
npx expo start
```
Scan the QR code with **Expo Go**, or press `a` for an Android emulator. The phone must be on the **same Wi-Fi** as the device.

## Checks

```bash
npm run typecheck   # tsc --noEmit
npm run lint        # expo lint (ESLint + Prettier)
npm test            # Jest (jest-expo)
npm run check       # all three, as CI runs them
npm run format      # auto-format
```

## Build an installable app

```bash
npm i -g eas-cli
eas login
eas build -p android --profile preview    # APK to share and install
```
`app.json` already allows plain HTTP to the device (`usesCleartextTraffic` on Android, `NSAllowsLocalNetworking` on iOS). Without these, release builds can't reach the ESP32.

## Structure

```
src/
  app/                         routes (Expo Router)
    _layout.tsx                stack navigator + DevicesProvider
    index.tsx                  home: devices with live online status
    devices/add.tsx            add / edit device (?id=)
    device/[id]/index.tsx      control: climate, power, modes, fan, swing, temperature, auto
    device/[id]/timers.tsx     timers stored on the device
    device/[id]/new-timer.tsx  create ON/OFF timer (?action=on|off)
    device/[id]/info.tsx       firmware info, activity log, restart
  api/client.ts                typed REST client: timeouts, API key, typed errors
  api/types.ts                 API types + IR code names
  context/DevicesContext.tsx   saved devices (AsyncStorage) + API keys (SecureStore)
  hooks/usePolling.ts          polls only while the screen is focused and the app is active
  components/ui.tsx            Button, Card, Choice, Stepper, Banner
  __tests__/                   unit tests
```

## Behaviour notes

- **The device is the source of truth** for timers and auto mode. The app only displays and edits them, so two phones always agree.
- Buttons are **disabled** when the device doesn't have that IR code (read from `/status`). Capture the code and the button turns on.
- The AC has no feedback channel, so the app can't *know* the AC's real state. The highlighted mode/fan shows the last command sent successfully.
- `smartac-xxxxxx.local` hostnames work on iOS but are unreliable on Android. Use the IP address and reserve it in your router.
