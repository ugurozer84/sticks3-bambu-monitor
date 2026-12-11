# StickS3 Bambu Monitor

English · [Türkçe](README.tr.md)

Watch a Bambu Lab printer on an M5Stack StickS3 (K150). Press the front or side button to switch between the live camera and print status. The monitor runs on the device and connects directly to the printer over your home network.

![Live P1S camera on a StickS3](docs/images/live-camera.jpg)

## Print status and alerts

The status screen shows the scrolling print filename, printer state, nozzle temperature and progress. Time remaining and estimated finish time appear side by side. The full-height green fill tracks progress, turns red for a paused, cancelled or failed print, and gives way to a yellow screen when the printer reports idle. The finish time uses Türkiye time (UTC+3) and requires network clock synchronization. Stale readings disappear after 90 seconds without an update.

![Status screen showing 24 percent complete, 42 minutes left and an estimated finish at 18:21](docs/images/print-status.jpg)

The photos show the earlier Turkish interface. The current firmware and phone setup form use English.

A printer error triggers one minute of alarm followed by one minute of silence. Press either button during either interval to acknowledge it. When an observed print finishes, a one-minute melody plays once. A short press ends it early.

## Install and pair

1. Connect a StickS3 by USB and run `pio run -t upload` from this directory with PlatformIO installed.
2. On first boot, scan the on-screen Wi-Fi QR code with your phone and join the temporary network. To reopen setup later, hold the side button for ten seconds. If the form does not open automatically, visit `http://192.168.4.1` while connected.
3. Enter your home Wi-Fi credentials, the printer's local IPv4 address, serial number and eight-character LAN access code. You can add a second Wi-Fi network. When editing the same network or printer, leave the password or access code blank to keep its saved value.
4. Save and restart. The StickS3 displays the **ugurozer.ai** boot credit and connects to the printer. A DHCP reservation on your router keeps the printer address stable across power outages.

Each setup session generates a new Wi-Fi password. Settings are stored in the StickS3's NVS. The monitor tries saved networks in order, reconnects after a disconnect and maintains separate camera and status connections. Existing installations with a configured WebSocket relay can use it on the secondary network. The setup form configures direct printer access. Use a trusted network because the firmware does not verify the printer's TLS certificate.

## Printer compatibility

The P1S camera and MQTT status feed have been verified on hardware. Camera-equipped P1P, A1 and A1 mini printers use the same local TLS/JPEG camera (TCP 6000) and MQTT (TCP 8883) protocols and have not been tested on this device. The printer must allow LAN access. Models that require an RTSPS/H.264 camera stream are outside the current direct-camera support.

**Developer** · ugurozer.ai
