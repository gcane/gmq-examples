"""Connect one device to GMQ over mutual TLS, subscribe to demo/#, and publish
a reading every 5 seconds. Stop with Ctrl-C.

    pip install -r python/requirements.txt
    python python/pubsub.py certs/sensor-01
"""

import json
import os
import random
import sys
import time

import paho.mqtt.client as mqtt
from paho.mqtt.enums import CallbackAPIVersion


def load_env(path):
    env = {}
    with open(path) as f:
        for line in f:
            key, _, value = line.strip().partition("=")
            if key:
                env[key] = value
    return env


cert_dir = sys.argv[1] if len(sys.argv) > 1 else "certs/sensor-01"
env = load_env(os.path.join(cert_dir, "connection.env"))
ca = os.path.join(cert_dir, "broker-ca.pem")

# GMQ speaks MQTT 5 only: clients that default to 3.1.1 are refused.
client = mqtt.Client(CallbackAPIVersion.VERSION2, client_id=env["GMQ_CLIENT_ID"],
                     protocol=mqtt.MQTTv5)
client.tls_set(ca_certs=ca if os.path.exists(ca) else None,
               certfile=os.path.join(cert_dir, "device.pem"),
               keyfile=os.path.join(cert_dir, "device.key"))

topic = f"demo/{env['GMQ_CLIENT_ID']}/temperature"


def on_connect(client, userdata, flags, reason_code, properties):
    print("connected:", reason_code)
    if not reason_code.is_failure:
        client.subscribe("demo/#", qos=1)


def on_message(client, userdata, msg):
    print("received", msg.topic, msg.payload.decode())


def on_disconnect(client, userdata, flags, reason_code, properties):
    # 0x8E: another connection is using the same certificate.
    print("disconnected:", reason_code)


client.on_connect = on_connect
client.on_message = on_message
client.on_disconnect = on_disconnect
client.connect(env["GMQ_HOST"], int(env["GMQ_PORT"]))
client.loop_start()
try:
    while True:
        reading = {"celsius": round(random.uniform(19, 23), 1), "ts": int(time.time())}
        client.publish(topic, json.dumps(reading), qos=1)
        time.sleep(5)  # the free plan allows 20 messages per second per account
except KeyboardInterrupt:
    pass
finally:
    client.disconnect()
    client.loop_stop()
