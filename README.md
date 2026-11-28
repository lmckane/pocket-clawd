# Pocket Clawd

An offline virtual pet with an optional USB activity link to the Clawdmeter desktop app, for the Waveshare ESP32-C6-Touch-AMOLED-2.16. The
firmware, art sources, generated animation catalog, and care-model checks live
in this repository. Experimental S3 AMOLED-2.16 and LCD-4 build targets are
also included; the C6 is the device tested so far.

## Build

```sh
pio run -d firmware -e pocket_c6
```

The complete image is `firmware/.pio/build/pocket_c6/firmware.factory.bin`.
It includes erased bytes over the NVS partition. **Back up and restore NVS
before flashing a factory image at `0x0` if you want to keep Clawd's save.**
For a board already running this partition layout, an application-only update
at `0x10000` leaves NVS intact:

```sh
esptool --chip esp32c6 --port /dev/cu.usbmodem101 write-flash 0x10000 \
  firmware/.pio/build/pocket_c6/firmware.bin
```

Choose the detected serial port for your machine. At 115200 baud, send
`info` followed by a newline to read the firmware identity and pet state.

See [Clawd Pocket](docs/clawd-pocket.md) for controls and care rules and
[animation sources](docs/animation-sources.md) for art provenance and
regeneration.

The earlier [concept image](design/pocket-clawd-concept.png) is kept for design
reference; it is not a screenshot of the firmware.

To mirror Clawdmeter activity while connected by USB, run `python3 tools/clawdmeter_bridge.py /dev/cu.usbmodem101` with the detected port. Close the bridge before opening a serial monitor.
