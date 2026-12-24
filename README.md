# GMQ examples

Connect devices to [GMQ](https://greatmqtt.com), a hosted MQTT 5 broker in the EU,
with **one certificate per device** instead of a shared password.

Every device gets its own key pair and certificate (mutual TLS). The private key
is generated where the device is and never leaves it: only a certificate signing
request (CSR) goes to GMQ. A stolen or retired device is revoked on its own,
without touching the others.

| Example | What it shows |
|---|---|
| [`provision/`](provision/provision.sh) | Issue device certificates from a script (one device or a small fleet) |
| [`python/`](python/pubsub.py) | Eclipse Paho (paho-mqtt 2.x) |
| [`nodejs/`](nodejs/pubsub.js) | MQTT.js |
| [`node-red/`](node-red/flow.json) | A flow to import into Node-RED |
| [`esp32-idf/`](esp32-idf/main/main.c) | ESP32 with ESP-IDF and esp-mqtt |

Each example subscribes to `demo/#` and publishes a fake temperature reading to
`demo/<client id>/temperature` every 5–10 seconds.

## 1. Get an account and an API key

1. [Sign up for the free plan](https://greatmqtt.com/signup.html): 10 devices,
   20 messages per second, no credit card.
2. In the portal, open **API keys** and create a key with the `provision` scope.
   It is shown only once.

You can also issue certificates by hand in the portal (**Devices**); then skip
step 2 and save the files as `certs/<name>/device.pem` and `device.key`.

## 2. Issue a certificate per device

Needs `openssl`, `curl` and `jq`.

```sh
export GMQ_PROVISION_KEY=gmqk_...
./provision/provision.sh sensor-01                 # one device
./provision/provision.sh sensor-02 sensor-03 node-red-01   # a few more
```

For each name you get `certs/<name>/`:

| File | What it is |
|---|---|
| `device.key` | the device's private key, generated locally; never sent |
| `device.pem` | the device certificate signed by your account's CA |
| `broker-ca.pem` | the root CA of the broker's server certificate (Let's Encrypt ISRG Root X1) |
| `connection.env` | `GMQ_HOST`, `GMQ_PORT`, `GMQ_CLIENT_ID` |

The script stops with a clear message on the usual errors: invalid name, plan
limit reached (HTTP 402), name already issued (409).

**One certificate, one connection.** If two programs connect with the same
certificate, the second one takes over and the first is disconnected (reason
0x8E). Give each example its own device.

## 3. Run an example

**Python**

```sh
pip install -r python/requirements.txt
python python/pubsub.py certs/sensor-01
```

**Node.js** (18 or later)

```sh
cd nodejs && npm install
node pubsub.js ../certs/sensor-02
```

**Node-RED**: see [node-red/README.md](node-red/README.md).

**ESP32 (ESP-IDF 5.x)**: see [esp32-idf/README.md](esp32-idf/README.md).

Expected output (Python):

```
connected: Success
received demo/sensor-01/temperature {"celsius": 21.3, "ts": 1797671352}
```

Messages from the other examples show up too, since they all share `demo/#`.

## How GMQ maps names and topics

- **Client ID**: the device name from the certificate (`sensor-01`). If the
  client sends another client ID or an empty one, the broker uses the
  certificate's.
- **Topics**: you write your own topics (`demo/...`). The broker keeps each
  account's topics apart, so other accounts cannot see or reach your devices.
- **MQTT 5 only.** Many libraries default to MQTT 3.1.1, which GMQ refuses.
  Set the protocol version to 5 (`protocol=MQTTv5` in Paho,
  `protocolVersion: 5` in MQTT.js, "Use MQTT V5" in Node-RED,
  `CONFIG_MQTT_PROTOCOL_5` in ESP-IDF).

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| TLS handshake fails | wrong `device.pem`/`device.key` pair, or the client does not send a certificate |
| Connection refused, reason 0x8A (banned), or disconnected with 0x98 | certificate revoked, or account suspended |
| Connection refused, reason 0x84 (unsupported protocol version) | the client is using MQTT 3.1.1 |
| Disconnected with reason 0x8E | another connection is using the same certificate |
| Subscribe or publish refused (0x87) | the device's permissions in the portal do not cover the topic |

## Tested

| Example | How |
|---|---|
| `provision/`, `python/`, `nodejs/`, `node-red/` | run together against `mqtt.greatmqtt.com` (2026-12-19): each one received the others' messages |
| `esp32-idf/` | compiled with ESP-IDF 5.4.1 for ESP32; not yet run on hardware |

## Licence

MIT: copy what you need into your own projects.
