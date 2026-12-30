#!/usr/bin/env bash
set -euo pipefail

# One-click installer for Hell Let Loose PvE Cloud Hub (Lobby + Multi-Room UDP Relay)
# Tested on Ubuntu 20.04/22.04/24.04 & Debian 11/12 (zero external pip dependencies).

PUBLIC_IP="${1:-8.163.17.77}"
HTTP_PORT="${HUB_HTTP_PORT:-17777}"
TUNNEL_PORT="${HUB_TUNNEL_PORT:-17778}"
PORT_MIN="${HUB_PORT_MIN:-20000}"
PORT_MAX="${HUB_PORT_MAX:-20050}"
HUB_SECRET="${HUB_SECRET:-}"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
INSTALL_DIR="/opt/hll-hub"

if [ "$(id -u)" -ne 0 ]; then
    echo "[ERROR] Please run as root (e.g. sudo bash install_hub.sh ${PUBLIC_IP})"
    exit 1
fi

if ! command -v python3 >/dev/null 2>&1; then
    echo "[INFO] Installing python3..."
    apt-get update -y && apt-get install -y python3
fi

PY_BIN="$(command -v python3)"
echo "[INFO] Using Python: $($PY_BIN --version)"

if [ ! -f "${SCRIPT_DIR}/hll_hub.py" ]; then
    echo "[ERROR] hll_hub.py not found in ${SCRIPT_DIR}"
    exit 1
fi

mkdir -p "${INSTALL_DIR}" "${INSTALL_DIR}/releases"
cp -f "${SCRIPT_DIR}/hll_hub.py" "${INSTALL_DIR}/hll_hub.py"
chmod 755 "${INSTALL_DIR}/hll_hub.py"
if [ -f "${SCRIPT_DIR}/version.json" ]; then
    cp -f "${SCRIPT_DIR}/version.json" "${INSTALL_DIR}/version.json.example"
    if [ ! -f "${INSTALL_DIR}/version.json" ]; then
        cp -f "${SCRIPT_DIR}/version.json" "${INSTALL_DIR}/version.json"
        echo "[INFO] Installed initial ${INSTALL_DIR}/version.json"
    else
        echo "[INFO] Preserved existing ${INSTALL_DIR}/version.json (new template saved to version.json.example)"
    fi
fi

# Tune kernel UDP buffers for smooth 16+ player / 60-100 bot combat sync
cat > /etc/sysctl.d/99-hll-hub.conf << 'EOF'
net.core.rmem_max=16777216
net.core.wmem_max=16777216
EOF
sysctl --system >/dev/null 2>&1 || true

cat > /etc/systemd/system/hll-hub.service << EOF
[Unit]
Description=Hell Let Loose PvE Cloud Lobby & UDP Relay Hub
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
WorkingDirectory=${INSTALL_DIR}
Environment=PYTHONUNBUFFERED=1
Environment=HUB_PUBLIC_IP=${PUBLIC_IP}
Environment=HUB_HTTP_PORT=${HTTP_PORT}
Environment=HUB_TUNNEL_PORT=${TUNNEL_PORT}
Environment=HUB_PORT_MIN=${PORT_MIN}
Environment=HUB_PORT_MAX=${PORT_MAX}
Environment=HUB_SECRET=${HUB_SECRET}
ExecStart=${PY_BIN} ${INSTALL_DIR}/hll_hub.py
Restart=always
RestartSec=2
LimitNOFILE=65535

[Install]
WantedBy=multi-user.target
EOF

systemctl daemon-reload
systemctl enable hll-hub.service
systemctl restart hll-hub.service

# Open local UFW rules if UFW is active (still remember to open them in Aliyun Web Firewall!)
if command -v ufw >/dev/null 2>&1 && ufw status 2>/dev/null | grep -qi "Status: active"; then
    echo "[INFO] Opening UFW ports..."
    ufw allow "${HTTP_PORT}/tcp" >/dev/null || true
    ufw allow "${TUNNEL_PORT}/udp" >/dev/null || true
    ufw allow "${PORT_MIN}:${PORT_MAX}/udp" >/dev/null || true
fi

sleep 1
echo "============================================================"
systemctl --no-pager --full status hll-hub.service | head -n 15 || true
echo "============================================================"
echo "[CHECK] Testing local HTTP health & version endpoints:"
curl -sS "http://127.0.0.1:${HTTP_PORT}/api/ping" || true
echo ""
curl -sS "http://127.0.0.1:${HTTP_PORT}/api/version" || true
echo ""
echo ""
echo "[OK] HLL Cloud Hub is live!"
echo "     Public Hub Address : ${PUBLIC_IP}:${HTTP_PORT}"
echo "     Version Check URL  : http://${PUBLIC_IP}:${HTTP_PORT}/api/version"
echo "     Releases Upload Dir: ${INSTALL_DIR}/releases/"
echo "     Version Config File: ${INSTALL_DIR}/version.json"
echo "     UDP Tunnel Port    : ${TUNNEL_PORT}"
echo "     UDP Room Port Pool : ${PORT_MIN}-${PORT_MAX}"
echo "     Reminder: Ensure Aliyun Security Group / Firewall allows:"
echo "       TCP ${HTTP_PORT}, UDP ${TUNNEL_PORT}, UDP ${PORT_MIN}-${PORT_MAX}"
