# vØrk Lite for ESPHome

An ESPHome external component that puts an ESP32 on
[vØrk](https://github.com/vooteleaer/vork), the serverless, identity-addressed
network on WireGuard. Home Assistant, the ESPHome dashboard and your browser
then reach the device on your own devices wherever they are: at home, on
mobile data, behind any NAT. No port forwarding, no cloud, no VPN server to
run, no WireGuard keys to copy. Only your devices get through.

It's built on the [vork-lite](https://github.com/vooteleaer/vork-lite)
library, which you can also use in firmware of your own.

**Status:** pre-release (v0.10.0). Tested on an ESP32-S3 with ESPHome
2026.7 (ESP-IDF 5.5) and Home Assistant. Its version follows vØrk's: Lite 0.9 is released with vØrk 0.9 and works with it.

## What you need

- An ESP32 (ESP32, -S2, -S3, -C3, -C6) with the `esp-idf` framework.
- vØrk 0.5.0 or newer on at least one of your own devices: a PC, a phone or
  a server ([releases](https://github.com/vooteleaer/vork/releases)). Home
  Assistant's machine is the best place for it, and there's an
  [add-on](https://github.com/vooteleaer/vork-home-assistant). See
  [vØrk's README](https://github.com/vooteleaer/vork#install).

## Setting up a device

### 1. The configuration

```yaml
esphome:
  name: kitchen-sensor

esp32:
  board: esp32-s3-devkitc-1
  framework:
    type: esp-idf
    advanced:
      # vØrk Lite's signing and key agreement need more than the default 8 kB.
      loop_task_stack_size: 16384

external_components:
  - source: github://vooteleaer/esphome-vork-lite@v0.10.0
    components: [vork_lite]

wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password

logger:

# Home Assistant gives the API its key when it adds the device.
api:
  encryption: {}

vork_lite:
```

That's the whole of it. There's no `wireguard:` block, no keys and no
addresses to fill in. [examples/esp32s3-devkit.yaml](examples/esp32s3-devkit.yaml)
is a complete one with a few sensors.

### 2. Flash it and read its link

Flash it as usual (`esphome run kitchen-sensor.yaml`) and watch the log. The
device makes its own vØrk identity, finds a full node (one on your network by
mDNS, else vØrk's bootstrap node) and prints its link:

```
[I][vork_lite]: made this device's vØrk identity
[I][vork_lite]: this device is 3c1e9a7fd2486b05e19c7a3f60d84b21 (198.18.60.212); its link: vork-link:3c1e9a7f…?c=4f1c…&n=kitchen-sensor
[I][vork_lite]: linked to the full node at 192.168.1.20:51820
[I][vork_lite]: the full node said hello: linked
[I][vork_lite]: to make it one of your devices, paste this in your vØrk dashboard (Devices): vork-link:3c1e9a7f…
```

The link is also under **vØrk Lite** in the config dump that
`esphome logs` shows on connecting.

### 3. Link it to your devices

Paste the link into your vØrk dashboard's **Devices** page, or run
`vork link '<link>'` on one of your devices. The device logs
`linked: one of …'s owner's devices now`. Your other devices learn about it
too (they're linked to each other already), and it learns about them.

From then on, on each of your devices it's:

- `kitchen-sensor.vork`;
- `198.18.60.212` (IPv4, derived from its address and the same everywhere);
- `fd…` (its IPv6 overlay address).

### 4. Add it to Home Assistant

If Home Assistant runs on one of your vØrk devices, or on the same LAN as
one, it finds the device by itself: your vØrk nodes announce its ESPHome API
by mDNS on their local networks, at its vØrk address. Accept the discovered
device, and Home Assistant gives it its API key.

To add it by hand instead, go to **Settings → Devices & services → Add
integration → ESPHome** and use `kitchen-sensor.vork` (or its `198.18`
address) with port 6053.

The ESPHome dashboard and `esphome logs` reach it the same way. Use
`--device kitchen-sensor.vork` when mDNS doesn't find it.

## Configuration

```yaml
vork_lite:
  name: kitchen-sensor          # the name on vØrk (default: esphome: name)
  key: !secret vork_key         # an identity from `vork keygen` (default: made on the device)
  upstream:                     # full nodes to try when none is on the LAN
    - 203.0.113.5:51820         #   (default: vØrk's bootstrap list)
  devices:                      # nodes let in besides the owner's devices
    - 9d04be71c3a85f26e0b4d7193a6c58fe
  wireguard_id: my_tunnel       # over a `wireguard:` tunnel instead of its own link
```

All of these are optional:

- **`name`**: what the device is called on vØrk (`<name>.vork`). The default
  is the node's `esphome: name`.
- **`key`**: a vØrk key file's 64 bytes as 128 hex digits (`vork keygen`).
  Without it, the device makes its own identity on its first start and keeps
  it in flash. A new identity means a new address, and the device has to be
  linked again.
- **`upstream`**: `host:port` of full nodes to link to when none is found on
  the local network.
- **`devices`**: vØrk addresses (32 hex digits) that are let in without
  linking.
- **`wireguard_id`**: ride an ESPHome `wireguard:` tunnel to a full node
  (device `10.89.0.2`, node `10.89.0.1`, netmask `255.255.255.0`) instead of
  opening vØrk's link itself. You only need this for a full node you
  configured as a WireGuard peer by hand; the device's own link is simpler
  and about 60 kB smaller.
- **`library`**: another copy of the vork-lite library: `path:` a local
  folder, or `repo:` and `ref:`. This is for working on the library itself.

## Who can reach it

The device is a walled garden:

- **What gets in:** only IP from its owner's devices and the `devices:` list.
  The owner's devices are those that linked it with the one-time code, plus
  the devices they tell it about.
- **How it knows who:** every session proves who opened it with a signature.
- **Everything else:** other vØrk nodes can ping it, but their IP is
  dropped.
- **One owner at a time:** once it has an owner, the code is gone, and
  nobody else can link it.

To give it away or start over, remove it from the **Devices** page on one of
your devices. It forgets its owner and shows a new code in its log. For a new
identity too, erase its flash (`esptool.py erase_flash`) and flash it
again.

## Troubleshooting

| What you see | What it means |
|---|---|
| `vork_lite took a long time for an operation (70 ms)` | Signing and key agreement are slow on an ESP32. It's harmless, and it happens while sessions open. |
| A crash with `stack overflow` in `loopTask` | `loop_task_stack_size: 16384` is missing from `esp32: framework: advanced:`. |
| `no answer to the handshake` | That full node didn't answer: another VLAN, or a firewall in the way. The device tries the next one. |
| No `the full node said hello` line | It couldn't link to any node. Check that outgoing UDP isn't blocked, or give it an `upstream:`. |
| `asked to link without this device's code` | The link was pasted without its `?c=` part, or it's an old one. Copy the latest from the log. |
| Home Assistant doesn't discover it | Your vØrk node on HA's network needs mDNS (`lan = true`, the default) and vØrk 0.5.0 or newer. Add the device by name meanwhile. |
| `This feature is only available with framework(s) esp-idf` | Set `framework: type: esp-idf`. Arduino isn't supported. |

## Licence

MIT (see [LICENSE](LICENSE)).
