// Connect one device to GMQ over mutual TLS, subscribe to demo/#, and
// publish a reading every 5 seconds. Stop with Ctrl-C.
//
//   cd nodejs && npm install
//   node pubsub.js ../certs/sensor-01

const fs = require('node:fs');
const path = require('node:path');
const mqtt = require('mqtt');

const certDir = process.argv[2] || '../certs/sensor-01';
const env = Object.fromEntries(
  fs.readFileSync(path.join(certDir, 'connection.env'), 'utf8')
    .split('\n').filter(Boolean).map((l) => l.split('=', 2)),
);
const caFile = path.join(certDir, 'broker-ca.pem');

const client = mqtt.connect({
  protocol: 'mqtts',
  host: env.GMQ_HOST,
  port: Number(env.GMQ_PORT),
  protocolVersion: 5, // GMQ speaks MQTT 5 only
  clientId: env.GMQ_CLIENT_ID,
  cert: fs.readFileSync(path.join(certDir, 'device.pem')),
  key: fs.readFileSync(path.join(certDir, 'device.key')),
  ...(fs.existsSync(caFile) && { ca: fs.readFileSync(caFile) }),
});

const topic = `demo/${env.GMQ_CLIENT_ID}/temperature`;
let timer;

client.on('connect', () => {
  console.log('connected');
  client.subscribe('demo/#', { qos: 1 });
  clearInterval(timer);
  // The free plan allows 20 messages per second per account.
  timer = setInterval(() => {
    const reading = { celsius: +(19 + Math.random() * 4).toFixed(1), ts: Math.floor(Date.now() / 1000) };
    client.publish(topic, JSON.stringify(reading), { qos: 1 });
  }, 5000);
});
client.on('message', (t, payload) => console.log('received', t, payload.toString()));
// Reason 0x8E (142): another connection is using the same certificate.
client.on('disconnect', (packet) => console.log('disconnected:', packet.reasonCode));
client.on('error', (err) => console.error('error:', err.message));
process.on('SIGINT', () => { clearInterval(timer); client.end(() => process.exit(0)); });
