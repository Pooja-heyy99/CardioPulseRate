import json
import time
from collections import deque
from dataclasses import dataclass
from typing import Any

import numpy as np
import pandas as pd
import paho.mqtt.client as mqtt
from sklearn.ensemble import IsolationForest

MQTT_BROKER = "localhost"
MQTT_PORT = 1883
MQTT_TOPIC = "cardiopulseguard/heart_rate"
WINDOW_SIZE = 30
RETRAIN_INTERVAL = 60


@dataclass
class HeartSample:
    bpm: float
    raw_signal: float
    timestamp: float


class HeartRateMonitor:
    def __init__(self) -> None:
        self.samples: deque[HeartSample] = deque(maxlen=WINDOW_SIZE)
        self.last_model_refresh = 0.0
        self.model = IsolationForest(contamination=0.05, random_state=42)
        self.model_ready = False

    def add_sample(self, bpm: float, raw_signal: float) -> dict[str, Any]:
        sample = HeartSample(bpm=bpm, raw_signal=raw_signal, timestamp=time.time())
        self.samples.append(sample)
        self._maybe_retrain()
        return self._evaluate(sample)

    def _maybe_retrain(self) -> None:
        if len(self.samples) < 10:
            return
        if time.time() - self.last_model_refresh < RETRAIN_INTERVAL and self.model_ready:
            return

        frame = pd.DataFrame([{"bpm": s.bpm, "raw_signal": s.raw_signal} for s in self.samples])
        self.model.fit(frame[["bpm", "raw_signal"]])
        self.model_ready = True
        self.last_model_refresh = time.time()

    def _evaluate(self, sample: HeartSample) -> dict[str, Any]:
        anomaly = False
        if self.model_ready:
            features = np.array([[sample.bpm, sample.raw_signal]], dtype=float)
            prediction = self.model.predict(features)[0]
            anomaly = prediction == -1

        return {
            "bpm": round(sample.bpm, 2),
            "raw_signal": round(sample.raw_signal, 2),
            "anomaly": anomaly,
            "alert": "possible irregular heartbeat" if anomaly else "normal",
        }


monitor = HeartRateMonitor()


def on_connect(client: mqtt.Client, userdata: Any, flags: dict[str, Any], rc: int) -> None:
    client.subscribe(MQTT_TOPIC)


def on_message(client: mqtt.Client, userdata: Any, message: mqtt.MQTTMessage) -> None:
    payload = json.loads(message.payload.decode("utf-8"))
    bpm = float(payload.get("bpm", 0.0))
    raw_signal = float(payload.get("raw_signal", 0.0))
    result = monitor.add_sample(bpm=bpm, raw_signal=raw_signal)
    print(json.dumps(result))


def main() -> None:
    client = mqtt.Client()
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(MQTT_BROKER, MQTT_PORT, 60)
    client.loop_forever()


if __name__ == "__main__":
    main()
