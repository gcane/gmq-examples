# ESP32 with ESP-IDF

Connects over Wi-Fi with mutual TLS and MQTT 5, subscribes to `demo/#` and
publishes a reading every 10 seconds. Built with ESP-IDF 5.4 and its MQTT client
(esp-mqtt).

1. Issue a certificate for the device and copy it into the project:

   ```sh
   ./provision/provision.sh esp32-01
   mkdir -p esp32-idf/main/certs
   cp certs/esp32-01/device.pem certs/esp32-01/device.key esp32-idf/main/certs/
   ```

   For a real product, generate the key on the device and send only the CSR.
   This example embeds both files in the firmware to stay short.

2. Configure and flash:

   ```sh
   cd esp32-idf
   idf.py set-target esp32
   idf.py menuconfig    # "Example Connection Configuration": Wi-Fi SSID and password
                        # "GMQ": Client ID = esp32-01
   idf.py build flash monitor
   ```

The broker's certificate is checked against ESP-IDF's CA bundle (Let's Encrypt
ISRG Root X1), so no CA file is needed. `sdkconfig.defaults` turns on
`CONFIG_MQTT_PROTOCOL_5`: GMQ refuses MQTT 3.1.1.

**Arduino:** the usual Arduino MQTT libraries (PubSubClient, arduino-mqtt,
AsyncMqttClient) speak only MQTT 3.1.1, and the Arduino-ESP32 core ships esp-mqtt
built without MQTT 5. Use ESP-IDF, or PlatformIO with `framework = espidf`.
