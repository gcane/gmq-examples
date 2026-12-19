# Node-RED

A flow that publishes a reading every 10 seconds to
`demo/node-red-01/temperature` and prints everything under `demo/#` in the
debug sidebar.

1. Issue a certificate for the device `node-red-01` (see the main README):

   ```sh
   ./provision/provision.sh node-red-01
   ```

2. Make the files readable by Node-RED. With Docker, mount `certs/`
   under `/data/certs`, the paths the flow already uses:

   ```sh
   docker run -d --name nodered -p 1880:1880 \
     -v "$PWD/certs:/data/certs:ro" nodered/node-red
   ```

   Without Docker, change the three paths in the TLS configuration node
   ("GMQ device node-red-01") after importing.

3. In Node-RED: menu → **Import** → select `flow.json` → **Deploy**.

The broker node ("GMQ") is set to `mqtt.greatmqtt.com:8883` with TLS, client ID
`node-red-01` and **MQTT V5**. Node-RED's default is 3.1.1, which GMQ refuses.
If you use another device name, change the client ID in the broker node and the
topic in the "mqtt out" node.
