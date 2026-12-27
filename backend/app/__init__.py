import os
from flask import Flask, Response, render_template, send_from_directory
from flask_sqlalchemy import SQLAlchemy
from flask_socketio import SocketIO, join_room, leave_room
from flask_cors import CORS
from sqlalchemy import inspect, text
from app.config import Config

db = SQLAlchemy()
socketio = SocketIO(cors_allowed_origins="*", async_mode="threading")


@socketio.on("join_node")
def handle_join_node(data):
    node_id = (data or {}).get("node_id")
    if node_id:
        join_room(f"node:{node_id}")


@socketio.on("leave_node")
def handle_leave_node(data):
    node_id = (data or {}).get("node_id")
    if node_id:
        leave_room(f"node:{node_id}")


def _migrate_schema():
    inspector = inspect(db.engine)
    existing_tables = set(inspector.get_table_names())
    for table_name in ("nodes", "telemetry_logs"):
        if table_name not in existing_tables:
            continue
        columns = {col["name"] for col in inspector.get_columns(table_name)}
        if "flow_rate_lpm" in columns and "level_rate_cm_s" not in columns:
            with db.engine.begin() as conn:
                conn.execute(
                    text(
                        f"ALTER TABLE {table_name} "
                        "RENAME COLUMN flow_rate_lpm TO level_rate_cm_s"
                    )
                )


def _seed_initial_nodes():
    from app.models import Node

    default_nodes = [
        {
            "node_id": "node_01",
            "name": "Hầm chui Kim Liên",
            "location_desc": "Nút giao Xã Đàn - Giải Phóng, Đống Đa, Hà Nội",
            "latitude": 21.0075,
            "longitude": 105.8394,
            "is_virtual": False,
        },
        {
            "node_id": "node_02",
            "name": "Cống thoát nước Nguyễn Trãi",
            "location_desc": "Đường Nguyễn Trãi, Thanh Xuân, Hà Nội",
            "latitude": 20.9952,
            "longitude": 105.8124,
            "is_virtual": False,
        },
        {
            "node_id": "node_03",
            "name": "Hầm chui Trung Hòa",
            "location_desc": "Đại lộ Thăng Long - Trần Duy Hưng, Cầu Giấy, Hà Nội (Node ảo)",
            "latitude": 21.0089,
            "longitude": 105.7925,
            "is_virtual": True,
        },
    ]
    changed = False
    for item in default_nodes:
        node = db.session.get(Node, item["node_id"])
        if node is None:
            db.session.add(Node(**item, status="offline"))
            changed = True
        elif item["node_id"] == "node_02":
            # Keep existing databases in sync with the physical node inventory.
            if node.is_virtual or node.location_desc != item["location_desc"]:
                node.is_virtual = False
                node.location_desc = item["location_desc"]
                changed = True
    if changed:
        db.session.commit()


def create_app(config_class=Config, start_mqtt=True):
    frontend_dir = os.path.abspath(
        os.path.join(os.path.dirname(__file__), "..", "..", "frontend")
    )
    notifications_dir = os.path.join(frontend_dir, "notifications")
    app = Flask(
        __name__,
        template_folder=os.path.join(frontend_dir, "templates"),
        static_folder=os.path.join(frontend_dir, "static"),
        static_url_path="/static",
    )
    app.config.from_object(config_class)

    @app.get("/")
    def index():
        return render_template("index.html")

    @app.get("/firebase-messaging-sw.js")
    def firebase_messaging_sw():
        resp = send_from_directory(
            notifications_dir,
            "firebase-messaging-sw.js",
            mimetype="application/javascript",
        )
        resp.headers["Service-Worker-Allowed"] = "/"
        return resp

    @app.get("/notifications/firebase-config.js")
    def firebase_config_js():
        config_path = os.path.join(notifications_dir, "firebase-config.js")
        if os.path.exists(config_path):
            return send_from_directory(
                notifications_dir,
                "firebase-config.js",
                mimetype="application/javascript",
            )
        return Response(
            "self.FLOODWATCH_FIREBASE_CONFIG = null;\n",
            mimetype="application/javascript",
        )

    CORS(app)
    db.init_app(app)
    socketio.init_app(app)

    from app.routes.auth_api import auth_bp
    from app.routes.nodes_api import nodes_bp
    from app.routes.alerts_api import alerts_bp
    app.register_blueprint(auth_bp)
    app.register_blueprint(nodes_bp)
    app.register_blueprint(alerts_bp)

    with app.app_context():
        _migrate_schema()
        db.create_all()
        _seed_initial_nodes()

    from app.services.fcm_service import init_fcm
    init_fcm(app.config.get("FIREBASE_CRED_PATH", ""))

    if start_mqtt:
        from app.mqtt_client import mqtt_manager
        mqtt_manager.init_app(app)

    return app
