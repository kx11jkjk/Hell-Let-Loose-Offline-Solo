#!/usr/bin/env python3
"""
Hell Let Loose Offline/PvE Cloud Relay & Server Browser Hub (hll_hub.py)
Zero external dependencies (Python 3.8+ standard library asyncio).

Provides:
  1. HTTP Lobby & Auto-Update API (default TCP 17777):
     - GET  /api/ping
     - GET  /api/version
     - GET  /download/<filename>
     - GET  /api/rooms
     - POST /api/rooms/register
     - POST /api/rooms/heartbeat
     - POST /api/rooms/unregister
  2. UDP Host Tunnel & Ping Echo (default UDP 17778)
  3. Dynamic Per-Room Public UDP Relay Ports (default UDP 20000..20050)

Wire framing on UDP Tunnel port (big-endian):
  - Ping:       b"HLPG" + uint32 seq                           (8 bytes) -> echoed verbatim
  - Host Hello: b"HLHI" + uint32 sessionId + uint32 tunnelKey  (12 bytes) -> replies b"HLOK" + uint32 sessionId
  - Relay Data: b"HLDT" + uint32 sessionId + uint32 tunnelKey + uint16 clientId + payload
"""

import argparse
import asyncio
import json
import logging
import os
import secrets
import signal
import socket
import struct
import sys
import time
import urllib.parse
from typing import Dict, Optional, Tuple

MAGIC_PING = b"HLPG"
MAGIC_HELLO = b"HLHI"
MAGIC_OK = b"HLOK"
MAGIC_DATA = b"HLDT"

HDR_HELLO_STRUCT = struct.Struct("!4sII")
HDR_OK_STRUCT = struct.Struct("!4sI")
HDR_DATA_STRUCT = struct.Struct("!4sIIH")

MAX_PACKET_BYTES = 2048
ROOM_TTL_SEC = 35.0
CLIENT_TTL_SEC = 70.0
TUNNEL_TTL_SEC = 25.0
MAX_ROOMS_PER_IP = 3
SOCKET_BUF_BYTES = 4 * 1024 * 1024

logging.basicConfig(
    level=logging.INFO,
    format="[%(asctime)s] [%(levelname)s] %(message)s",
    datefmt="%Y-%m-%d %H:%M:%S",
)
log = logging.getLogger("hll-hub")


def tune_udp_socket(transport: asyncio.DatagramTransport) -> None:
    sock = transport.get_extra_info("socket")
    if not sock:
        return
    for opt in (socket.SO_RCVBUF, socket.SO_SNDBUF):
        try:
            sock.setsockopt(socket.SOL_SOCKET, opt, SOCKET_BUF_BYTES)
        except OSError:
            pass


def clean_str(val: object, max_len: int = 64, default: str = "") -> str:
    if not isinstance(val, str):
        return default
    s = "".join(ch for ch in val.strip() if ord(ch) >= 32)
    return s[:max_len]


def clamp_int(val: object, lo: int, hi: int, default: int) -> int:
    try:
        n = int(val)  # type: ignore[arg-type]
    except (TypeError, ValueError):
        return default
    return max(lo, min(hi, n))


class RoomState:
    def __init__(
        self,
        room_id: str,
        token: str,
        session_id: int,
        tunnel_key: int,
        relay_port: int,
        owner_ip: str,
        meta: dict,
    ) -> None:
        now = time.monotonic()
        self.room_id = room_id
        self.token = token
        self.session_id = session_id
        self.tunnel_key = tunnel_key
        self.relay_port = relay_port
        self.owner_ip = owner_ip
        self.created_at = now
        self.last_heartbeat = now

        # Live metadata
        self.name = clean_str(meta.get("name"), 48, "HLL PvE Room")
        self.host_name = clean_str(meta.get("hostName"), 32, "Host")
        self.map_code = clean_str(meta.get("map"), 64, "carentan_warfare")
        self.map_label = clean_str(meta.get("mapLabel"), 48, self.map_code)
        self.factions = clean_str(meta.get("factions"), 32, "")
        self.pve = bool(meta.get("pve", True))
        self.humans = clamp_int(meta.get("humans"), 0, 64, 1)
        self.max_humans = clamp_int(meta.get("maxHumans"), 2, 64, 16)
        self.bots = clamp_int(meta.get("bots"), 0, 200, 60)
        self.has_password = bool(meta.get("hasPassword", False))
        self.in_match = bool(meta.get("inMatch", False))
        self.version = clean_str(meta.get("version"), 24, "solo2")

        # Relay networking state
        self.transport: Optional[asyncio.DatagramTransport] = None
        self.host_addr: Optional[Tuple[str, int]] = None
        self.last_tunnel_seen: float = 0.0

        # Remote game clients: addr <-> uint16 client_id
        self.addr_to_cid: Dict[Tuple[str, int], int] = {}
        self.cid_to_addr: Dict[int, Tuple[str, int]] = {}
        self.cid_last_seen: Dict[int, float] = {}
        self.next_cid: int = 1
        self.bytes_in: int = 0
        self.bytes_out: int = 0

    def update_meta(self, meta: dict) -> None:
        self.last_heartbeat = time.monotonic()
        if "name" in meta:
            v = clean_str(meta.get("name"), 48)
            if v:
                self.name = v
        if "hostName" in meta:
            v = clean_str(meta.get("hostName"), 32)
            if v:
                self.host_name = v
        if "map" in meta:
            v = clean_str(meta.get("map"), 64)
            if v:
                self.map_code = v
        if "mapLabel" in meta:
            v = clean_str(meta.get("mapLabel"), 48)
            if v:
                self.map_label = v
        if "factions" in meta:
            self.factions = clean_str(meta.get("factions"), 32)
        if "pve" in meta:
            self.pve = bool(meta.get("pve"))
        if "humans" in meta:
            self.humans = clamp_int(meta.get("humans"), 0, 64, self.humans)
        if "maxHumans" in meta:
            self.max_humans = clamp_int(meta.get("maxHumans"), 2, 64, self.max_humans)
        if "bots" in meta:
            self.bots = clamp_int(meta.get("bots"), 0, 200, self.bots)
        if "hasPassword" in meta:
            self.has_password = bool(meta.get("hasPassword"))
        if "inMatch" in meta:
            self.in_match = bool(meta.get("inMatch"))
        if "version" in meta:
            v = clean_str(meta.get("version"), 24)
            if v:
                self.version = v

    def is_tunnel_ready(self, now: float) -> bool:
        return self.host_addr is not None and (now - self.last_tunnel_seen) <= TUNNEL_TTL_SEC

    def get_or_alloc_cid(self, addr: Tuple[str, int], now: float) -> Optional[int]:
        cid = self.addr_to_cid.get(addr)
        if cid is not None:
            self.cid_last_seen[cid] = now
            return cid
        # Allocate unused uint16 ID in 1..65000
        for _ in range(65000):
            cand = self.next_cid
            self.next_cid = 1 if self.next_cid >= 65000 else self.next_cid + 1
            if cand not in self.cid_to_addr:
                self.addr_to_cid[addr] = cand
                self.cid_to_addr[cand] = addr
                self.cid_last_seen[cand] = now
                return cand
        return None

    def evict_stale_clients(self, now: float) -> int:
        stale = [cid for cid, ts in self.cid_last_seen.items() if (now - ts) > CLIENT_TTL_SEC]
        for cid in stale:
            addr = self.cid_to_addr.pop(cid, None)
            if addr is not None:
                self.addr_to_cid.pop(addr, None)
            self.cid_last_seen.pop(cid, None)
        return len(stale)

    def to_public_dict(self, public_host: str, now: float) -> dict:
        return {
            "roomId": self.room_id,
            "name": self.name,
            "hostName": self.host_name,
            "map": self.map_code,
            "mapLabel": self.map_label,
            "factions": self.factions,
            "pve": self.pve,
            "humans": self.humans,
            "maxHumans": self.max_humans,
            "bots": self.bots,
            "hasPassword": self.has_password,
            "inMatch": self.in_match,
            "tunnelReady": self.is_tunnel_ready(now),
            "relayPort": self.relay_port,
            "connectAddr": f"{public_host}:{self.relay_port}",
            "version": self.version,
            "activeClients": len(self.cid_to_addr),
        }

    def close(self) -> None:
        if self.transport is not None:
            try:
                self.transport.close()
            except Exception:
                pass
            self.transport = None
        self.addr_to_cid.clear()
        self.cid_to_addr.clear()
        self.cid_last_seen.clear()


class RoomRelayProtocol(asyncio.DatagramProtocol):
    """Listens on an allocated public room UDP port (20000..20050) for remote game clients."""

    def __init__(self, hub: "HubServer", room: RoomState) -> None:
        self.hub = hub
        self.room = room

    def connection_made(self, transport: asyncio.BaseTransport) -> None:
        assert isinstance(transport, asyncio.DatagramTransport)
        self.room.transport = transport
        tune_udp_socket(transport)

    def datagram_received(self, data: bytes, addr: Tuple[str, int]) -> None:
        if not data or len(data) > MAX_PACKET_BYTES:
            return
        # Allow UDP Ping directly on room port too
        if len(data) == 8 and data[:4] == MAGIC_PING:
            if self.room.transport is not None:
                self.room.transport.sendto(data, addr)
            return
        host_addr = self.room.host_addr
        tunnel = self.hub.tunnel_transport
        if host_addr is None or tunnel is None:
            return
        now = time.monotonic()
        cid = self.room.get_or_alloc_cid(addr, now)
        if cid is None:
            return
        pkt = HDR_DATA_STRUCT.pack(MAGIC_DATA, self.room.session_id, self.room.tunnel_key, cid) + data
        tunnel.sendto(pkt, host_addr)
        self.room.bytes_in += len(data)

    def error_received(self, exc: Exception) -> None:
        pass


class HostTunnelProtocol(asyncio.DatagramProtocol):
    """Listens on UDP tunnel port (default 17778) for Host keepalives, pings, and reply packets."""

    def __init__(self, hub: "HubServer") -> None:
        self.hub = hub

    def connection_made(self, transport: asyncio.BaseTransport) -> None:
        assert isinstance(transport, asyncio.DatagramTransport)
        self.hub.tunnel_transport = transport
        tune_udp_socket(transport)

    def datagram_received(self, data: bytes, addr: Tuple[str, int]) -> None:
        dlen = len(data)
        if dlen < 8 or dlen > MAX_PACKET_BYTES + HDR_DATA_STRUCT.size:
            return
        magic = data[:4]
        if magic == MAGIC_PING:
            if dlen == 8 and self.hub.tunnel_transport is not None:
                self.hub.tunnel_transport.sendto(data, addr)
            return
        if magic == MAGIC_HELLO:
            if dlen != HDR_HELLO_STRUCT.size:
                return
            _, sess_id, tkey = HDR_HELLO_STRUCT.unpack(data)
            room = self.hub.rooms_by_session.get(sess_id)
            if room is None or room.tunnel_key != tkey:
                return
            first_bind = room.host_addr != addr
            room.host_addr = addr
            room.last_tunnel_seen = time.monotonic()
            if first_bind:
                log.info(
                    "Tunnel bound room=%s port=%d host_udp=%s:%d",
                    room.room_id,
                    room.relay_port,
                    addr[0],
                    addr[1],
                )
            if self.hub.tunnel_transport is not None:
                self.hub.tunnel_transport.sendto(HDR_OK_STRUCT.pack(MAGIC_OK, sess_id), addr)
            return
        if magic == MAGIC_DATA:
            if dlen <= HDR_DATA_STRUCT.size:
                return
            _, sess_id, tkey, cid = HDR_DATA_STRUCT.unpack_from(data, 0)
            room = self.hub.rooms_by_session.get(sess_id)
            if room is None or room.tunnel_key != tkey:
                return
            now = time.monotonic()
            room.host_addr = addr
            room.last_tunnel_seen = now
            client_addr = room.cid_to_addr.get(cid)
            if client_addr is None or room.transport is None:
                return
            room.cid_last_seen[cid] = now
            payload = data[HDR_DATA_STRUCT.size :]
            room.transport.sendto(payload, client_addr)
            room.bytes_out += len(payload)

    def error_received(self, exc: Exception) -> None:
        pass


class HubServer:
    def __init__(
        self,
        bind_ip: str,
        public_ip: str,
        http_port: int,
        tunnel_port: int,
        port_min: int,
        port_max: int,
        secret: str = "",
        version_file: str = "",
        releases_dir: str = "",
    ) -> None:
        self.bind_ip = bind_ip
        self.public_ip = public_ip.strip()
        self.http_port = http_port
        self.tunnel_port = tunnel_port
        self.port_min = port_min
        self.port_max = port_max
        self.secret = secret.strip()
        base_dir = os.path.dirname(os.path.abspath(__file__))
        self.version_file = version_file.strip() or os.path.join(base_dir, "version.json")
        self.releases_dir = os.path.abspath(releases_dir.strip() or os.path.join(base_dir, "releases"))

        self.rooms: Dict[str, RoomState] = {}
        self.rooms_by_session: Dict[int, RoomState] = {}
        self.used_ports: Dict[int, str] = {}
        self.tunnel_transport: Optional[asyncio.DatagramTransport] = None
        self.http_server: Optional[asyncio.AbstractServer] = None
        self._janitor_task: Optional[asyncio.Task] = None

    def _effective_public_host(self, req_host_header: str) -> str:
        if self.public_ip:
            return self.public_ip
        h = (req_host_header or "").strip()
        if ":" in h:
            h = h.split(":", 1)[0]
        return h or "127.0.0.1"

    def _alloc_port(self) -> Optional[int]:
        for p in range(self.port_min, self.port_max + 1):
            if p not in self.used_ports:
                return p
        return None

    def _alloc_session_id(self) -> int:
        while True:
            sid = secrets.randbits(31) + 1
            if sid not in self.rooms_by_session:
                return sid

    async def start(self) -> None:
        loop = asyncio.get_running_loop()
        await loop.create_datagram_endpoint(
            lambda: HostTunnelProtocol(self),
            local_addr=(self.bind_ip, self.tunnel_port),
        )
        self.http_server = await asyncio.start_server(
            self._handle_http_client,
            host=self.bind_ip,
            port=self.http_port,
            backlog=128,
        )
        self._janitor_task = asyncio.create_task(self._janitor_loop())
        log.info(
            "HLL Hub started: HTTP=tcp://%s:%d Tunnel=udp://%s:%d RoomPorts=%d-%d PublicIP=%s Auth=%s VersionFile=%s ReleasesDir=%s",
            self.bind_ip,
            self.http_port,
            self.bind_ip,
            self.tunnel_port,
            self.port_min,
            self.port_max,
            self.public_ip or "(auto from Host header)",
            "ON" if self.secret else "OFF (open)",
            self.version_file,
            self.releases_dir,
        )

    async def stop(self) -> None:
        if self._janitor_task is not None:
            self._janitor_task.cancel()
            try:
                await self._janitor_task
            except asyncio.CancelledError:
                pass
        for room in list(self.rooms.values()):
            self._destroy_room(room.room_id, reason="shutdown")
        if self.tunnel_transport is not None:
            self.tunnel_transport.close()
            self.tunnel_transport = None
        if self.http_server is not None:
            self.http_server.close()
            await self.http_server.wait_closed()
            self.http_server = None
        log.info("HLL Hub stopped cleanly.")

    def _destroy_room(self, room_id: str, reason: str = "") -> bool:
        room = self.rooms.pop(room_id, None)
        if room is None:
            return False
        self.rooms_by_session.pop(room.session_id, None)
        self.used_ports.pop(room.relay_port, None)
        room.close()
        log.info(
            "Room removed id=%s name=%r port=%d reason=%s tx=%dB rx=%dB",
            room.room_id,
            room.name,
            room.relay_port,
            reason,
            room.bytes_out,
            room.bytes_in,
        )
        return True

    async def _janitor_loop(self) -> None:
        while True:
            await asyncio.sleep(5.0)
            now = time.monotonic()
            expired = [rid for rid, r in self.rooms.items() if (now - r.last_heartbeat) > ROOM_TTL_SEC]
            for rid in expired:
                self._destroy_room(rid, reason="heartbeat_timeout")
            for r in self.rooms.values():
                r.evict_stale_clients(now)

    async def _create_room(self, body: dict, owner_ip: str, req_host: str) -> Tuple[int, dict]:
        if self.secret and clean_str(body.get("secret"), 128) != self.secret:
            return 403, {"ok": False, "error": "invalid_secret"}

        # Limit concurrent rooms per IP to prevent port exhaustion abuse
        owned = [r for r in self.rooms.values() if r.owner_ip == owner_ip]
        if len(owned) >= MAX_ROOMS_PER_IP:
            # Recycle oldest stale room from same IP if any hasn't heartbeated in 12s, else reject
            owned.sort(key=lambda r: r.last_heartbeat)
            if (time.monotonic() - owned[0].last_heartbeat) > 12.0:
                self._destroy_room(owned[0].room_id, reason="ip_recycle")
            else:
                return 429, {"ok": False, "error": "too_many_rooms_from_ip"}

        port = self._alloc_port()
        if port is None:
            return 503, {"ok": False, "error": "no_free_relay_ports"}

        room_id = secrets.token_hex(4)
        token = secrets.token_hex(16)
        session_id = self._alloc_session_id()
        tunnel_key = secrets.randbits(31) + 1

        room = RoomState(room_id, token, session_id, tunnel_key, port, owner_ip, body)
        loop = asyncio.get_running_loop()
        try:
            await loop.create_datagram_endpoint(
                lambda: RoomRelayProtocol(self, room),
                local_addr=(self.bind_ip, port),
            )
        except OSError as exc:
            log.error("Failed to bind room UDP port %d: %s", port, exc)
            return 500, {"ok": False, "error": f"bind_failed:{exc}"}

        self.rooms[room_id] = room
        self.rooms_by_session[session_id] = room
        self.used_ports[port] = room_id
        pub_host = self._effective_public_host(req_host)
        log.info(
            "Room registered id=%s name=%r map=%s port=%d owner=%s",
            room_id,
            room.name,
            room.map_code,
            port,
            owner_ip,
        )
        return 200, {
            "ok": True,
            "roomId": room_id,
            "token": token,
            "sessionId": session_id,
            "tunnelKey": tunnel_key,
            "relayPort": port,
            "tunnelPort": self.tunnel_port,
            "connectAddr": f"{pub_host}:{port}",
        }

    async def _handle_http_client(
        self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter
    ) -> None:
        peer = writer.get_extra_info("peername")
        peer_ip = peer[0] if isinstance(peer, tuple) and peer else "0.0.0.0"
        try:
            raw_head = await asyncio.wait_for(reader.readuntil(b"\r\n\r\n"), timeout=5.0)
        except Exception:
            writer.close()
            return

        try:
            head_text = raw_head.decode("utf-8", errors="replace")
            lines = head_text.split("\r\n")
            req_line = lines[0].split(" ")
            if len(req_line) < 2:
                await self._send_json(writer, 400, {"ok": False, "error": "bad_request"})
                return
            method = req_line[0].upper()
            path = req_line[1].split("?", 1)[0]
            headers: Dict[str, str] = {}
            for ln in lines[1:]:
                if ":" in ln:
                    k, v = ln.split(":", 1)
                    headers[k.strip().lower()] = v.strip()

            content_len = clamp_int(headers.get("content-length"), 0, 16384, 0)
            body_bytes = b""
            if content_len > 0:
                body_bytes = await asyncio.wait_for(reader.readexactly(content_len), timeout=5.0)

            req_host = headers.get("host", "")
            if method in ("GET", "HEAD") and path.startswith("/download/"):
                await self._handle_download(writer, method, path, peer_ip)
                return
            status, payload = await self._dispatch_http(method, path, body_bytes, peer_ip, req_host)
            await self._send_json(writer, status, payload)
        except Exception as exc:
            log.warning("HTTP handler error from %s: %s", peer_ip, exc)
            try:
                await self._send_json(writer, 500, {"ok": False, "error": "internal_error"})
            except Exception:
                pass
        finally:
            try:
                writer.close()
                await writer.wait_closed()
            except Exception:
                pass

    def _read_version_payload(self, req_host: str) -> dict:
        if not self.version_file or not os.path.isfile(self.version_file):
            return {
                "ok": True,
                "hasUpdateConfig": False,
                "version": "0.0.0",
                "serverTime": int(time.time()),
            }
        try:
            with open(self.version_file, "r", encoding="utf-8-sig") as fp:
                raw = json.load(fp)
            if not isinstance(raw, dict):
                raise ValueError("version.json root must be a JSON object")
        except Exception as exc:
            log.warning("Failed to parse version.json (%s): %s", self.version_file, exc)
            return {
                "ok": False,
                "error": "invalid_version_json",
                "serverTime": int(time.time()),
            }

        pub_host = self._effective_public_host(req_host)
        ver = clean_str(raw.get("version"), 32, "0.0.0")
        rel_date = clean_str(raw.get("releaseDate"), 32, "")
        title = clean_str(raw.get("title"), 96, f"HLL Offline Solo v{ver}")
        notes_raw = raw.get("notes", "")
        if isinstance(notes_raw, list):
            notes = "\n".join(str(x) for x in notes_raw)
        elif isinstance(notes_raw, str):
            notes = notes_raw
        else:
            notes = ""
        notes = notes[:4000]

        dl_url = str(raw.get("downloadUrl", "") or "").strip()
        file_name = clean_str(raw.get("fileName"), 128, "")
        file_size = clamp_int(raw.get("fileSize"), 0, 2 * 1024 * 1024 * 1024, 0)
        sha256 = clean_str(raw.get("sha256"), 128, "")
        force_upd = bool(raw.get("forceUpdate", False))

        if not dl_url and file_name:
            dl_url = "/download/" + urllib.parse.quote(file_name)
        if dl_url.startswith("/"):
            local_name = urllib.parse.unquote(dl_url[len("/download/"):]) if dl_url.startswith("/download/") else ""
            if local_name and "/" not in local_name and "\\" not in local_name:
                if not file_name:
                    file_name = local_name
                if file_size == 0:
                    fpath = os.path.join(self.releases_dir, local_name)
                    if os.path.isfile(fpath):
                        try:
                            file_size = os.path.getsize(fpath)
                        except OSError:
                            pass
            dl_url = f"http://{pub_host}:{self.http_port}{dl_url}"

        return {
            "ok": True,
            "hasUpdateConfig": True,
            "version": ver,
            "releaseDate": rel_date,
            "title": title,
            "notes": notes,
            "downloadUrl": dl_url,
            "fileName": file_name,
            "fileSize": file_size,
            "sha256": sha256,
            "forceUpdate": force_upd,
            "serverTime": int(time.time()),
        }

    async def _handle_download(
        self, writer: asyncio.StreamWriter, method: str, path: str, peer_ip: str
    ) -> None:
        raw_name = urllib.parse.unquote(path[len("/download/"):])
        if (
            not raw_name
            or "/" in raw_name
            or "\\" in raw_name
            or raw_name.startswith(".")
            or ".." in raw_name
        ):
            await self._send_json(writer, 400, {"ok": False, "error": "invalid_filename"})
            return
        full_path = os.path.abspath(os.path.join(self.releases_dir, raw_name))
        if not full_path.startswith(self.releases_dir + os.sep) or not os.path.isfile(full_path):
            await self._send_json(writer, 404, {"ok": False, "error": "file_not_found"})
            return
        try:
            fsize = os.path.getsize(full_path)
            safe_ascii = "".join(ch if (32 <= ord(ch) < 127 and ch not in '"\\;') else "_" for ch in raw_name)
            encoded_utf8 = urllib.parse.quote(raw_name, safe="")
            header = (
                "HTTP/1.1 200 OK\r\n"
                "Content-Type: application/octet-stream\r\n"
                f"Content-Length: {fsize}\r\n"
                f"Content-Disposition: attachment; filename=\"{safe_ascii}\"; filename*=UTF-8''{encoded_utf8}\r\n"
                "Cache-Control: no-cache\r\n"
                "Connection: close\r\n"
                "\r\n"
            ).encode("ascii")
            writer.write(header)
            await writer.drain()
            if method == "HEAD":
                return
            log.info("Download start file=%s size=%dB peer=%s", raw_name, fsize, peer_ip)
            with open(full_path, "rb") as fp:
                while True:
                    chunk = fp.read(65536)
                    if not chunk:
                        break
                    writer.write(chunk)
                    await writer.drain()
            log.info("Download finished file=%s peer=%s", raw_name, peer_ip)
        except Exception as exc:
            log.warning("Download interrupted file=%s peer=%s: %s", raw_name, peer_ip, exc)

    async def _dispatch_http(
        self, method: str, path: str, body_bytes: bytes, peer_ip: str, req_host: str
    ) -> Tuple[int, dict]:
        if method == "GET" and path == "/api/ping":
            return 200, {
                "ok": True,
                "hub": "hll-hub",
                "version": "1.1",
                "tunnelPort": self.tunnel_port,
                "rooms": len(self.rooms),
                "serverTime": int(time.time()),
            }

        if method == "GET" and path == "/api/version":
            payload = self._read_version_payload(req_host)
            return (200 if payload.get("ok") else 500), payload

        if method == "GET" and path == "/api/rooms":
            now = time.monotonic()
            pub_host = self._effective_public_host(req_host)
            items = [r.to_public_dict(pub_host, now) for r in self.rooms.values()]
            items.sort(key=lambda x: (not x["inMatch"], not x["tunnelReady"], -x["humans"], x["name"]))
            return 200, {
                "ok": True,
                "tunnelPort": self.tunnel_port,
                "serverTime": int(time.time()),
                "rooms": items,
            }

        if method == "POST" and path in ("/api/rooms/register", "/api/rooms/heartbeat", "/api/rooms/unregister"):
            try:
                body = json.loads(body_bytes.decode("utf-8")) if body_bytes else {}
                if not isinstance(body, dict):
                    return 400, {"ok": False, "error": "invalid_json"}
            except Exception:
                return 400, {"ok": False, "error": "invalid_json"}

            if path == "/api/rooms/register":
                return await self._create_room(body, peer_ip, req_host)

            rid = clean_str(body.get("roomId"), 32)
            tok = clean_str(body.get("token"), 64)
            room = self.rooms.get(rid)
            if room is None or not secrets.compare_digest(room.token, tok):
                return 404, {"ok": False, "error": "room_not_found"}

            if path == "/api/rooms/heartbeat":
                room.update_meta(body)
                return 200, {
                    "ok": True,
                    "roomId": rid,
                    "tunnelReady": room.is_tunnel_ready(time.monotonic()),
                    "activeClients": len(room.cid_to_addr),
                }

            if path == "/api/rooms/unregister":
                self._destroy_room(rid, reason="host_unregister")
                return 200, {"ok": True}

        return 404, {"ok": False, "error": "not_found"}

    @staticmethod
    async def _send_json(writer: asyncio.StreamWriter, status: int, obj: dict) -> None:
        reason = {
            200: "OK",
            400: "Bad Request",
            403: "Forbidden",
            404: "Not Found",
            429: "Too Many Requests",
            500: "Internal Server Error",
            503: "Service Unavailable",
        }.get(status, "OK")
        raw = json.dumps(obj, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        resp = (
            f"HTTP/1.1 {status} {reason}\r\n"
            f"Content-Type: application/json; charset=utf-8\r\n"
            f"Content-Length: {len(raw)}\r\n"
            f"Connection: close\r\n"
            f"\r\n"
        ).encode("ascii") + raw
        writer.write(resp)
        await writer.drain()


async def run_server(args: argparse.Namespace) -> None:
    hub = HubServer(
        bind_ip=args.bind,
        public_ip=args.public_ip,
        http_port=args.http_port,
        tunnel_port=args.tunnel_port,
        port_min=args.port_min,
        port_max=args.port_max,
        secret=args.secret,
        version_file=args.version_file,
        releases_dir=args.releases_dir,
    )
    await hub.start()

    stop_event = asyncio.Event()
    loop = asyncio.get_running_loop()
    for sig_name in ("SIGINT", "SIGTERM"):
        sig = getattr(signal, sig_name, None)
        if sig is not None:
            try:
                loop.add_signal_handler(sig, stop_event.set)
            except NotImplementedError:
                pass
    try:
        await stop_event.wait()
    except (KeyboardInterrupt, asyncio.CancelledError):
        pass
    finally:
        await hub.stop()


def main() -> None:
    parser = argparse.ArgumentParser(description="HLL PvE Cloud Lobby & UDP Relay Hub")
    parser.add_argument("--bind", default=os.environ.get("HUB_BIND", "0.0.0.0"))
    parser.add_argument("--public-ip", default=os.environ.get("HUB_PUBLIC_IP", ""))
    parser.add_argument("--http-port", type=int, default=int(os.environ.get("HUB_HTTP_PORT", "17777")))
    parser.add_argument("--tunnel-port", type=int, default=int(os.environ.get("HUB_TUNNEL_PORT", "17778")))
    parser.add_argument("--port-min", type=int, default=int(os.environ.get("HUB_PORT_MIN", "20000")))
    parser.add_argument("--port-max", type=int, default=int(os.environ.get("HUB_PORT_MAX", "20050")))
    parser.add_argument("--secret", default=os.environ.get("HUB_SECRET", ""))
    parser.add_argument("--version-file", default=os.environ.get("HUB_VERSION_FILE", ""))
    parser.add_argument("--releases-dir", default=os.environ.get("HUB_RELEASES_DIR", ""))
    args = parser.parse_args()
    try:
        asyncio.run(run_server(args))
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
