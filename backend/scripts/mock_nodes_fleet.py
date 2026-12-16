"""Standalone multi-node MQTT fleet simulator for flood monitoring demo.

Simulates 8+ Hanoi flood monitoring stations (default: node_03..node_10)
publishing independently to the same MQTT broker alongside physical LoRa
nodes (node_01, node_02) so the system reaches >= 10 active nodes on the map.
"""

import argparse
import json
import math
import time
import urllib.error
import urllib.request
from dataclasses import dataclass, field
import paho.mqtt.client as mqtt


PRESET_STATIONS = [
    ("Hầm chui Trung Hòa", "Đại lộ Thăng Long - Trần Duy Hưng, Cầu Giấy, Hà Nội", 21.0089, 105.7925),
    ("Ngã tư Sở", "Nút giao Trường Chinh - Tây Sơn - Nguyễn Trãi, Đống Đa, Hà Nội", 21.0034, 105.8201),
    ("Phố Thái Hà", "Ngã tư Thái Hà - Chùa Bộc, Đống Đa, Hà Nội", 21.0126, 105.8224),
    ("Phố Nguyễn Khuyến", "Khu vực Văn Miếu - Nguyễn Khuyến, Đống Đa, Hà Nội", 21.0268, 105.8384),
    ("Đường Phạm Hùng", "Khu vực Keangnam - Phạm Hùng, Nam Từ Liêm, Hà Nội", 21.0195, 105.7815),
    ("Đường Minh Khai", "Khu vực Time City - Minh Khai, Hai Bà Trưng, Hà Nội", 20.9961, 105.8622),
    ("Hầm chui Thanh Xuân", "Nút giao Khuất Duy Tiến - Nguyễn Trãi, Thanh Xuân, Hà Nội", 20.9921, 105.8027),
    ("Đại lộ Thăng Long - Geleximco", "Hầm chui dân sinh Lê Trọng Tấn, Hoài Đức, Hà Nội", 21.0038, 105.7365),
]


@dataclass
class VirtualNode:
    node_id: str
    name: str
    location_desc: str
    latitude: float
    longitude: float
    phase_offset: float
    freq_scale: float
    topic_prefix: str
    mode: str = "AUTO"
    pump_active: bool = False
    client: mqtt.Client | None = field(default=None, repr=False)

    @property
    def status_topic(self) -> str:
        return f"{self.topic_prefix}/{self.node_id}/status"

    @property
    def telemetry_topic(self) -> str:
        return f"{self.topic_prefix}/{self.node_id}/telemetry"

    @property
    def command_topic(self) -> str:
        return f"{self.topic_prefix}/{self.node_id}/command"


def build_nodes(start_index: int, count: int, topic_prefix: str) -> list[VirtualNode]:
    nodes: list[VirtualNode] = []
    for offset in range(count):
        idx = start_index + offset
        node_id = f"node_{idx:02d}"
        if offset < len(PRESET_STATIONS):
            name, desc, lat, lng = PRESET_STATIONS[offset]
        else:
            name = f"Điểm ngập {node_id.upper()}"
            desc = "Điểm đo mô phỏng bổ sung tại Hà Nội"
            lat = round(21.00 + 0.01 * math.sin(offset), 4)
            lng = round(105.82 + 0.015 * math.cos(offset), 4)

        nodes.append(
            VirtualNode(
                node_id=node_id,
                name=name,
                location_desc=desc,
                latitude=lat,
                longitude=lng,
                phase_offset=offset * 0.85,
                freq_scale=0.18 + (offset % 4) * 0.04,
                topic_prefix=topic_prefix,
            )
        )
    return nodes


def seed_nodes_via_api(api_url: str, nodes: list[VirtualNode]) -> None:
    base = api_url.rstrip("/")
    endpoint = f"{base}/api/nodes"
    for node in nodes:
        body = json.dumps(
            {
                "node_id": node.node_id,
                "name": node.name,
                "location_desc": node.location_desc,
                "latitude": node.latitude,
                "longitude": node.longitude,
                "is_virtual": False,
            }
        ).encode("utf-8")
        req = urllib.request.Request(
            endpoint,
            data=body,
            headers={"Content-Type": "application/json"},
            method="POST",
        )
        try:
            with urllib.request.urlopen(req, timeout=5) as resp:
                print(f"[SEED] Created {node.node_id} ({node.name}) -> HTTP {resp.status}")
        except urllib.error.HTTPError as err:
            if err.code == 409:
                print(f"[SEED] {node.node_id} already exists (409)")
            else:
                print(f"[SEED] {node.node_id} failed -> HTTP {err.code}")
        except urllib.error.URLError as err:
            print(f"[SEED] API unreachable ({endpoint}): {err.reason}")
            break


def attach_mqtt_client(
    node: VirtualNode,
    broker: str,
    port: int,
    username: str,
    password: str,
) -> mqtt.Client:
    client = mqtt.Client(
        mqtt.CallbackAPIVersion.VERSION2,
        client_id=f"fleet_{node.node_id}",
    )
    if username:
        client.username_pw_set(username, password)

    client.will_set(node.status_topic, json.dumps({"status": "offline"}), qos=1, retain=True)

    def on_connect(cli, userdata, flags, reason_code, properties):
        if reason_code == 0:
            cli.publish(node.status_topic, json.dumps({"status": "online"}), qos=1, retain=True)
            cli.subscribe(node.command_topic, qos=1)
            print(f"[FLEET] {node.node_id} connected & online")
        else:
            print(f"[FLEET] {node.node_id} connect failed rc={reason_code}")

    def on_message(cli, userdata, msg):
        try:
            data = json.loads(msg.payload.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError):
            return
        mode = str(data.get("mode", "AUTO")).upper()
        if mode in {"AUTO", "MANUAL"}:
            node.mode = mode
        if node.mode == "MANUAL":
            node.pump_active = bool(data.get("pump_command", False))
        print(f"[FLEET] {node.node_id} received command: {data}")

    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(broker, port, keepalive=60)
    client.loop_start()
    node.client = client
    return client


def compute_alert_level(water_level_cm: float) -> str:
    if water_level_cm >= 16.0:
        return "DANGER"
    if water_level_cm >= 12.0:
        return "WARNING"
    return "NORMAL"


def step_and_publish(node: VirtualNode, step: int, interval_sec: float) -> None:
    if node.client is None or not node.client.is_connected():
        return

    phase = step * node.freq_scale + node.phase_offset
    water_level = round(max(1.5, 10.5 + 7.5 * math.sin(phase)), 2)
    alert_level = compute_alert_level(water_level)

    # Analytical -dh/dt converted to signed L/min (matching firmware TANK_CROSS_SECTION_CM2 = 600)
    dh_per_min = (7.5 * node.freq_scale * math.cos(phase)) * (60.0 / max(interval_sec, 0.1))
    if abs(dh_per_min) < 0.5:
        flow_rate = 0.0
    else:
        flow_rate = round((-dh_per_min) * 600.0 / 1000.0, 2)

    if node.mode == "AUTO":
        if not node.pump_active and ((water_level >= 12.0 and flow_rate < 0.8) or alert_level == "DANGER"):
            node.pump_active = True
        elif node.pump_active and water_level <= 9.0:
            node.pump_active = False

    payload = {
        "node_id": node.node_id,
        "water_level_cm": water_level,
        "flow_rate_lpm": flow_rate,
        "pump_active": node.pump_active,
        "alert_level": alert_level,
    }
    node.client.publish(node.telemetry_topic, json.dumps(payload), qos=0)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Simulate a fleet of virtual flood monitoring nodes over MQTT."
    )
    parser.add_argument("--broker", default="localhost", help="MQTT broker host (default: localhost)")
    parser.add_argument("--port", type=int, default=1883, help="MQTT broker port (default: 1883)")
    parser.add_argument("--username", default="", help="Optional MQTT username")
    parser.add_argument("--password", default="", help="Optional MQTT password")
    parser.add_argument("--topic-prefix", default="flood_system/nodes", help="MQTT topic prefix")
    parser.add_argument("--start-index", type=int, default=3, help="Starting node index (default: 3 -> node_03)")
    parser.add_argument("--count", type=int, default=8, help="Number of virtual nodes to simulate (default: 8 -> node_03..node_10)")
    parser.add_argument("--interval", type=float, default=2.0, help="Publish interval in seconds (default: 2.0)")
    parser.add_argument("--seed-api", default="", help="Optional Backend base URL (e.g. http://localhost:5000) to seed node metadata")
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    nodes = build_nodes(args.start_index, args.count, args.topic_prefix)

    if args.seed_api:
        seed_nodes_via_api(args.seed_api, nodes)

    for node in nodes:
        attach_mqtt_client(node, args.broker, args.port, args.username, args.password)

    print(
        f"[FLEET] Running {len(nodes)} simulated nodes "
        f"({nodes[0].node_id}..{nodes[-1].node_id}) -> {args.broker}:{args.port} "
        f"(interval={args.interval}s). Press Ctrl+C to stop."
    )

    step = 0
    try:
        while True:
            for node in nodes:
                step_and_publish(node, step, args.interval)
            step += 1
            time.sleep(args.interval)
    except KeyboardInterrupt:
        print("\n[FLEET] Stopping simulated nodes...")
        for node in nodes:
            if node.client is not None:
                node.client.publish(node.status_topic, json.dumps({"status": "offline"}), qos=1, retain=True)
                node.client.loop_stop()
                node.client.disconnect()
        print("[FLEET] Shutdown complete.")


if __name__ == "__main__":
    main()
