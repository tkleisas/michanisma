# Play Console — Data safety answers

- **Does your app collect or share any of the required user data types?**
  No.
- **Is all of the user data collected by your app encrypted in transit?**
  Not applicable; no data leaves the device.
- **Do you provide a way for users to request that their data is deleted?**
  Not applicable. Projects and samples stay in app-private storage and are
  removed when the app is uninstalled; projects can also be deleted from the
  PRJ page.
- **Data collected:** none.
- **Data shared:** none.
- **Analytics / advertising / crash reporting SDKs:** none.
- **Account creation:** none.

## Permission notes

- **Nearby devices / Bluetooth:** used only to find and connect Bluetooth LE
  MIDI keyboards.
- **Location (Android 11 and below):** required by the platform for BLE
  scanning. It is not used to determine or store location.
- **Motion sensors:** accelerometer/gyroscope values are used live for
  modulation. They are not stored or transmitted.
- **Files:** sample import and WAV/OGG export use the system document picker.
  Michanisma reads only the file the user selects and writes only the export
  destination the user chooses.

## Content rating

Music production app. No violence, sexual content, gambling, drugs, user
generated content, ads or purchases. Expected rating: Everyone / 3+.

## Target audience

Everyone. The app has no social features, ads or in-app purchases.

## Ads

No.

## In-app purchases

No.
