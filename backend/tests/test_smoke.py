"""Smoke tests for Flask backend API and telemetry processing."""

import os
import sys
import unittest

BACKEND_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if BACKEND_DIR not in sys.path:
    sys.path.insert(0, BACKEND_DIR)

from app import create_app, db  # noqa: E402
from app.config import Config  # noqa: E402
from app.models import AlertLog, Node, TelemetryLog  # noqa: E402
from app.services.telemetry_service import process_telemetry  # noqa: E402


class TestConfig(Config):
    TESTING = True
    SECRET_KEY = "test-secret-key"
    SQLALCHEMY_DATABASE_URI = "sqlite:///:memory:"
    FIREBASE_CRED_PATH = ""


class BackendSmokeTestCase(unittest.TestCase):
    def setUp(self):
        self.app = create_app(TestConfig, start_mqtt=False)
        self.client = self.app.test_client()

    def tearDown(self):
        with self.app.app_context():
            db.session.remove()
            db.drop_all()
            db.engine.dispose()

    def test_health_check(self):
        resp = self.client.get("/api/health")
        self.assertEqual(resp.status_code, 200)
        data = resp.get_json()
        self.assertEqual(data["status"], "ok")
        self.assertFalse(data["mqtt_connected"])

    def test_seeded_nodes(self):
        resp = self.client.get("/api/nodes")
        self.assertEqual(resp.status_code, 200)
        nodes = {item["node_id"]: item for item in resp.get_json()["nodes"]}
        self.assertIn("node_01", nodes)
        self.assertIn("node_02", nodes)
        self.assertIn("node_03", nodes)
        self.assertFalse(nodes["node_01"]["is_virtual"])
        self.assertFalse(nodes["node_02"]["is_virtual"])

    def test_alerts_only_subscribed_with_no_subscriptions(self):
        reg = self.client.post(
            "/api/auth/register",
            json={
                "username": "smoke_user",
                "email": "smoke@example.com",
                "password": "password123",
                "full_name": "Smoke User",
            },
        )
        self.assertEqual(reg.status_code, 201)
        token = reg.get_json()["token"]

        resp = self.client.get(
            "/api/alerts?only_subscribed=true",
            headers={"Authorization": f"Bearer {token}"},
        )
        self.assertEqual(resp.status_code, 200)
        self.assertEqual(resp.get_json()["alerts"], [])

    def test_process_telemetry_rounding_and_alert(self):
        with self.app.app_context():
            process_telemetry(
                {
                    "node_id": "node_01",
                    "water_level_cm": 7.56,
                    "level_rate_cm_s": 0.236,
                    "pump_active": True,
                    "alert_level": "DANGER",
                },
                retention_hours=24,
                mirror_to_virtual_nodes=False,
            )

            node = db.session.get(Node, "node_01")
            self.assertEqual(node.water_level_cm, 7.6)
            self.assertEqual(node.level_rate_cm_s, 0.24)
            self.assertTrue(node.pump_active)
            self.assertEqual(node.alert_level, "DANGER")

            telemetry_count = TelemetryLog.query.filter_by(node_id="node_01").count()
            self.assertEqual(telemetry_count, 1)

            danger_alert = AlertLog.query.filter_by(
                node_id="node_01", event_type="LEVEL_DANGER"
            ).first()
            self.assertIsNotNone(danger_alert)
            self.assertIn("7.6 cm", danger_alert.message)


if __name__ == "__main__":
    unittest.main()
