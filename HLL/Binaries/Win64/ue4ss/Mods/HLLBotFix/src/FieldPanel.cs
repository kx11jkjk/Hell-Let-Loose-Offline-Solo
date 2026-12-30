// Offline single-player pre-game launcher & in-game F8 overlay control panel.
// Build with Windows .NET Framework 4.x csc /codepage:65001 /target:winexe.
using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Windows.Forms;

internal static class MiniJson {
    public static string Escape(string s) {
        if (s == null) return "null";
        var sb = new StringBuilder(s.Length + 8);
        sb.Append('"');
        for (int i = 0; i < s.Length; i++) {
            char c = s[i];
            if (c == '"') sb.Append("\\\"");
            else if (c == '\\') sb.Append("\\\\");
            else if (c == '\b') sb.Append("\\b");
            else if (c == '\f') sb.Append("\\f");
            else if (c == '\n') sb.Append("\\n");
            else if (c == '\r') sb.Append("\\r");
            else if (c == '\t') sb.Append("\\t");
            else if (c < 0x20) sb.AppendFormat(CultureInfo.InvariantCulture, "\\u{0:x4}", (int)c);
            else sb.Append(c);
        }
        sb.Append('"');
        return sb.ToString();
    }

    public static object Parse(string json) {
        if (string.IsNullOrEmpty(json)) return null;
        int idx = 0;
        return ParseValue(json, ref idx);
    }

    static void SkipWs(string s, ref int i) {
        while (i < s.Length && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) i++;
    }

    static object ParseValue(string s, ref int i) {
        SkipWs(s, ref i);
        if (i >= s.Length) return null;
        char c = s[i];
        if (c == '{') return ParseObj(s, ref i);
        if (c == '[') return ParseArr(s, ref i);
        if (c == '"') return ParseStr(s, ref i);
        if (c == 't' && i + 4 <= s.Length && s.Substring(i, 4) == "true") { i += 4; return true; }
        if (c == 'f' && i + 5 <= s.Length && s.Substring(i, 5) == "false") { i += 5; return false; }
        if (c == 'n' && i + 4 <= s.Length && s.Substring(i, 4) == "null") { i += 4; return null; }
        return ParseNum(s, ref i);
    }

    static Dictionary<string, object> ParseObj(string s, ref int i) {
        var d = new Dictionary<string, object>(StringComparer.OrdinalIgnoreCase);
        i++; // '{'
        for (;;) {
            SkipWs(s, ref i);
            if (i >= s.Length) break;
            if (s[i] == '}') { i++; break; }
            if (s[i] != '"') break;
            string k = ParseStr(s, ref i);
            SkipWs(s, ref i);
            if (i >= s.Length || s[i] != ':') break;
            i++;
            object v = ParseValue(s, ref i);
            d[k] = v;
            SkipWs(s, ref i);
            if (i < s.Length && s[i] == ',') { i++; continue; }
            if (i < s.Length && s[i] == '}') { i++; break; }
            break;
        }
        return d;
    }

    static List<object> ParseArr(string s, ref int i) {
        var a = new List<object>();
        i++; // '['
        for (;;) {
            SkipWs(s, ref i);
            if (i >= s.Length) break;
            if (s[i] == ']') { i++; break; }
            a.Add(ParseValue(s, ref i));
            SkipWs(s, ref i);
            if (i < s.Length && s[i] == ',') { i++; continue; }
            if (i < s.Length && s[i] == ']') { i++; break; }
            break;
        }
        return a;
    }

    static string ParseStr(string s, ref int i) {
        var sb = new StringBuilder();
        i++; // '"'
        while (i < s.Length) {
            char c = s[i++];
            if (c == '"') break;
            if (c == '\\' && i < s.Length) {
                char e = s[i++];
                if (e == '"' || e == '\\' || e == '/') sb.Append(e);
                else if (e == 'b') sb.Append('\b');
                else if (e == 'f') sb.Append('\f');
                else if (e == 'n') sb.Append('\n');
                else if (e == 'r') sb.Append('\r');
                else if (e == 't') sb.Append('\t');
                else if (e == 'u' && i + 4 <= s.Length) {
                    int cp;
                    if (int.TryParse(s.Substring(i, 4), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out cp)) {
                        sb.Append((char)cp);
                    }
                    i += 4;
                }
            } else {
                sb.Append(c);
            }
        }
        return sb.ToString();
    }

    static double ParseNum(string s, ref int i) {
        int start = i;
        while (i < s.Length) {
            char c = s[i];
            if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E') i++;
            else break;
        }
        double val;
        if (double.TryParse(s.Substring(start, i - start), NumberStyles.Float, CultureInfo.InvariantCulture, out val)) return val;
        return 0;
    }

    public static string GetStr(Dictionary<string, object> d, string k, string defVal) {
        object o;
        if (d != null && d.TryGetValue(k, out o) && o != null) return o.ToString();
        return defVal;
    }
    public static int GetInt(Dictionary<string, object> d, string k, int defVal) {
        object o;
        if (d != null && d.TryGetValue(k, out o) && o != null) {
            if (o is double) return (int)Math.Round((double)o);
            int v;
            if (int.TryParse(o.ToString(), NumberStyles.Integer, CultureInfo.InvariantCulture, out v)) return v;
        }
        return defVal;
    }
    public static uint GetUInt(Dictionary<string, object> d, string k, uint defVal) {
        object o;
        if (d != null && d.TryGetValue(k, out o) && o != null) {
            if (o is double) {
                double dv = (double)o;
                if (dv >= 0 && dv <= uint.MaxValue) return (uint)Math.Round(dv);
            }
            uint v;
            if (uint.TryParse(o.ToString(), NumberStyles.Integer, CultureInfo.InvariantCulture, out v)) return v;
        }
        return defVal;
    }
    public static long GetLong(Dictionary<string, object> d, string k, long defVal) {
        object o;
        if (d != null && d.TryGetValue(k, out o) && o != null) {
            if (o is double) return (long)Math.Round((double)o);
            long v;
            if (long.TryParse(o.ToString(), NumberStyles.Integer, CultureInfo.InvariantCulture, out v)) return v;
        }
        return defVal;
    }
    public static bool GetBool(Dictionary<string, object> d, string k, bool defVal) {
        object o;
        if (d != null && d.TryGetValue(k, out o) && o != null) {
            if (o is bool) return (bool)o;
            if (o is double) return Math.Abs((double)o) > 0.5;
            string sv = o.ToString().Trim().ToLowerInvariant();
            if (sv == "true" || sv == "1") return true;
            if (sv == "false" || sv == "0") return false;
        }
        return defVal;
    }
}

internal sealed class HubRoomInfo {
    public string RoomId = "";
    public string Name = "";
    public string HostName = "";
    public string MapCode = "";
    public string MapLabel = "";
    public string Factions = "";
    public bool Pve = true;
    public int Humans = 1;
    public int MaxHumans = 16;
    public int Bots = 60;
    public bool HasPassword = false;
    public bool InMatch = false;
    public bool TunnelReady = false;
    public int RelayPort = 0;
    public string ConnectAddr = "";
    public string Version = "solo2";
}

internal sealed class HubHostMeta {
    public string Name = "";
    public string HostName = "";
    public string MapCode = "";
    public string MapLabel = "";
    public string Factions = "";
    public bool Pve = true;
    public int Humans = 1;
    public int MaxHumans = 16;
    public int Bots = 60;
    public bool HasPassword = false;
    public bool InMatch = false;
}

internal sealed class HubVersionInfo {
    public bool HasUpdateConfig = false;
    public string Version = "";
    public string ReleaseDate = "";
    public string Title = "";
    public string Notes = "";
    public string DownloadUrl = "";
    public string FileName = "";
    public long FileSize = 0;
    public string Sha256 = "";
    public bool ForceUpdate = false;
}

internal static class CloudHubClient {
    public const string AppVersion = "1.0.2";
    public const string DefaultHubAddress = "8.163.17.77:17777";
    public const int DefaultHttpPort = 17777;
    public const int DefaultTunnelPort = 17778;
    const int SIO_UDP_CONNRESET = -1744830452;

    public static void DisableUdpConnReset(UdpClient udp) {
        try {
            udp.Client.IOControl(SIO_UDP_CONNRESET, new byte[] { 0, 0, 0, 0 }, null);
        } catch (Exception) { }
    }

    public static void TuneUdpBuffers(UdpClient udp) {
        try { udp.Client.ReceiveBufferSize = 4 * 1024 * 1024; } catch (Exception) { }
        try { udp.Client.SendBufferSize = 4 * 1024 * 1024; } catch (Exception) { }
        DisableUdpConnReset(udp);
    }

    public static string NormalizeHubAddress(string raw) {
        string s = (raw ?? "").Trim();
        if (s.StartsWith("http://", StringComparison.OrdinalIgnoreCase)) s = s.Substring(7);
        else if (s.StartsWith("https://", StringComparison.OrdinalIgnoreCase)) s = s.Substring(8);
        int slash = s.IndexOf('/');
        if (slash >= 0) s = s.Substring(0, slash);
        s = s.Trim();
        if (s.Length == 0) return DefaultHubAddress;
        if (s.IndexOf(':') < 0) s += ":" + DefaultHttpPort.ToString(CultureInfo.InvariantCulture);
        return s;
    }

    public static bool SplitHostPort(string addr, int defaultPort, out string host, out int port) {
        host = "";
        port = defaultPort;
        string s = (addr ?? "").Trim();
        if (s.Length == 0) return false;
        int col = s.LastIndexOf(':');
        if (col > 0) {
            host = s.Substring(0, col).Trim();
            int p;
            if (int.TryParse(s.Substring(col + 1).Trim(), NumberStyles.Integer, CultureInfo.InvariantCulture, out p) && p > 0 && p <= 65535) {
                port = p;
            }
        } else {
            host = s;
        }
        return host.Length > 0;
    }

    public static string BuildMetaJson(HubHostMeta m, string roomId, string token) {
        var sb = new StringBuilder(256);
        sb.Append('{');
        bool first = true;
        Action<string, string> addRaw = delegate(string k, string rawVal) {
            if (!first) sb.Append(',');
            first = false;
            sb.Append(MiniJson.Escape(k)).Append(':').Append(rawVal);
        };
        if (!string.IsNullOrEmpty(roomId)) addRaw("roomId", MiniJson.Escape(roomId));
        if (!string.IsNullOrEmpty(token)) addRaw("token", MiniJson.Escape(token));
        addRaw("name", MiniJson.Escape(m.Name ?? "HLL PvE"));
        addRaw("hostName", MiniJson.Escape(m.HostName ?? "Host"));
        addRaw("map", MiniJson.Escape(m.MapCode ?? "carentan_warfare"));
        addRaw("mapLabel", MiniJson.Escape(m.MapLabel ?? m.MapCode ?? ""));
        addRaw("factions", MiniJson.Escape(m.Factions ?? ""));
        addRaw("pve", m.Pve ? "true" : "false");
        addRaw("humans", m.Humans.ToString(CultureInfo.InvariantCulture));
        addRaw("maxHumans", m.MaxHumans.ToString(CultureInfo.InvariantCulture));
        addRaw("bots", m.Bots.ToString(CultureInfo.InvariantCulture));
        addRaw("hasPassword", m.HasPassword ? "true" : "false");
        addRaw("inMatch", m.InMatch ? "true" : "false");
        addRaw("version", MiniJson.Escape("solo2"));
        sb.Append('}');
        return sb.ToString();
    }

    public static Dictionary<string, object> HttpJson(string method, string hubAddr, string path, string jsonBody, int timeoutMs, out int httpStatus, out string error) {
        httpStatus = 0;
        error = "";
        string norm = NormalizeHubAddress(hubAddr);
        string url = "http://" + norm + path;
        try {
            var req = (HttpWebRequest)WebRequest.Create(url);
            req.Method = method;
            req.Proxy = null; // Always bypass local HTTP proxies when talking directly to the relay hub
            req.Timeout = timeoutMs;
            req.ReadWriteTimeout = timeoutMs;
            req.KeepAlive = false;
            if (jsonBody != null && method == "POST") {
                byte[] bytes = Encoding.UTF8.GetBytes(jsonBody);
                req.ContentType = "application/json; charset=utf-8";
                req.ContentLength = bytes.Length;
                using (Stream st = req.GetRequestStream()) {
                    st.Write(bytes, 0, bytes.Length);
                }
            }
            using (var resp = (HttpWebResponse)req.GetResponse()) {
                httpStatus = (int)resp.StatusCode;
                using (var sr = new StreamReader(resp.GetResponseStream(), Encoding.UTF8)) {
                    string text = sr.ReadToEnd();
                    return MiniJson.Parse(text) as Dictionary<string, object>;
                }
            }
        } catch (WebException wex) {
            var hresp = wex.Response as HttpWebResponse;
            if (hresp != null) {
                httpStatus = (int)hresp.StatusCode;
                try {
                    using (var sr = new StreamReader(hresp.GetResponseStream(), Encoding.UTF8)) {
                        var parsed = MiniJson.Parse(sr.ReadToEnd()) as Dictionary<string, object>;
                        error = MiniJson.GetStr(parsed, "error", "HTTP " + httpStatus);
                        return parsed;
                    }
                } catch (Exception) { }
            }
            error = wex.Message;
            return null;
        } catch (Exception ex) {
            error = ex.Message;
            return null;
        }
    }

    static int nextFallbackUdpPort = 34000 + (Environment.TickCount & 0x1FFF);

    public static UdpClient CreateResilientUdpClient(IPAddress bindIp) {
        try {
            var u = new UdpClient(new IPEndPoint(bindIp, 0));
            TuneUdpBuffers(u);
            return u;
        } catch (SocketException) {
            // Fallback outside Windows dynamic range (49152-65535) in case another app (e.g. MSI.CentralServer) exhausted ephemeral UDP ports
            for (int tries = 0; tries < 256; tries++) {
                int p = 32000 + (Interlocked.Increment(ref nextFallbackUdpPort) & 0x3FFF);
                try {
                    var u = new UdpClient(new IPEndPoint(bindIp, p));
                    TuneUdpBuffers(u);
                    return u;
                } catch (SocketException) { }
            }
            throw;
        }
    }

    public static int MeasureUdpPingMs(string host, int port, int timeoutMs) {
        try {
            IPAddress[] addrs = Dns.GetHostAddresses(host);
            IPAddress ip = null;
            for (int i = 0; i < addrs.Length; i++) {
                if (addrs[i].AddressFamily == AddressFamily.InterNetwork) { ip = addrs[i]; break; }
            }
            if (ip == null) return -1;
            using (var udp = CreateResilientUdpClient(IPAddress.Any)) {
                udp.Client.ReceiveTimeout = timeoutMs;
                udp.Client.SendTimeout = timeoutMs;
                var ep = new IPEndPoint(ip, port);
                uint seq = (uint)(Environment.TickCount & 0x7FFFFFFF);
                byte[] pkt = new byte[8];
                pkt[0] = (byte)'H'; pkt[1] = (byte)'L'; pkt[2] = (byte)'P'; pkt[3] = (byte)'G';
                pkt[4] = (byte)((seq >> 24) & 0xFF);
                pkt[5] = (byte)((seq >> 16) & 0xFF);
                pkt[6] = (byte)((seq >> 8) & 0xFF);
                pkt[7] = (byte)(seq & 0xFF);
                var sw = Stopwatch.StartNew();
                udp.Send(pkt, pkt.Length, ep);
                IPEndPoint rep = new IPEndPoint(IPAddress.Any, 0);
                byte[] rcv = udp.Receive(ref rep);
                sw.Stop();
                if (rcv != null && rcv.Length == 8 && rcv[0] == (byte)'H' && rcv[1] == (byte)'L' && rcv[2] == (byte)'P' && rcv[3] == (byte)'G') {
                    return Math.Max(1, (int)sw.ElapsedMilliseconds);
                }
            }
        } catch (Exception) { }
        return -1;
    }

    public static int CompareVersions(string a, string b) {
        int[] pa = ParseVersionParts(a);
        int[] pb = ParseVersionParts(b);
        for (int i = 0; i < 4; i++) {
            if (pa[i] != pb[i]) return pa[i] < pb[i] ? -1 : 1;
        }
        return 0;
    }

    static int[] ParseVersionParts(string raw) {
        int[] parts = new int[4];
        string s = (raw ?? "").Trim();
        if (s.StartsWith("v", StringComparison.OrdinalIgnoreCase)) s = s.Substring(1).Trim();
        int dash = s.IndexOfAny(new char[] { '-', '+', ' ' });
        if (dash >= 0) s = s.Substring(0, dash);
        string[] segs = s.Split('.');
        for (int i = 0; i < segs.Length && i < 4; i++) {
            int n;
            if (int.TryParse(segs[i].Trim(), NumberStyles.Integer, CultureInfo.InvariantCulture, out n) && n >= 0) {
                parts[i] = n;
            }
        }
        return parts;
    }

    public static bool IsDirectZipUrl(string url) {
        if (string.IsNullOrEmpty(url)) return false;
        string clean = url.Trim();
        int q = clean.IndexOfAny(new char[] { '?', '#' });
        if (q >= 0) clean = clean.Substring(0, q);
        return clean.EndsWith(".zip", StringComparison.OrdinalIgnoreCase);
    }

    public static HubVersionInfo FetchLatestVersion(string hubAddr, out string error) {
        int status;
        var doc = HttpJson("GET", hubAddr, "/api/version", null, 3500, out status, out error);
        if (doc == null || !MiniJson.GetBool(doc, "ok", false)) {
            if (string.IsNullOrEmpty(error)) error = "Update server unreachable";
            return null;
        }
        error = "";
        return new HubVersionInfo {
            HasUpdateConfig = MiniJson.GetBool(doc, "hasUpdateConfig", false),
            Version = MiniJson.GetStr(doc, "version", "0.0.0").Trim(),
            ReleaseDate = MiniJson.GetStr(doc, "releaseDate", "").Trim(),
            Title = MiniJson.GetStr(doc, "title", "").Trim(),
            Notes = MiniJson.GetStr(doc, "notes", ""),
            DownloadUrl = MiniJson.GetStr(doc, "downloadUrl", "").Trim(),
            FileName = MiniJson.GetStr(doc, "fileName", "").Trim(),
            FileSize = MiniJson.GetLong(doc, "fileSize", 0),
            Sha256 = MiniJson.GetStr(doc, "sha256", "").Trim(),
            ForceUpdate = MiniJson.GetBool(doc, "forceUpdate", false)
        };
    }

    public static List<HubRoomInfo> FetchRooms(string hubAddr, out int udpPingMs, out int tunnelPort, out string error) {
        udpPingMs = -1;
        tunnelPort = DefaultTunnelPort;
        var list = new List<HubRoomInfo>();
        int status;
        var doc = HttpJson("GET", hubAddr, "/api/rooms", null, 3500, out status, out error);
        if (doc == null || !MiniJson.GetBool(doc, "ok", false)) {
            if (string.IsNullOrEmpty(error)) error = "Hub unreachable";
            return list;
        }
        tunnelPort = MiniJson.GetInt(doc, "tunnelPort", DefaultTunnelPort);
        string host;
        int hp;
        if (SplitHostPort(NormalizeHubAddress(hubAddr), DefaultHttpPort, out host, out hp)) {
            udpPingMs = MeasureUdpPingMs(host, tunnelPort, 1200);
        }
        object rawRooms;
        if (doc.TryGetValue("rooms", out rawRooms) && rawRooms is List<object>) {
            var arr = (List<object>)rawRooms;
            for (int i = 0; i < arr.Count; i++) {
                var rd = arr[i] as Dictionary<string, object>;
                if (rd == null) continue;
                list.Add(new HubRoomInfo {
                    RoomId = MiniJson.GetStr(rd, "roomId", ""),
                    Name = MiniJson.GetStr(rd, "name", "HLL PvE"),
                    HostName = MiniJson.GetStr(rd, "hostName", "Host"),
                    MapCode = MiniJson.GetStr(rd, "map", ""),
                    MapLabel = MiniJson.GetStr(rd, "mapLabel", ""),
                    Factions = MiniJson.GetStr(rd, "factions", ""),
                    Pve = MiniJson.GetBool(rd, "pve", true),
                    Humans = MiniJson.GetInt(rd, "humans", 1),
                    MaxHumans = MiniJson.GetInt(rd, "maxHumans", 16),
                    Bots = MiniJson.GetInt(rd, "bots", 0),
                    HasPassword = MiniJson.GetBool(rd, "hasPassword", false),
                    InMatch = MiniJson.GetBool(rd, "inMatch", false),
                    TunnelReady = MiniJson.GetBool(rd, "tunnelReady", false),
                    RelayPort = MiniJson.GetInt(rd, "relayPort", 0),
                    ConnectAddr = MiniJson.GetStr(rd, "connectAddr", ""),
                    Version = MiniJson.GetStr(rd, "version", "solo2")
                });
            }
        }
        error = "";
        return list;
    }

    public static byte[] BuildHelloPacket(uint sessionId, uint tunnelKey) {
        byte[] b = new byte[12];
        b[0] = (byte)'H'; b[1] = (byte)'L'; b[2] = (byte)'H'; b[3] = (byte)'I';
        WriteUInt32BE(b, 4, sessionId);
        WriteUInt32BE(b, 8, tunnelKey);
        return b;
    }

    public static byte[] BuildDataPacket(uint sessionId, uint tunnelKey, ushort clientId, byte[] payload, int payloadLen) {
        byte[] b = new byte[14 + payloadLen];
        b[0] = (byte)'H'; b[1] = (byte)'L'; b[2] = (byte)'D'; b[3] = (byte)'T';
        WriteUInt32BE(b, 4, sessionId);
        WriteUInt32BE(b, 8, tunnelKey);
        b[12] = (byte)((clientId >> 8) & 0xFF);
        b[13] = (byte)(clientId & 0xFF);
        Buffer.BlockCopy(payload, 0, b, 14, payloadLen);
        return b;
    }

    public static void WriteUInt32BE(byte[] b, int off, uint v) {
        b[off] = (byte)((v >> 24) & 0xFF);
        b[off + 1] = (byte)((v >> 16) & 0xFF);
        b[off + 2] = (byte)((v >> 8) & 0xFF);
        b[off + 3] = (byte)(v & 0xFF);
    }

    public static uint ReadUInt32BE(byte[] b, int off) {
        return ((uint)b[off] << 24) | ((uint)b[off + 1] << 16) | ((uint)b[off + 2] << 8) | b[off + 3];
    }

    public static ushort ReadUInt16BE(byte[] b, int off) {
        return (ushort)((b[off] << 8) | b[off + 1]);
    }
}

internal sealed class CloudHostRelay : IDisposable {
    sealed class PeerSlot : IDisposable {
        public readonly ushort ClientId;
        public readonly UdpClient LocalUdp;
        public long LastActiveTicks;
        public volatile bool Alive;

        public PeerSlot(ushort cid) {
            ClientId = cid;
            LocalUdp = CloudHubClient.CreateResilientUdpClient(IPAddress.Loopback);
            LastActiveTicks = DateTime.UtcNow.Ticks;
            Alive = true;
        }

        public void Dispose() {
            Alive = false;
            try { LocalUdp.Close(); } catch (Exception) { }
        }
    }

    readonly string hubAddr;
    readonly int localGamePort;
    readonly Func<HubHostMeta> metaProvider;
    readonly ConcurrentDictionary<ushort, PeerSlot> peers = new ConcurrentDictionary<ushort, PeerSlot>();
    readonly object sendLock = new object();

    volatile bool running;
    volatile bool tunnelAcked;
    UdpClient tunnelUdp;
    IPEndPoint hubTunnelEp;
    IPEndPoint localGameEp;

    public string RoomId { get; private set; }
    public string Token { get; private set; }
    public uint SessionId { get; private set; }
    public uint TunnelKey { get; private set; }
    public int RelayPort { get; private set; }
    public int TunnelPort { get; private set; }
    public string ConnectAddr { get; private set; }
    public string RoomName { get; private set; }
    public string LastError { get; private set; }
    public bool IsRunning { get { return running; } }
    public bool IsTunnelAcked { get { return tunnelAcked; } }
    public int ActiveClientCount { get { return peers.Count; } }

    public CloudHostRelay(string hubAddress, int gamePort, Func<HubHostMeta> hostMetaProvider) {
        hubAddr = CloudHubClient.NormalizeHubAddress(hubAddress);
        localGamePort = gamePort;
        metaProvider = hostMetaProvider;
        localGameEp = new IPEndPoint(IPAddress.Loopback, localGamePort);
        RoomId = "";
        Token = "";
        ConnectAddr = "";
        RoomName = "";
        LastError = "";
    }

    public bool Start(out string error) {
        error = "";
        if (!RegisterOnce(out error)) {
            LastError = error;
            return false;
        }
        string hubHost;
        int hp;
        if (!CloudHubClient.SplitHostPort(hubAddr, CloudHubClient.DefaultHttpPort, out hubHost, out hp)) {
            error = "Invalid hub address";
            LastError = error;
            return false;
        }
        IPAddress ip = null;
        try {
            IPAddress[] addrs = Dns.GetHostAddresses(hubHost);
            for (int i = 0; i < addrs.Length; i++) {
                if (addrs[i].AddressFamily == AddressFamily.InterNetwork) { ip = addrs[i]; break; }
            }
        } catch (Exception ex) {
            error = "DNS resolve failed: " + ex.Message;
            LastError = error;
            return false;
        }
        if (ip == null) {
            error = "No IPv4 address for hub host";
            LastError = error;
            return false;
        }

        hubTunnelEp = new IPEndPoint(ip, TunnelPort);
        tunnelUdp = CloudHubClient.CreateResilientUdpClient(IPAddress.Any);
        running = true;
        tunnelAcked = false;

        var recvThread = new Thread(TunnelRecvLoop) { IsBackground = true, Name = "HLLHubTunnelRecv" };
        recvThread.Start();
        SendHello();
        var hbThread = new Thread(HeartbeatLoop) { IsBackground = true, Name = "HLLHubHeartbeat" };
        hbThread.Start();
        return true;
    }

    bool RegisterOnce(out string error) {
        error = "";
        HubHostMeta m = metaProvider != null ? metaProvider() : new HubHostMeta();
        RoomName = m.Name ?? "";
        string body = CloudHubClient.BuildMetaJson(m, null, null);
        int status;
        var doc = CloudHubClient.HttpJson("POST", hubAddr, "/api/rooms/register", body, 4000, out status, out error);
        if (doc == null || !MiniJson.GetBool(doc, "ok", false)) {
            if (string.IsNullOrEmpty(error)) error = "Register failed (HTTP " + status + ")";
            return false;
        }
        RoomId = MiniJson.GetStr(doc, "roomId", "");
        Token = MiniJson.GetStr(doc, "token", "");
        SessionId = MiniJson.GetUInt(doc, "sessionId", 0);
        TunnelKey = MiniJson.GetUInt(doc, "tunnelKey", 0);
        RelayPort = MiniJson.GetInt(doc, "relayPort", 0);
        TunnelPort = MiniJson.GetInt(doc, "tunnelPort", CloudHubClient.DefaultTunnelPort);
        ConnectAddr = MiniJson.GetStr(doc, "connectAddr", "");
        if (string.IsNullOrEmpty(RoomId) || SessionId == 0 || RelayPort <= 0) {
            error = "Malformed hub register response";
            return false;
        }
        return true;
    }

    void SendTunnelBytes(byte[] pkt) {
        var u = tunnelUdp;
        var ep = hubTunnelEp;
        if (!running || u == null || ep == null) return;
        lock (sendLock) {
            try { u.Send(pkt, pkt.Length, ep); } catch (Exception) { }
        }
    }

    void SendHello() {
        uint sid = SessionId;
        uint tk = TunnelKey;
        if (sid == 0) return;
        SendTunnelBytes(CloudHubClient.BuildHelloPacket(sid, tk));
    }

    PeerSlot GetOrCreatePeer(ushort cid) {
        PeerSlot slot;
        if (peers.TryGetValue(cid, out slot) && slot.Alive) {
            Interlocked.Exchange(ref slot.LastActiveTicks, DateTime.UtcNow.Ticks);
            return slot;
        }
        var created = new PeerSlot(cid);
        if (!peers.TryAdd(cid, created)) {
            created.Dispose();
            if (peers.TryGetValue(cid, out slot) && slot.Alive) {
                Interlocked.Exchange(ref slot.LastActiveTicks, DateTime.UtcNow.Ticks);
                return slot;
            }
            return null;
        }
        var pt = new Thread(delegate() { PeerLocalRecvLoop(created); }) { IsBackground = true, Name = "HLLHubPeer_" + cid };
        pt.Start();
        return created;
    }

    void PeerLocalRecvLoop(PeerSlot slot) {
        IPEndPoint any = new IPEndPoint(IPAddress.Any, 0);
        while (running && slot.Alive) {
            try {
                byte[] reply = slot.LocalUdp.Receive(ref any);
                if (!running || !slot.Alive || reply == null || reply.Length == 0 || reply.Length > 2048) continue;
                Interlocked.Exchange(ref slot.LastActiveTicks, DateTime.UtcNow.Ticks);
                byte[] framed = CloudHubClient.BuildDataPacket(SessionId, TunnelKey, slot.ClientId, reply, reply.Length);
                SendTunnelBytes(framed);
            } catch (SocketException) {
                if (!running || !slot.Alive) break;
            } catch (ObjectDisposedException) {
                break;
            } catch (Exception) {
                if (!running || !slot.Alive) break;
            }
        }
    }

    void TunnelRecvLoop() {
        IPEndPoint any = new IPEndPoint(IPAddress.Any, 0);
        while (running) {
            try {
                var u = tunnelUdp;
                if (u == null) break;
                byte[] data = u.Receive(ref any);
                if (!running || data == null || data.Length < 8) continue;
                if (data[0] == (byte)'H' && data[1] == (byte)'L' && data[2] == (byte)'O' && data[3] == (byte)'K') {
                    if (CloudHubClient.ReadUInt32BE(data, 4) == SessionId) tunnelAcked = true;
                    continue;
                }
                if (data.Length > 14 && data[0] == (byte)'H' && data[1] == (byte)'L' && data[2] == (byte)'D' && data[3] == (byte)'T') {
                    uint sid = CloudHubClient.ReadUInt32BE(data, 4);
                    uint tk = CloudHubClient.ReadUInt32BE(data, 8);
                    if (sid != SessionId || tk != TunnelKey) continue;
                    tunnelAcked = true;
                    ushort cid = CloudHubClient.ReadUInt16BE(data, 12);
                    int plen = data.Length - 14;
                    PeerSlot slot = GetOrCreatePeer(cid);
                    if (slot == null) continue;
                    byte[] payload = new byte[plen];
                    Buffer.BlockCopy(data, 14, payload, 0, plen);
                    try { slot.LocalUdp.Send(payload, plen, localGameEp); } catch (Exception) { }
                }
            } catch (SocketException) {
                if (!running) break;
            } catch (ObjectDisposedException) {
                break;
            } catch (Exception) {
                if (!running) break;
            }
        }
    }

    void HeartbeatLoop() {
        int tick = 0;
        while (running) {
            int waitSteps = tunnelAcked ? 40 : 5;
            for (int s = 0; s < waitSteps && running; s++) Thread.Sleep(100);
            if (!running) break;
            SendHello();
            if (!tunnelAcked) continue;
            tick++;
            if (tick % 2 == 0) {
                // Evict stale client sockets (>65s idle)
                long cutoff = DateTime.UtcNow.AddSeconds(-65).Ticks;
                foreach (var kv in peers) {
                    if (Interlocked.Read(ref kv.Value.LastActiveTicks) < cutoff) {
                        PeerSlot removed;
                        if (peers.TryRemove(kv.Key, out removed)) removed.Dispose();
                    }
                }
                // HTTP heartbeat
                try {
                    HubHostMeta m = metaProvider != null ? metaProvider() : new HubHostMeta();
                    RoomName = m.Name ?? RoomName;
                    string body = CloudHubClient.BuildMetaJson(m, RoomId, Token);
                    int status;
                    string err;
                    var resp = CloudHubClient.HttpJson("POST", hubAddr, "/api/rooms/heartbeat", body, 3500, out status, out err);
                    if (status == 404) {
                        // Cloud hub restarted; transparently re-register
                        string regErr;
                        if (RegisterOnce(out regErr)) {
                            tunnelAcked = false;
                            SendHello();
                        } else {
                            LastError = regErr;
                        }
                    } else if (resp != null && MiniJson.GetBool(resp, "ok", false)) {
                        LastError = "";
                    } else if (!string.IsNullOrEmpty(err)) {
                        LastError = err;
                    }
                } catch (Exception ex) {
                    LastError = ex.Message;
                }
            }
        }
    }

    public void Stop() {
        if (!running && string.IsNullOrEmpty(RoomId)) return;
        running = false;
        string rid = RoomId;
        string tok = Token;
        RoomId = "";
        Token = "";
        if (!string.IsNullOrEmpty(rid) && !string.IsNullOrEmpty(tok)) {
            try {
                string body = "{\"roomId\":" + MiniJson.Escape(rid) + ",\"token\":" + MiniJson.Escape(tok) + "}";
                int st; string err;
                CloudHubClient.HttpJson("POST", hubAddr, "/api/rooms/unregister", body, 1800, out st, out err);
            } catch (Exception) { }
        }
        foreach (var kv in peers) {
            PeerSlot removed;
            if (peers.TryRemove(kv.Key, out removed)) removed.Dispose();
        }
        var u = tunnelUdp;
        tunnelUdp = null;
        if (u != null) {
            try { u.Close(); } catch (Exception) { }
        }
    }

    public void Dispose() {
        Stop();
    }
}

class FieldPanel : Form {
    [DllImport("user32.dll")] static extern bool RegisterHotKey(IntPtr hWnd, int id, uint fsModifiers, uint vk);
    [DllImport("user32.dll")] static extern bool UnregisterHotKey(IntPtr hWnd, int id);
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hWnd, IntPtr lpdwProcessId);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint idAttach, uint idAttachTo, bool fAttach);
    [DllImport("user32.dll")] static extern bool BringWindowToTop(IntPtr hWnd);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr hWnd);
    [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
    [DllImport("user32.dll")] static extern short GetAsyncKeyState(int vKey);
    [DllImport("user32.dll")] static extern bool ClipCursor(IntPtr lpRect);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern uint RegisterWindowMessage(string lpString);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] static extern void keybd_event(byte bVk, byte bScan, uint dwFlags, UIntPtr dwExtraInfo);

    const int WM_HOTKEY = 0x0312;
    const int HOTKEY_F8 = 1;
    const int HOTKEY_INS = 2;
    const int SW_RESTORE = 9;
    const byte VK_MENU = 0x12;
    const uint KEYEVENTF_KEYUP = 0x0002;
    static readonly uint WM_PANEL_SHOW = RegisterWindowMessage("HLL_SOLO_PANEL_SHOW");

    static readonly string root = AppDomain.CurrentDomain.BaseDirectory;
    internal static readonly string[] GameProcessNames = new[] { "HLL-Win64-Shipping", "HLLEpicGamesStore-Win64-Shipping" };
    static readonly string[] langCodes = new[] { "zh-CN", "zh-TW", "en", "ja", "ko", "de", "fr", "ru" };
    static readonly string[] langNames = new[] { "简体中文", "繁體中文", "English", "日本語", "한국어", "Deutsch", "Français", "Русский" };
    static readonly string[] roleKeys = "Rifleman Assault AutomaticRifleman Medic Support HeavyMachineGunner AntiTank Engineer Officer TankCommander Crewman ArtilleryObserver ArtillerySupport ArtilleryEngineer Spotter Sniper ArmyCommander".Split(' ');

    internal sealed class QuickMapDef {
        public readonly string Key;
        public readonly int NativeTeam1; // 1=GER, 5=DAK (ETeam 1 = Axis slot)
        public readonly int NativeTeam2; // 2=US, 3=RUS, 4=GB, 6=B8A (ETeam 2 = Allies slot)
        public QuickMapDef(string key, int nativeTeam1, int nativeTeam2) {
            Key = key; NativeTeam1 = nativeTeam1; NativeTeam2 = nativeTeam2;
        }
    }

    internal sealed class QuickLayerDef {
        public readonly string MapKey;
        public readonly string Mode;      // "war", "off", "skir", "conq"
        public readonly int Attacker;     // 0=N/A, 1=Team 1 (Axis), 2=Team 2 (Allies)
        public readonly string Weather;   // "std", "night", "day", "dusk", "morning", "rain", "overcast"
        public readonly string LevelPath;
        public QuickLayerDef(string mapKey, string mode, int attacker, string weather, string levelPath) {
            MapKey = mapKey; Mode = mode; Attacker = attacker; Weather = weather; LevelPath = levelPath;
        }
    }

    // 15 verified playable maps (matching main.lua catalog 1-to-1; Driel Allies = UK Commonwealth)
    internal static readonly QuickMapDef[] QuickMaps = new QuickMapDef[] {
        new QuickMapDef("hill400",    1, 2),
        new QuickMapDef("foy",        1, 2),
        new QuickMapDef("carentan",   1, 2),
        new QuickMapDef("kharkov",    1, 3),
        new QuickMapDef("sme",        1, 2),
        new QuickMapDef("smdm",       1, 2),
        new QuickMapDef("omaha",      1, 2),
        new QuickMapDef("kursk",      1, 3),
        new QuickMapDef("driel",      1, 4),
        new QuickMapDef("stalingrad", 1, 3),
        new QuickMapDef("utah",       1, 2),
        new QuickMapDef("phl",        1, 2),
        new QuickMapDef("hurtgen",    1, 2),
        new QuickMapDef("elalamein",  5, 6),
        new QuickMapDef("remagen",    1, 2),
    };

    // 89 verified playable cooked map layers (1-to-1 with main.lua "level" entries)
    internal static readonly QuickLayerDef[] QuickLayers = new QuickLayerDef[] {
        // Hill 400 (6)
        new QuickLayerDef("hill400", "war",  0, "std",  "/Game/Maps/hill400_warfare"),
        new QuickLayerDef("hill400", "off",  1, "std",  "/Game/Maps/hill400_offensive_ger"),
        new QuickLayerDef("hill400", "off",  2, "std",  "/Game/Maps/hill400_offensive_US"),
        new QuickLayerDef("hill400", "skir", 0, "day",  "/Game/_BNW/Maps/GER/HIL_S_1944/HIL_S_1944_Day_P_Skirmish"),
        new QuickLayerDef("hill400", "skir", 0, "dusk", "/Game/_BNW/Maps/GER/HIL_S_1944/HIL_S_1944_Dusk_P_Skirmish"),
        new QuickLayerDef("hill400", "conq", 0, "day",  "/Game/_BNW/Maps/GER/HIL_L_1944/HIL_L_1944_Conquest_Day"),
        // Foy (4)
        new QuickLayerDef("foy", "war", 0, "std",   "/Game/Maps/foy_warfare"),
        new QuickLayerDef("foy", "war", 0, "night", "/Game/Maps/foy_warfare_night"),
        new QuickLayerDef("foy", "off", 1, "std",   "/Game/Maps/foy_offensive_ger"),
        new QuickLayerDef("foy", "off", 2, "std",   "/Game/Maps/foy_offensive_us"),
        // Carentan (8)
        new QuickLayerDef("carentan", "war",  0, "std",   "/Game/Maps/carentan_warfare"),
        new QuickLayerDef("carentan", "war",  0, "night", "/Game/Maps/carentan_warfare_night"),
        new QuickLayerDef("carentan", "off",  1, "std",   "/Game/Maps/carentan_offensive_ger"),
        new QuickLayerDef("carentan", "off",  2, "std",   "/Game/Maps/carentan_offensive_us"),
        new QuickLayerDef("carentan", "skir", 0, "day",   "/Game/_BNW/Maps/FRA/CAR_S_1944/CAR_S_1944_Day_P_Skirmish"),
        new QuickLayerDef("carentan", "skir", 0, "rain",  "/Game/_BNW/Maps/FRA/CAR_S_1944/CAR_S_1944_Rain_P_Skirmish"),
        new QuickLayerDef("carentan", "skir", 0, "dusk",  "/Game/_BNW/Maps/FRA/CAR_S_1944/CAR_S_1944_Dusk_P_Skirmish"),
        new QuickLayerDef("carentan", "conq", 0, "day",   "/Game/_BNW/Maps/FRA/CAR_L_1944/CAR_L_Conquest/CAR_L_1944_Conquest_Day"),
        // Kharkov (5)
        new QuickLayerDef("kharkov", "war",  0, "std",   "/Game/Maps/kharkov_warfare"),
        new QuickLayerDef("kharkov", "war",  0, "night", "/Game/Maps/kharkov_warfare_night"),
        new QuickLayerDef("kharkov", "off",  1, "std",   "/Game/Maps/kharkov_offensive_ger"),
        new QuickLayerDef("kharkov", "off",  2, "std",   "/Game/Maps/kharkov_offensive_rus"),
        new QuickLayerDef("kharkov", "conq", 0, "day",   "/Game/_BNW/Maps/UA/KHA_L_1943/KHA_L_1943_Conquest_Day"),
        // Sainte-Mere-Eglise (8)
        new QuickLayerDef("sme", "war",  0, "std",     "/Game/Maps/stmereeglise_warfare"),
        new QuickLayerDef("sme", "war",  0, "night",   "/Game/Maps/stmereeglise_warfare_night"),
        new QuickLayerDef("sme", "off",  1, "std",     "/Game/Maps/stmereeglise_offensive_ger"),
        new QuickLayerDef("sme", "off",  2, "std",     "/Game/Maps/stmereeglise_offensive_us"),
        new QuickLayerDef("sme", "skir", 0, "day",     "/Game/_BNW/Maps/FRA/SME_S_1944/SME_S_1944_Day_P_Skirmish"),
        new QuickLayerDef("sme", "skir", 0, "morning", "/Game/_BNW/Maps/FRA/SME_S_1944/SME_S_1944_Morning_P_Skirmish"),
        new QuickLayerDef("sme", "skir", 0, "night",   "/Game/_BNW/Maps/FRA/SME_S_1944/SME_S_1944_Night_P_Skirmish"),
        new QuickLayerDef("sme", "conq", 0, "day",     "/Game/_BNW/Maps/FRA/SME_L_1944/SME_L_1944_Conquest_Day"),
        // Sainte-Marie-du-Mont (8)
        new QuickLayerDef("smdm", "war",  0, "std",   "/Game/Maps/stmariedumont_warfare"),
        new QuickLayerDef("smdm", "war",  0, "night", "/Game/Maps/stmariedumont_warfare_night"),
        new QuickLayerDef("smdm", "off",  1, "std",   "/Game/Maps/stmariedumont_off_ger"),
        new QuickLayerDef("smdm", "off",  2, "std",   "/Game/Maps/stmariedumont_off_us"),
        new QuickLayerDef("smdm", "skir", 0, "day",   "/Game/_BNW/Maps/FRA/SMDM_S_1944/SMDM_S_1944_Day_P_Skirmish"),
        new QuickLayerDef("smdm", "skir", 0, "rain",  "/Game/_BNW/Maps/FRA/SMDM_S_1944/SMDM_S_1944_Rain_P_Skirmish"),
        new QuickLayerDef("smdm", "skir", 0, "night", "/Game/_BNW/Maps/FRA/SMDM_S_1944/SMDM_S_1944_Night_P_Skirmish"),
        new QuickLayerDef("smdm", "conq", 0, "day",   "/Game/_BNW/Maps/FRA/SMDM_L_1944/SMDM_L_1944_Conquest_Day"),
        // Omaha Beach (5)
        new QuickLayerDef("omaha", "war",  0, "std",   "/Game/Maps/omahabeach_warfare"),
        new QuickLayerDef("omaha", "war",  0, "night", "/Game/Maps/omahabeach_warfare_night"),
        new QuickLayerDef("omaha", "off",  1, "std",   "/Game/Maps/omahabeach_offensive_ger"),
        new QuickLayerDef("omaha", "off",  2, "std",   "/Game/Maps/omahabeach_offensive_us"),
        new QuickLayerDef("omaha", "conq", 0, "day",   "/Game/_BNW/Maps/FRA/OMA_L_1944/OMA_L_1944_Conquest_Day"),
        // Kursk (4)
        new QuickLayerDef("kursk", "war", 0, "std",   "/Game/Maps/kursk_warfare"),
        new QuickLayerDef("kursk", "war", 0, "night", "/Game/Maps/kursk_warfare_night"),
        new QuickLayerDef("kursk", "off", 1, "std",   "/Game/Maps/kursk_offensive_ger"),
        new QuickLayerDef("kursk", "off", 2, "std",   "/Game/Maps/kursk_offensive_rus"),
        // Driel (7) — note driel_offensive_us is UK Commonwealth attacking
        new QuickLayerDef("driel", "war",  0, "std",   "/Game/Maps/driel_warfare"),
        new QuickLayerDef("driel", "war",  0, "night", "/Game/Maps/driel_warfare_night"),
        new QuickLayerDef("driel", "off",  1, "std",   "/Game/Maps/driel_offensive_ger"),
        new QuickLayerDef("driel", "off",  2, "std",   "/Game/Maps/driel_offensive_us"),
        new QuickLayerDef("driel", "skir", 0, "std",   "/Game/_BNW/Maps/NTL/DRL_S_1944/DRL_S_1944_P_Skirmish"),
        new QuickLayerDef("driel", "skir", 0, "day",   "/Game/_BNW/Maps/NTL/DRL_S_1944/DRL_S_1944_Day_P_Skirmish"),
        new QuickLayerDef("driel", "skir", 0, "night", "/Game/_BNW/Maps/NTL/DRL_S_1944/DRL_S_1944_Night_P_Skirmish"),
        // Stalingrad (6)
        new QuickLayerDef("stalingrad", "war",  0, "std",      "/Game/_BNW/Maps/RUS/STA_L_1942/STA_L_1942_Warfare"),
        new QuickLayerDef("stalingrad", "war",  0, "night",    "/Game/_BNW/Maps/RUS/STA_L_1942/STA_L_1942_Warfare_Night"),
        new QuickLayerDef("stalingrad", "off",  1, "std",      "/Game/_BNW/Maps/RUS/STA_L_1942/STA_L_1942_OffensiveGER"),
        new QuickLayerDef("stalingrad", "off",  2, "std",      "/Game/_BNW/Maps/RUS/STA_L_1942/STA_L_1942_OffensiveRUS"),
        new QuickLayerDef("stalingrad", "skir", 0, "overcast", "/Game/_BNW/Maps/RUS/STA_S_1942/STA_S_1942_P_Skirmish_Overcast"),
        new QuickLayerDef("stalingrad", "skir", 0, "dusk",     "/Game/_BNW/Maps/RUS/STA_S_1942/STA_S_1942_P_Skirmish_Dusk"),
        // Utah Beach (5)
        new QuickLayerDef("utah", "war",  0, "std",   "/Game/Maps/utahbeach_warfare"),
        new QuickLayerDef("utah", "war",  0, "night", "/Game/Maps/utahbeach_warfare_night"),
        new QuickLayerDef("utah", "off",  1, "std",   "/Game/Maps/utahbeach_offensive_ger"),
        new QuickLayerDef("utah", "off",  2, "std",   "/Game/Maps/utahbeach_offensive_us"),
        new QuickLayerDef("utah", "conq", 0, "day",   "/Game/_BNW/Maps/FRA/UTA_L_1944/UTA_L_1944_Conquest_Day"),
        // Purple Heart Lane (7)
        new QuickLayerDef("phl", "war",  0, "std",     "/Game/_BNW/Maps/FRA/PHL_L_1944/PHL_L_1944_Warfare"),
        new QuickLayerDef("phl", "war",  0, "night",   "/Game/_BNW/Maps/FRA/PHL_L_1944/PHL_L_1944_Warfare_Night"),
        new QuickLayerDef("phl", "off",  1, "std",     "/Game/_BNW/Maps/FRA/PHL_L_1944/PHL_L_1944_OffensiveGER"),
        new QuickLayerDef("phl", "off",  2, "std",     "/Game/_BNW/Maps/FRA/PHL_L_1944/PHL_L_1944_OffensiveUS"),
        new QuickLayerDef("phl", "skir", 0, "morning", "/Game/_BNW/Maps/FRA/PHL_S_1944/PHL_S_1944_Morning_P_Skirmish"),
        new QuickLayerDef("phl", "skir", 0, "rain",    "/Game/_BNW/Maps/FRA/PHL_S_1944/PHL_S_1944_Rain_P_Skirmish"),
        new QuickLayerDef("phl", "skir", 0, "night",   "/Game/_BNW/Maps/FRA/PHL_S_1944/PHL_S_1944_Night_P_Skirmish"),
        // Hurtgen Forest (4)
        new QuickLayerDef("hurtgen", "war", 0, "std",   "/Game/Maps/hurtgenforest_warfare_V2"),
        new QuickLayerDef("hurtgen", "war", 0, "night", "/Game/Maps/hurtgenforest_warfare_V2_night"),
        new QuickLayerDef("hurtgen", "off", 1, "std",   "/Game/Maps/hurtgenforest_offensive_ger"),
        new QuickLayerDef("hurtgen", "off", 2, "std",   "/Game/Maps/hurtgenforest_offensive_US"),
        // El Alamein (6)
        new QuickLayerDef("elalamein", "war",  0, "std",   "/Game/Maps/elalamein_warfare"),
        new QuickLayerDef("elalamein", "war",  0, "night", "/Game/Maps/elalamein_warfare_night"),
        new QuickLayerDef("elalamein", "off",  1, "std",   "/Game/Maps/elalamein_offensive_ger"),
        new QuickLayerDef("elalamein", "off",  2, "std",   "/Game/Maps/elalamein_offensive_CW"),
        new QuickLayerDef("elalamein", "skir", 0, "std",   "/Game/_BNW/Maps/EGY/ELA_S_1942/ELA_S_1942_P_Skirmish"),
        new QuickLayerDef("elalamein", "skir", 0, "night", "/Game/_BNW/Maps/EGY/ELA_S_1942/ELA_S_1942_Night_P_Skirmish"),
        // Remagen (6)
        new QuickLayerDef("remagen", "war",  0, "std",   "/Game/_BNW/Maps/GER/REM_L_1945/REM_L_1945_Warfare"),
        new QuickLayerDef("remagen", "war",  0, "night", "/Game/_BNW/Maps/GER/REM_L_1945/REM_L_1945_WarfareNight"),
        new QuickLayerDef("remagen", "off",  1, "std",   "/Game/_BNW/Maps/GER/REM_L_1945/REM_L_1945_OffensiveGER"),
        new QuickLayerDef("remagen", "off",  2, "std",   "/Game/_BNW/Maps/GER/REM_L_1945/REM_L_1945_OffensiveUS"),
        new QuickLayerDef("remagen", "skir", 0, "day",   "/Game/_BNW/Maps/GER/REM_S_1945/REM_S_1945_P_Skirmish_Day"),
        new QuickLayerDef("remagen", "skir", 0, "night", "/Game/_BNW/Maps/GER/REM_S_1945/REM_S_1945_P_Skirmish_Night"),
    };

    static readonly string[] StartupMovieNames = new[] {
        "BlackMatter4K", "Cover6", "ExpressionLogo", "FlixInteractive", "Team17", "Unreal", "Vivox"
    };

    // Palette
    static readonly Color ink = Color.FromArgb(24, 42, 46);
    static readonly Color muted = Color.FromArgb(78, 100, 104);
    static readonly Color accent = Color.FromArgb(12, 103, 86);
    static readonly Color accentLight = Color.FromArgb(230, 241, 238);
    static readonly Color cardBorder = Color.FromArgb(212, 223, 220);
    static readonly Color cardHeadBg = Color.FromArgb(243, 247, 246);
    static readonly Color paper = Color.FromArgb(245, 247, 245);

    // 8-language string table: [0]=zh-CN, [1]=zh-TW, [2]=en, [3]=ja, [4]=ko, [5]=de, [6]=fr, [7]=ru
    static readonly Dictionary<string, string[]> L = BuildLoc();
    static Dictionary<string, string[]> BuildLoc() {
        var d = new Dictionary<string, string[]>();
        Action<string, string, string, string, string, string, string, string, string> A =
            delegate(string k, string cn, string tw, string en, string ja, string ko, string de, string fr, string ru) {
                d[k] = new[] { cn, tw, en, ja, ko, de, fr, ru };
            };

        // Window & Header
        A("winTitle", "Hell Let Loose  |  单机控制台", "Hell Let Loose  |  單機控制台", "Hell Let Loose  |  Solo Console",
            "Hell Let Loose  |  ソロコンソール", "Hell Let Loose  |  솔로 콘솔", "Hell Let Loose  |  Solo-Konsole",
            "Hell Let Loose  |  Console Solo", "Hell Let Loose  |  Соло-консоль");
        A("bannerTitle", "单机控制台", "單機控制台", "Solo Console", "ソロコンソール", "솔로 콘솔", "Solo-Konsole", "Console Solo", "Соло-консоль");
        A("hotkeyHint", "局内按 F8 / Insert 呼出或隐藏悬浮窗", "局內按 F8 / Insert 呼出或隱藏懸浮窗", "Press F8 / Insert in-game to toggle overlay",
            "ゲーム内で F8 / Insert により表示切替", "게임 내 F8 / Insert로 오버레이 토글", "Im Spiel F8 / Einfg für Overlay",
            "F8 / Inser en jeu pour l'overlay", "F8 / Insert в игре — показать/скрыть");
        A("backToGame", "返回游戏 (F8)", "返回遊戲 (F8)", "Back (F8)", "戻る (F8)", "게임 복귀 (F8)", "Zurück (F8)", "Retour (F8)", "В игру (F8)");
        A("tipHeader",
            "单机离线控制台说明（支持 Steam / Epic 双平台）：\n• 请将本整合包解压覆盖到游戏根目录（Steam 版含 HLL.exe，Epic 版含 HLLEpicGamesStore.exe）。\n• 局外修改后点击「保存并启动单机」即可自动识别当前平台并进入游戏。\n• 局内随时按 F8 或 Insert 呼出/隐藏本面板，设置实时同步到对局（约 1 秒生效）。\n• 悬停任意 ? 图标可查看详细说明；右上角下拉框可立即切换面板与游戏内界面语言。",
            "單機離線控制台說明（支援 Steam / Epic 雙平台）：\n• 請將本整合包解壓覆蓋至遊戲根目錄（Steam 版含 HLL.exe，Epic 版含 HLLEpicGamesStore.exe）。\n• 局外修改後點擊「儲存並啟動單機」即可自動辨識當前平台並進入遊戲。\n• 局內隨時按 F8 或 Insert 呼出/隱藏本面板，設定即時同步至對局（約 1 秒生效）。\n• 游標停留在任意 ? 圖示可查看詳細說明；右上角可立即切換面板與遊戲內介面語言。",
            "Offline Solo Console Help (Steam & Epic supported):\n• Extract this mod into the game root folder (Steam: HLL.exe, Epic: HLLEpicGamesStore.exe).\n• Adjust settings before launch and click 'Save & Launch Solo' to auto-detect platform and start.\n• Press F8 or Insert anytime in-game to toggle this overlay; changes sync live (~1s).\n• Hover any '?' badge for detailed help; use the top-right dropdown to switch language immediately.",
            "オフラインソロコンソール案内（Steam / Epic 両対応）：\n• 本パックをゲーム直下フォルダ（Steam: HLL.exe / Epic: HLLEpicGamesStore.exe）へ上書き展開してください。\n• 起動前に設定を調整し「保存して起動」を押すとプラットフォームを自動判別して起動します。\n• ゲーム中はいつでも F8 / Insert で開閉でき、設定は即座に反映されます（約1秒）。\n• ? アイコンで詳細説明を表示、右上でパネルとゲーム内言語を即時切替できます。",
            "오프라인 솔로 콘솔 안내 (Steam / Epic 동시 지원):\n• 모드 파일을 게임 루트 폴더(Steam: HLL.exe, Epic: HLLEpicGamesStore.exe)에 덮어써 주세요.\n• 실행 전 설정을 조정하고 '저장 후 실행'을 클릭하면 플랫폼을 자동 감지해 실행됩니다.\n• 게임 중 언제든 F8 / Insert로 오버레이를 열고 닫을 수 있으며 설정이 실시간 반영됩니다.\n• ? 아이콘에서 상세 설명을 확인하고 우측 상단에서 언어를 즉시 전환할 수 있습니다.",
            "Offline-Solo-Konsole Hilfe (Steam & Epic unterstützt):\n• Mod in den Spiel-Hauptordner entpacken (Steam: HLL.exe, Epic: HLLEpicGamesStore.exe).\n• Einstellungen vor dem Start anpassen und 'Speichern & Starten' für automatische Plattform-Erkennung klicken.\n• Im Spiel jederzeit F8 / Einfg drücken; Änderungen wirken live (~1 Sek.).\n• Über '?' fahren für Details; oben rechts lässt sich die Sprache sofort wechseln.",
            "Aide Console Solo Hors-Ligne (Steam & Epic pris en charge) :\n• Extrayez le mod dans le dossier racine du jeu (Steam : HLL.exe, Epic : HLLEpicGamesStore.exe).\n• Modifiez vos réglages puis cliquez sur « Enregistrer et lancer » (détection auto de la plateforme).\n• Appuyez sur F8 / Inser en jeu pour afficher l'overlay ; synchronisation en direct (~1 s).\n• Survolez « ? » pour l'aide détaillée ; changez de langue en haut à droite.",
            "Справка Соло-консоли (поддержка Steam и Epic):\n• Распакуйте мод в корневую папку игры (Steam: HLL.exe, Epic: HLLEpicGamesStore.exe).\n• Настройте параметры и нажмите «Сохранить и запустить» — платформа определится автоматически.\n• Нажмите F8 или Insert в игре, чтобы открыть/скрыть панель; настройки применяются сразу (~1 с).\n• Наведите на «?» для справки; язык панели и игры мгновенно меняется справа сверху.");

        // Tabs (compact titles so all 8 tabs sit cleanly on 1 single row in 904px across all 8 languages)
        A("tabQuick", "快速开局", "快速開局", "Quick Play", "クイック", "빠른 시작", "Schnellstart", "Rapide", "Быстр. старт");
        A("tabMatch", "对局与步兵", "對局與步兵", "Match & AI", "対局・歩兵", "매치 · 보병", "Match & KI", "Match & IA", "Матч и ИИ");
        A("tabArmor", "装甲与指挥", "裝甲與指揮", "Armor & Cmd", "装甲・指揮", "기갑 · 지휘", "Panzer & Cmd", "Blindés", "Броня");
        A("tabPlayer", "玩家与地图", "玩家與地圖", "Player & Map", "プレイヤー", "플레이어", "Spieler", "Joueur", "Игрок");
        A("tabUniform", "AI 着装", "AI 著裝", "Uniforms", "AI服装", "AI 복장", "Uniformen", "Tenues", "Форма");
        A("tabPerf", "性能优化", "效能最佳化", "Performance", "性能", "성능", "Leistung", "Perf.", "Оптимиз.");
        A("tabSpawn", "刷车与兵种", "刷車與兵種", "Spawner", "車両・兵科", "차량 · 병과", "Fahrzeuge", "Véhicules", "Техника");
        A("tabScore", "实时计分板", "即時記分板", "Scoreboard", "スコア", "점수판", "Punkte", "Scores", "Счёт");

        // Card Headers
        A("hdrQuickMap", "快速开局与地图选择", "快速開局與地圖選擇", "Quick Launch & Map", "クイック開始・マップ", "빠른 시작 · 맵 선택", "Schnellstart & Karte", "Lancement & Carte", "Быстрый запуск и карта");
        A("hdrQuickFactions", "双方阵营自由对战", "雙方陣營自由對戰", "Custom Faction Matchup", "陣営カスタム対戦", "진영 자유 대결", "Eigene Fraktionen", "Factions personnalisées", "Выбор фракций");
        A("hdrSpecialModes", "特色玩法模式", "特色玩法模式", "Special Gameplay Modes", "特別ゲームモード", "특수 게임 모드", "Spezial-Spielmodi", "Modes spéciaux", "Особые режимы");
        A("hdrInfantry", "步兵与 AI 难度", "步兵與 AI 難度", "Infantry & AI", "歩兵・AI難易度", "보병 및 AI 난이도", "Infanterie & KI", "Infanterie & IA", "Пехота и ИИ");
        A("hdrTimers", "对局时长与占领速度", "對局時長與佔領速度", "Match Timers & Capture", "試合時間・占領速度", "경기 시간 및 점령", "Spielzeit & Eroberung", "Durée & Capture", "Время и захват");
        A("hdrArmor", "坦克与装甲平衡", "坦克與裝甲平衡", "Tanks & Armor Balance", "戦車・装甲バランス", "전차 및 기갑 밸런스", "Panzer & Balance", "Chars & Équilibre", "Танки и баланс");
        A("hdrAiCmd", "AI 指挥官导演", "AI 指揮官導演", "AI Commander Director", "AI指揮官ディレクター", "AI 지휘관 디렉터", "KI-Kommandant", "Commandant IA", "ИИ-командир");
        A("hdrPlayer", "玩家与装备规则", "玩家與裝備規則", "Player & Loadout", "プレイヤー・装備", "플레이어 및 장비", "Spieler & Ausrüstung", "Joueur & Équipement", "Игрок и снаряжение");
        A("hdrMap", "战术地图情报", "戰術地圖情報", "Tactical Map Intel", "戦術マップ情報", "전술 지도 정보", "Taktikkarte-Aufklärung", "Renseignement Carte", "Разведка на карте");
        A("hdrSpawnVeh", "自由刷坦克 / 载具", "自由刷坦克 / 載具", "Vehicle & Tank Spawner", "戦車・車両スポーン", "전차 / 차량 소환", "Panzer- & Fahrzeug-Spawner", "Apparition de véhicules", "Спавн танков и техники");
        A("hdrRoles", "自由切兵种 & 永久 OP", "自由切兵種 & 永久 OP", "Role Switch & Permanent OP", "兵科切替・永久OP", "병과 전환 · 영구 OP", "Rollenwechsel & Dauer-OP", "Changement rôle & OP", "Смена роли и вечный OP");

        // Tab 0 — Quick Play & Custom Factions
        A("lblQuickLaunchEn", "启动游戏直进选定战局（跳过大厅/Enlist）", "啟動遊戲直進選定戰局（跳過大廳/Enlist）", "Auto-Enter Selected Match (Skip Enlist)",
            "起動時に選択戦局へ直行（Enlist省略）", "실행 시 선택 전장 직행 (Enlist 생략)", "Direkt ins Match starten (ohne Enlist)",
            "Lancer direct en partie (sans Enlist)", "Сразу в бой (пропустить Enlist)");
        A("tipQuickLaunchEn",
            "开启后，点击底部「保存并启动单机」或「立即直进该战局」时，游戏加载完主菜单会自动直接载入下方选定的地图、模式、天气与阵营，免去手动点 Enlist 选图。\n关闭时恢复进入主菜单，可按原方式通过 Enlist 选图。",
            "開啟後，點擊底部「儲存並啟動單機」或「立即直進該戰局」時，遊戲載入完主選單會自動直接載入下方選定的地圖、模式、天氣與陣營，免去手動點 Enlist 選圖。\n關閉時恢復進入主選單，可按原方式透過 Enlist 選圖。",
            "When enabled, clicking 'Save & Launch Solo' or 'Launch Match Now' automatically loads the selected map, mode, weather, and factions on Main Menu entry without clicking Enlist.\nUncheck to boot into the regular Main Menu / Enlist browser.",
            "有効時、起動後にメインメニューから選択したマップ・モード・天候・陣営へ自動で直接開始します（Enlist操作不要）。オフにすると通常のメインメニューで待機します。",
            "활성화하면 실행 시 메인 메뉴에서 Enlist 선택 없이 아래 선택한 맵·모드·날씨·진영으로 자동 진입합니다. 해제 시 기존 메인 메뉴로 진입합니다.",
            "Aktiv: startet nach dem Laden direkt in die unten gewählte Karte/Modus/Wetter/Fraktionen ohne Enlist-Menü. Aus: normales Hauptmenü.",
            "Activé : charge automatiquement la carte, le mode, la météo et les factions sélectionnés dès le menu principal sans passer par Enlist.",
            "Если включено, при запуске игра сразу загрузит выбранную карту, режим, погоду и фракции в обход меню Enlist.");
        A("lblSkipIntroMovies", "跳过启动片头动画（Logo 影片）", "跳過啟動片頭動畫（Logo 影片）", "Skip Startup Intro Movies & Logos",
            "起動時イントロ動画・ロゴをスキップ", "시작 인트로 영상 및 로고 건너뛰기", "Intro-Videos & Logos überspringen",
            "Ignorer vidéos d'intro et logos", "Пропустить вступительные ролики");
        A("tipSkipIntroMovies",
            "无损读写 %LOCALAPPDATA%\\HLL\\Saved\\Config\\WindowsNoEditor\\Game.ini 中的 [/Script/MoviePlayer.MoviePlayerSettings] 跳过 7 个启动片头 Logo 影片（不删除或破坏游戏安装目录原文件；取消勾选即自动还原）。",
            "無損讀寫 %LOCALAPPDATA%\\HLL\\Saved\\Config\\WindowsNoEditor\\Game.ini 中的 [/Script/MoviePlayer.MoviePlayerSettings] 跳過 7 個啟動片頭 Logo 影片（不刪除或破壞遊戲安裝目錄原檔；取消勾選即自動還原）。",
            "Non-destructively updates [/Script/MoviePlayer.MoviePlayerSettings] in %LOCALAPPDATA%\\HLL\\Saved\\Config\\WindowsNoEditor\\Game.ini to skip all 7 startup logo MP4s (never deletes game files; uncheck to restore cleanly).",
            "%LOCALAPPDATA%\\HLL\\Saved\\Config\\WindowsNoEditor\\Game.ini の MoviePlayerSettings を安全に更新し7種の起動ロゴ動画をスキップします（元ファイルは無変更、オフで復元）。",
            "%LOCALAPPDATA%\\HLL\\Saved\\Config\\WindowsNoEditor\\Game.ini의 MoviePlayerSettings를 안전하게 설정해 7개 시작 로고 영상을 건너뜁니다 (원본 파일 미변경, 해제 시 복원).",
            "Schreibt sauber [/Script/MoviePlayer.MoviePlayerSettings] in %LOCALAPPDATA%\\HLL\\Saved\\Config\\WindowsNoEditor\\Game.ini, um alle 7 Intro-Logos zu überspringen (keine Spieldateien geändert; Abwählen stellt wieder her).",
            "Met à jour proprement [/Script/MoviePlayer.MoviePlayerSettings] dans Game.ini pour ignorer les 7 vidéos d'intro (sans modifier les fichiers du jeu ; décocher pour restaurer).",
            "Безопасно настраивает [/Script/MoviePlayer.MoviePlayerSettings] в Game.ini для пропуска 7 вступительных роликов (файлы игры не меняются; снятие галочки всё возвращает).");
        A("lblQuickMap", "地图", "地圖", "Map", "マップ", "맵", "Karte", "Carte", "Карта");
        A("tipQuickMap",
            "选择要直接进入的战场地图（共 15 张已验证可玩地图、89 个官方层）。切换地图后会自动刷新该图可用的模式、进攻方与天气。",
            "選擇要直接進入的戰場地圖（共 15 張已驗證可玩地圖、89 個官方層）。切換地圖後會自動更新該圖可用的模式、進攻方與天氣。",
            "Pick one of the 15 verified playable maps (89 cooked layers total). Modes, attacker side, and time/weather options update automatically for the selected map.",
            "15種のプレイ可能マップ（全89レイヤー）から選択します。選択に応じて利用可能なモード・攻撃側・天候が自動更新されます。",
            "검증된 15개 플레이 가능 맵(총 89개 레이어) 중 선택합니다. 맵 변경 시 모드·공격 진영·날씨 목록이 자동 갱신됩니다.",
            "Wähle eine der 15 spielbaren Karten (89 Layer). Modus, Angreifer und Wetter passen sich automatisch an.",
            "Choisissez l'une des 15 cartes jouables (89 couches). Modes, attaquant et météo se mettent à jour automatiquement.",
            "Выберите одну из 15 игровых карт (89 слоёв). Режимы, атакующий и погода обновляются автоматически.");
        A("lblQuickMode", "游戏模式", "遊戲模式", "Game Mode", "ゲームモード", "게임 모드", "Spielmodus", "Mode de jeu", "Режим игры");
        A("tipQuickMode",
            "当前所选地图已编译可用的游戏模式：冲突模式（Warfare）、进攻模式（Offensive）、遭遇战（Skirmish）、征服模式（Control）。",
            "目前所選地圖已編譯可用的遊戲模式：衝突模式（Warfare）、進攻模式（Offensive）、遭遇戰（Skirmish）、征服模式（Control）。",
            "Cooked game modes available on the selected map: Warfare, Offensive, Skirmish, and Control.",
            "選択マップで利用可能なゲームモード（ウォーフェア／オフェンシブ／スカーミッシュ／コントロール）。",
            "선택한 맵에서 지원되는 게임 모드 (워페어 / 오펜시브 / 스커미시 / 컨트롤).",
            "Verfügbare Spielmodi auf dieser Karte: Kriegsführung, Offensive, Scharmützel, Kontrolle.",
            "Modes disponibles sur cette carte : Guerre, Offensive, Escarmouche, Contrôle.",
            "Доступные режимы на карте: Война, Наступление, Схватка, Контроль.");
        A("lblQuickAttacker", "攻防模式进攻方", "攻防模式進攻方", "Offensive Attacker", "攻防・攻撃側", "오펜시브 공격 진영", "Offensiv-Angreifer", "Attaquant (Off.)", "Атакующий (Наступл.)");
        A("tipQuickAttacker",
            "仅在「进攻模式」下启用：选择由阵营 1（轴心位）还是阵营 2（盟军位）发起进攻。若右侧自定义了阵营，此处会实时显示自定义后的进攻阵营名称。",
            "僅在「進攻模式」下啟用：選擇由陣營 1（軸心位）還是陣營 2（盟軍位）發起進攻。若右側自訂了陣營，此處會即時顯示自訂後的進攻陣營名稱。",
            "Enabled only in Offensive mode: selects whether Team 1 (Axis slot) or Team 2 (Allies slot) attacks. Live-displays any custom factions chosen on the right.",
            "オフェンシブ時のみ有効：陣営1（枢軸枠）または陣営2（連合枠）のどちらが攻撃側になるか選択します。右で陣営を変更すると表示名も連動します。",
            "오펜시브 모드에서만 활성화됩니다. 진영 1(추축 슬롯)과 진영 2(연합 슬롯) 중 공격측을 선택하며 우측 커스텀 진영과 연동됩니다.",
            "Nur im Offensiv-Modus aktiv: wählt, ob Team 1 (Achse-Slot) oder Team 2 (Alliierte-Slot) angreift. Zeigt rechts gewählte Fraktionen live an.",
            "Actif uniquement en mode Offensive : choisit si l'équipe 1 (slot Axe) ou 2 (slot Alliés) attaque, reflétant vos factions choisies à droite.",
            "Активно только в «Наступлении»: выбор атакующей стороны (Команда 1 или Команда 2) с учётом выбранных справа фракций.");
        A("lblQuickWeather", "天气与时间（昼夜）", "天氣與時間（晝夜）", "Time & Weather", "時間帯・天候", "시간대 · 날씨", "Tageszeit & Wetter", "Heure & Météo", "Время и погода");
        A("tipQuickWeather",
            "当前地图与模式下已实装的昼夜与天气变体（如标准/白天、夜间、黄昏、清晨、雨天、阴天）。",
            "目前地圖與模式下已實裝的晝夜與天氣變體（如標準/白天、夜間、黃昏、清晨、雨天、陰天）。",
            "Available cooked time-of-day and weather variants for this map & mode (Standard/Day, Night, Dusk, Morning, Rain, Overcast).",
            "選択したマップとモードで利用可能な昼夜・天候バリエーション（標準・昼・夜・夕暮れ・早朝・雨・曇天）。",
            "선택한 맵과 모드에서 지원되는 주야간 및 날씨 변형 (표준/주간/야간/황혼/새벽/우천/흐림).",
            "Verfügbare Tageszeit- und Wettervarianten für Karte & Modus (Standard/Tag, Nacht, Dämmerung, Morgen, Regen, Bewölkt).",
            "Variantes d'heure et de météo disponibles pour cette carte et ce mode (Standard/Jour, Nuit, Crépuscule, Matin, Pluie, Couvert).",
            "Доступные варианты времени суток и погоды для карты и режима (Стандарт/День, Ночь, Сумерки, Утро, Дождь, Пасмурно).");
        A("btnQuickLaunch", "立即直进该战局", "立即直進該戰局", "Launch Match Now", "今すぐ戦局へ開始", "선택 전장 바로 시작", "Match jetzt starten", "Lancer cette partie", "Сразу в этот бой");
        A("tipQuickLaunch",
            "保存全部设置与阵营配置：\n• 若游戏未启动：自动更新片头跳过配置并启动单机游戏，直接进入上方选定的战局。\n• 若游戏已在运行（主菜单或局内）：无需重启游戏，直接切换/载入所选战局与新阵营！",
            "儲存全部設定與陣營配置：\n• 若遊戲未啟動：自動更新片頭跳過配置並啟動單機遊戲，直接進入上方選定的戰局。\n• 若遊戲已在執行（主選單或局內）：無需重啟遊戲，直接切換/載入所選戰局與新陣營！",
            "Saves all settings & factions:\n• If game is closed: syncs skip-intro config and launches straight into the selected match.\n• If game is already running (Main Menu or in-match): travels straight to the selected map/mode/factions live without restarting!",
            "全設定と陣営を保存：\n• ゲーム未起動時：イントロスキップを反映して起動し選択戦局へ直行。\n• 起動中（メニューまたは対局中）：再起動不要で選択マップ・陣営へ即時移動！",
            "모든 설정과 진영 저장:\n• 게임 미실행 시: 인트로 스킵 적용 후 실행하여 선택 전장으로 직행.\n• 게임 실행 중(메뉴/전투 중): 재시작 없이 선택 맵·진영으로 즉시 전환!",
            "Speichert alle Einstellungen & Fraktionen:\n• Spiel geschlossen: startet direkt ins gewählte Match.\n• Spiel läuft (Menü/Match): wechselt live ohne Neustart direkt in Karte & Fraktionen!",
            "Enregistre tout :\n• Jeu fermé : lance directement la partie choisie.\n• Jeu déjà ouvert (menu/match) : bascule aussitôt sur la carte et les factions choisies sans redémarrer !",
            "Сохраняет настройки и фракции:\n• Игра закрыта: запускает сразу в выбранный бой.\n• Игра запущена (меню или матч): мгновенно переходит на выбранную карту и фракции без перезапуска!");
        A("quickLaunchHint",
            "支持局外一键启动直进，也支持局内按 F8 随时换图与切换双方阵营",
            "支援局外一鍵啟動直進，也支援局內按 F8 隨時換圖與切換雙方陣營",
            "Works before launch or in-match via F8 to switch maps & factions live",
            "起動前の直行開始にも、試合中F8からの即時マップ・陣営切替にも対応",
            "실행 전 바로 시작 및 게임 중 F8에서 실시간 맵·진영 전환 모두 지원",
            "Startet direkt von außen oder wechselt per F8 live Karte & Fraktionen",
            "Lance directement ou change de carte/factions en jeu via F8",
            "Запускает сразу в бой или меняет карту и фракции в игре по F8");
        A("quickNonOff", "—（仅进攻模式可用）", "—（僅進攻模式可用）", "— (Offensive mode only)", "—（攻防モードのみ）", "— (오펜시브 전용)", "— (Nur Offensive)", "— (Mode Offensive seul.)", "— (Только Наступление)");
        A("quickAtk1Fmt", "阵营 1 进攻 — {0}", "陣營 1 進攻 — {0}", "Team 1 Attacks — {0}", "陣営1 攻撃 — {0}", "진영 1 공격 — {0}", "Team 1 greift an — {0}", "Équipe 1 attaque — {0}", "Атака Ком. 1 — {0}");
        A("quickAtk2Fmt", "阵营 2 进攻 — {0}", "陣營 2 進攻 — {0}", "Team 2 Attacks — {0}", "陣営2 攻撃 — {0}", "진영 2 공격 — {0}", "Team 2 greift an — {0}", "Équipe 2 attaque — {0}", "Атака Ком. 2 — {0}");
        A("quickNativeFmt", "地图默认：{0} (阵营1)  VS  {1} (阵营2)", "地圖預設：{0} (陣營1)  VS  {1} (陣營2)", "Map Default: {0} (T1)  VS  {1} (T2)",
            "標準陣営：{0} (陣営1)  VS  {1} (陣営2)", "맵 기본: {0} (진영1)  VS  {1} (진영2)", "Karten-Std.: {0} (T1)  VS  {1} (T2)",
            "Défaut carte : {0} (É1)  VS  {1} (É2)", "По карте: {0} (К1)  VS  {1} (К2)");
        A("quickMatchupFmt", "当前对战：{0}  VS  {1}", "目前對戰：{0}  VS  {1}", "Matchup: {0}  VS  {1}",
            "対戦：{0}  VS  {1}", "대결: {0}  VS  {1}", "Duell: {0}  VS  {1}", "Duel : {0}  VS  {1}", "Бой: {0}  VS  {1}");
        A("quickCivilTag", " [内战]", " [內戰]", " [Civil War]", " [内戦]", " [내전]", " [Bürgerkrieg]", " [Guerre civile]", " [Гражд. война]");
        A("quickLayerFmt", "层路径: {0}\n模式: {1}  ·  变体: {2}", "層路徑: {0}\n模式: {1}  ·  變體: {2}", "Layer: {0}\nMode: {1}  ·  Variant: {2}",
            "レイヤー: {0}\nモード: {1}  ·  天候: {2}", "레이어: {0}\n모드: {1}  ·  변형: {2}", "Layer: {0}\nModus: {1}  ·  Variante: {2}",
            "Couche : {0}\nMode : {1}  ·  Variante : {2}", "Слой: {0}\nРежим: {1}  ·  Вариант: {2}");
        A("lblFactionTeam1", "阵营 1（原轴心位）", "陣營 1（原軸心位）", "Team 1 Faction (Axis Slot)", "陣営 1（枢軸枠）", "진영 1 (추축 슬롯)", "Team 1 Fraktion (Achse-Slot)", "Faction Équipe 1 (Axe)", "Фракция Ком. 1 (Ось)");
        A("lblFactionTeam2", "阵营 2（原盟军位）", "陣營 2（原盟軍位）", "Team 2 Faction (Allies Slot)", "陣営 2（連合枠）", "진영 2 (연합 슬롯)", "Team 2 Fraktion (Alliierte-Slot)", "Faction Équipe 2 (Alliés)", "Фракция Ком. 2 (Союзн.)");
        A("tipFactionTeam1",
            "自由覆盖阵营 1（原轴心位）的出战国家（武器、兵种套装、制服、坦克/自火池、驻军点与指挥官技能全套切换）。选「默认（随地图）」沿用历史阵营；与阵营 2 选相同国家即可打内战！下次开局或点左侧「立即直进该战局」生效。",
            "自由覆蓋陣營 1（原軸心位）的出戰國家（武器、兵種套裝、制服、坦克/自火池、駐軍點與指揮官技能全套切換）。選「預設（隨地圖）」沿用歷史陣營；與陣營 2 選相同國家即可打內戰！下次開局或點左側「立即直進該戰局」生效。",
            "Override Team 1 (Axis slot) to any faction — swaps weapons, loadouts, uniforms, tank/SPG pools, garrisons, and commander abilities. Pick 'Map Default' for historical side, or pick the same faction as Team 2 for Civil War! Applies on match load / map travel.",
            "陣営1（枢軸枠）を任意の陣営へ変更（武器・装備・軍服・戦車/自走砲・指揮官支援を一括切替）。陣営2と同じ陣営で内戦も可能！次の出撃または左の即時開始で反映。",
            "진영 1(추축 슬롯)을 원하는 진영으로 변경합니다(무기·장비·군복·전차/자주포·지휘관 스킬 전체 전환). 진영 2와 같게 설정하면 내전 가능! 다음 경기 또는 좌측 바로 시작으로 적용.",
            "Überschreibt Team 1 (Achse-Slot) mit beliebiger Fraktion (Waffen, Uniformen, Panzer/SPGs, Kommandant). Gleiche Fraktion wie Team 2 = Bürgerkrieg! Wirkt beim Kartenstart.",
            "Remplace l'équipe 1 (slot Axe) par n'importe quelle faction (armes, uniformes, chars/automoteurs, commandant). Même faction que l'équipe 2 = guerre civile ! Appliqué au chargement.",
            "Заменяет Команду 1 (слот Оси) любой фракцией (оружие, форма, танки/САУ, командир). Одинаковая фракция с Ком. 2 = гражданская война! Применяется при загрузке карты.");
        A("tipFactionTeam2",
            "自由覆盖阵营 2（原盟军位）的出战国家（支持美苏热战、英苏对抗、德美互换、美军内战、德军内战等任意组合）。选「默认（随地图）」沿用历史阵营；下次开局或点左侧「立即直进该战局」生效。",
            "自由覆蓋陣營 2（原盟軍位）的出戰國家（支援美蘇熱戰、英蘇對抗、德美互換、美軍內戰、德軍內戰等任意組合）。選「預設（隨地圖）」沿用歷史陣營；下次開局或點左側「立即直進該戰局」生效。",
            "Override Team 2 (Allies slot) to any faction — enables US vs USSR, UK vs USSR, swapped Axis/Allies, or Civil Wars (US vs US, GER vs GER, etc.). Pick 'Map Default' for historical side; applies on match load / map travel.",
            "陣営2（連合枠）を任意の陣営へ変更（米ソ戦・英ソ戦・同陣営内戦など自由自在）。次の出撃または左の即時開始で反映。",
            "진영 2(연합 슬롯)를 원하는 진영으로 변경합니다(미소전·영소전·내전 등 자유 조합). 다음 경기 또는 좌측 바로 시작으로 적용.",
            "Überschreibt Team 2 (Alliierte-Slot) mit beliebiger Fraktion (z. B. US vs UdSSR, UK vs UdSSR oder Bürgerkrieg). Wirkt beim Kartenstart.",
            "Remplace l'équipe 2 (slot Alliés) par n'importe quelle faction (US vs URSS, RU vs URSS, guerres civiles). Appliqué au chargement.",
            "Заменяет Команду 2 (слот Союзников) любой фракцией (США против СССР, Британия против СССР или гражданская война). Применяется при загрузке карты.");
        A("factionItems",
            "默认（随地图）|德军 (GER)|美军 (US)|苏军 (USSR)|英军 (UK)|德军非洲军 (DAK)|英军第八集团军 (B8A)",
            "預設（隨地圖）|德軍 (GER)|美軍 (US)|蘇軍 (USSR)|英軍 (UK)|德軍非洲軍 (DAK)|英軍第八集團軍 (B8A)",
            "Map Default|Germany (GER)|United States (US)|Soviet Union (USSR)|British Forces (UK)|Afrika Korps (DAK)|British 8th Army (B8A)",
            "マップ標準|ドイツ軍 (GER)|アメリカ軍 (US)|ソ連軍 (USSR)|イギリス軍 (UK)|ドイツアフリカ軍団 (DAK)|英第8軍 (B8A)",
            "맵 기본값|독일군 (GER)|미군 (US)|소련군 (USSR)|영국군 (UK)|아프리카 군단 (DAK)|영 제8군 (B8A)",
            "Karten-Standard|Deutschland (GER)|USA (US)|Sowjetunion (USSR)|Großbritannien (UK)|Afrikakorps (DAK)|Brit. 8. Armee (B8A)",
            "Défaut carte|Allemagne (GER)|États-Unis (US)|URSS (USSR)|Royaume-Uni (UK)|Afrika Korps (DAK)|8e Armée Brit. (B8A)",
            "По карте|Германия (GER)|США (US)|СССР (USSR)|Британия (UK)|Корпус «Африка» (DAK)|8-я армия ВБ (B8A)");
        A("factionShortItems",
            "默认|德军|美军|苏军|英军|非洲军|英第8军",
            "預設|德軍|美軍|蘇軍|英軍|非洲軍|英第8軍",
            "Default|GER|US|USSR|UK|DAK|B8A",
            "標準|ドイツ|米軍|ソ連|英軍|DAK|英第8軍",
            "기본|독일|미군|소련|영국|DAK|영제8군",
            "Std.|GER|US|UdSSR|UK|DAK|B8A",
            "Déf.|GER|US|URSS|UK|DAK|B8A",
            "Умолч.|Герм.|США|СССР|ВБ|ДАК|8-я арм.");
        A("lblFactionPresets", "一键热门对战预设", "一鍵熱門對戰預設", "Quick Matchup Presets", "クイック対戦プリセット", "빠른 대결 프리셋", "Schnell-Presets", "Préréglages rapides", "Быстрые пресеты");
        A("btnFacReset", "恢复默认", "恢復預設", "Map Default", "マップ標準", "맵 기본값", "Standard", "Défaut", "По карте");
        A("btnFacSwap", "互换阵营", "互換陣營", "Swap Sides", "陣営を入替", "진영 교대", "Tauschen", "Inverser", "Поменять");
        A("btnFacUsRus", "美军 VS 苏军", "美軍 VS 蘇軍", "US vs USSR", "米軍 VS ソ連軍", "미군 VS 소련군", "US vs UdSSR", "US vs URSS", "США vs СССР");
        A("btnFacUkRus", "英军 VS 苏军", "英軍 VS 蘇軍", "UK vs USSR", "英軍 VS ソ連軍", "영국군 VS 소련군", "UK vs UdSSR", "RU vs URSS", "ВБ vs СССР");
        A("quickFactionNote",
            "说明：\n• 支持跨战区（美苏/英苏/德美互换）与同阵营内战（美VS美、德VS德）。\n• 阵营 1/2 保持独立敌我识别；内战时 AI 制服自动错开款式便于区分。\n• 切换后点击左侧「立即直进该战局」或下次进图生效（兼容 Enlist）。",
            "說明：\n• 支援跨戰區（美蘇/英蘇/德美互換）與同陣營內戰（美VS美、德VS德）。\n• 陣營 1/2 保持獨立敵我識別；內戰時 AI 制服自動錯開款式便於區分。\n• 切換後點擊左側「立即直進該戰局」或下次進圖生效（相容 Enlist）。",
            "Notes:\n• Mix any cross-theater matchup (US vs USSR, UK vs USSR) or Civil War on any map.\n• Team 1 & 2 keep independent IFF & markers; AI uniforms auto-offset in Civil War.\n• Applies on match load via 'Launch Match Now' or Enlist.",
            "説明：\n• 任意の陣営対決（米ソ・英ソ）や同陣営内戦に対応。\n• 陣営1/2の敵味方判定は独立維持（内戦時はAI軍服が自動差別化）。\n• 左の「今すぐ戦局へ開始」または次回出撃で反映。",
            "안내:\n• 미소전·영소전 및 동진영 내전을 모든 맵에서 지원합니다.\n• 진영 1/2 피아식별은 독립 유지되며 내전 시 AI 군복이 자동 구분됩니다.\n• '선택 전장 바로 시작' 또는 다음 경기 진입 시 적용됩니다.",
            "Hinweise:\n• Beliebige Paarungen (US/UK vs UdSSR) oder Bürgerkriege auf jeder Karte.\n• Team 1 & 2 behalten saubere Freund-Feind-Erkennung; KI-Uniformen variieren.\n• Wirkt beim Start über 'Match jetzt starten' oder Enlist.",
            "Notes :\n• Tous duels (US/RU vs URSS) et guerres civiles possibles sur toute carte.\n• Équipes 1 et 2 gardent un IFF indépendant ; tenues IA variées en guerre civile.\n• S'applique au chargement via « Lancer cette partie » ou Enlist.",
            "Примечания:\n• Любые пары (США/ВБ vs СССР) и гражданские войны на любой карте.\n• Команды 1 и 2 сохраняют свой/чужой; форма ИИ различается в гражд. войне.\n• Применяется при запуске или переходе на карту.");

        // Equal Special Modes Switcher & Twin Sub-Cards (Normal / Zombie Mod / Tank Battle)
        A("modeBtnNormal", "常规战场", "常規戰場", "Normal Battle", "通常戦", "일반 전투", "Normal", "Normal", "Обычный");
        A("modeBtnZombie", "丧尸模式", "喪屍模式", "Zombie Mod", "ゾンビモード", "좀비 모드", "Zombie-Modus", "Mode Zombie", "Зомби-мод");
        A("modeBtnTankBattle", "坦克会战", "坦克會戰", "Tank Battle", "戦車会戦", "전차 대전", "Panzergefecht", "Bataille chars", "Танковый бой");
        A("cardZombieTitle", "丧尸模式", "喪屍模式", "Zombie Mod", "ゾンビ", "좀비 모드", "Zombie", "Zombie", "Зомби");
        A("cardTankBattleTitle", "坦克会战", "坦克會戰", "Tank Battle", "戦車会戦", "전차 대전", "Panzergefecht", "Bataille chars", "Танковый бой");
        A("modeStateOn", "已启用", "已啟用", "ACTIVE", "有効", "활성", "AKTIV", "ACTIF", "ВКЛ");
        A("modeStateOff", "未启用", "未啟用", "OFF", "オフ", "꺼짐", "AUS", "OFF", "ВЫКЛ");
        A("zombieTagShort",
            "近战尸潮 · 禁载具指挥 · 极速占点",
            "近戰屍潮 · 禁載具指揮 · 極速佔點",
            "Melee horde · No veh/cmd · Fast cap",
            "近接軍団 · 車両/指揮不可 · 速占",
            "근접 떼 · 차량/지휘금지 · 속점",
            "Nahkampf · Ohne Fzg/Cmd · Schnell",
            "Mêlée · Sans véh/cmd · Cap. rapide",
            "Ближн. бой · Без техн. · Быстр. захв.");
        A("tankBattleTagShort",
            "纯AI装甲 · 四格3倍/条带占点",
            "純AI裝甲 · 四格3倍/條帶佔點",
            "AI armor · 4-grid 3x / strip cap",
            "AI装甲 · 4格3倍/帯域占領",
            "AI 기갑 · 4격자 3배/구역 점령",
            "KI-Panzer · 4-Feld 3x / Sektor",
            "Chars IA · 4-cases 3x / bande",
            "Танки ИИ · 4-кв. 3x / полоса");

        // Zombie Mod (Melee-only horde rush, no vehicles/commander, faster capture)
        A("lblZombieTeam", "丧尸模式（阵营分配）", "喪屍模式（陣營分配）", "Zombie Mod (Sides)", "ゾンビモード（陣営）", "좀비 모드 (진영)", "Zombie-Modus (Seiten)", "Mode Zombie (Camps)", "Зомби-мод (стороны)");
        A("tipZombieTeam",
            "开启丧尸模式并指定哪一方为丧尸、另一方为人类（兼容全部攻防/冲突地图，局内 F8 也可实时切换）：\n• 丧尸方仅拿近战武器（工兵铲/匕首）攻击，禁止开载具与使用任何指挥官技能（轰炸/炮击等）。\n• 丧尸 AI 采用无脑高分散冲锋逻辑：成群散开扑向黑圈，见人即贴脸追杀并用近战打死。\n• 丧尸占点速度按下方倍率加速。",
            "開啟喪屍模式並指定哪一方為喪屍、另一方為人類（相容全部攻防/衝突地圖，局內 F8 也可即時切換）：\n• 喪屍方僅拿近戰武器（工兵鏟/匕首）攻擊，禁止開載具與使用任何指揮官技能。\n• 喪屍 AI 採用無腦高分散衝鋒邏輯：成群散開撲向黑圈，見人即貼臉追殺。\n• 喪屍佔點速度按下方倍率加速。",
            "Enable Zombie Mod and pick which side plays as Zombies vs Humans (works on all Offensive/Warfare maps, live F8 toggleable):\n• Zombie side uses melee weapons ONLY, cannot drive/spawn vehicles, and has ALL commander abilities disabled.\n• Zombie AI spreads out and relentlessly sprints into the strongpoint black circle, chasing and melee-killing humans on sight.\n• Zombie team captures sectors faster based on the capture multiplier below.",
            "ゾンビモードを有効化し、ゾンビ側と人間側の陣営を選択します（全マップ対応・F8で即時切替可）：\n• ゾンビ側は近接武器のみ、車両禁止、司令官スキル全禁止。\n• ゾンビAIは分散しつつ拠点へ猛突撃し、人間を近接攻撃で倒します。\n• ゾンビ側の拠点占領速度が倍率分アップします。",
            "좀비 모드를 켜고 좀비/인간 진영을 선택합니다 (모든 맵 호환, F8 실시간 전환):\n• 좀비 진영은 근접 무기 전용, 차량 불가, 지휘관 스킬 전체 비활성화.\n• 좀비 AI는 분산 돌격하여 거점으로 쇄도하고 인간을 근접 처치합니다.\n• 좀비 진영의 거점 점령 속도가 배율만큼 빨라집니다.",
            "Aktiviert den Zombie-Modus und wählt Zombie- vs. Menschen-Seite (alle Karten, live per F8):\n• Zombies nutzen nur Nahkampfwaffen, keine Fahrzeuge, keine Kommandanten-Fähigkeiten.\n• Zombie-KI stürmt breit gefächert den Sektor und tötet Menschen im Nahkampf.\n• Zombies erobern Sektoren schneller.",
            "Active le mode Zombie et choisit le camp Zombie vs Humains (toutes cartes, F8 en direct) :\n• Camp Zombie : corps-à-corps uniquement, aucun véhicule, aucune capacité de commandant.\n• L'IA Zombie charge en éventail vers le point et tue les humains au corps-à-corps.\n• Capture plus rapide pour les Zombies.",
            "Включает Зомби-мод и выбор стороны Зомби против Людей (все карты, перекл. по F8):\n• Зомби только в ближнем бою, без техники и без навыков командира.\n• ИИ зомби рассредоточенно бежит в точку и убивает людей в ближнем бою.\n• Ускоренный захват точек для зомби.");
        A("zombieTeamItems",
            "关闭（常规对战）|阵营1丧尸 vs 阵营2人类|阵营2丧尸 vs 阵营1人类",
            "關閉（常規對戰）|陣營1喪屍 vs 陣營2人類|陣營2喪屍 vs 陣營1人類",
            "Off (Normal)|T1 Zombies vs T2 Humans|T2 Zombies vs T1 Humans",
            "オフ（通常戦）|陣営1ゾンビ vs 陣営2人間|陣営2ゾンビ vs 陣営1人間",
            "꺼짐 (일반전)|진영1 좀비 vs 진영2 인간|진영2 좀비 vs 진영1 인간",
            "Aus (Normal)|T1 Zombies vs T2 Mensch.|T2 Zombies vs T1 Mensch.",
            "Désactivé (Normal)|Éq.1 Zombies vs Éq.2 Hum.|Éq.2 Zombies vs Éq.1 Hum.",
            "Выкл (Обычный)|К1 Зомби vs К2 Люди|К2 Зомби vs К1 Люди");
        A("lblZombieSpeed", "丧尸移速 %", "喪屍移速 %", "Zombie Spd %", "ゾンビ速度 %", "좀비 속도 %", "Z-Tempo %", "Vit. Z %", "Скор. З %");
        A("tipZombieSpeed",
            "丧尸方步兵冲锋速度倍率（80%–200%，默认 125%）。",
            "喪屍方步兵衝鋒速度倍率（80%–200%，預設 125%）。",
            "Zombie infantry sprint speed multiplier (80%–200%, default 125%).",
            "ゾンビ歩兵の突撃移動速度倍率（80%〜200%、標準125%）。",
            "좀비 보병 돌격 속도 배율 (80%–200%, 기본 125%).",
            "Sprint-Geschwindigkeit der Zombies (80%–200%, Standard 125%).",
            "Vitesse de charge des zombies (80%–200%, défaut 125%).",
            "Скорость бега зомби (80%–200%, по умолч. 125%).");
        A("lblZombieCap", "丧尸占点 %", "喪屍佔點 %", "Zombie Cap %", "ゾンビ占領 %", "좀비 점령 %", "Z-Erob. %", "Cap. Z %", "Захв. З %");
        A("tipZombieCap",
            "丧尸方占领据点速度倍率（100%–500%，默认 250% 即 2.5 倍速，兼容攻防与冲突模式）。",
            "喪屍方佔領據點速度倍率（100%–500%，預設 250% 即 2.5 倍速，相容攻防與衝突模式）。",
            "Zombie sector capture speed multiplier (100%–500%, default 250% = 2.5x faster, works in Offensive & Warfare).",
            "ゾンビ側の拠点占領速度倍率（100%〜500%、標準250%＝2.5倍速）。",
            "좀비 진영 거점 점령 속도 배율 (100%–500%, 기본 250% = 2.5배속).",
            "Eroberungstempo der Zombies (100%–500%, Standard 250% = 2,5x).",
            "Vitesse de capture des zombies (100%–500%, défaut 250% = 2,5x).",
            "Ускорение захвата зомби (100%–500%, по умолч. 250% = 2,5x).");
        A("zombieOffHint",
            "当前：常规战场 · 点击上方按钮一键切换「丧尸模式」或「坦克会战」",
            "目前：常規戰場 · 點擊上方按鈕一鍵切換「喪屍模式」或「坦克會戰」",
            "Mode: Normal Battle · Click above to switch to Zombie Mod or Tank Battle",
            "現在：通常戦 · 上のボタンで「ゾンビ」または「戦車会戦」へ切替",
            "현재: 일반 전투 · 상단 버튼으로 좀비 모드 또는 전차 대전 전환",
            "Modus: Normal · Oben Zombie-Modus oder Panzergefecht wählen",
            "Mode : Normal · Cliquez ci-dessus pour Zombie ou Bataille chars",
            "Режим: Обычный · Выберите Зомби или Танковый бой выше");
        A("zombieActiveFmt",
            "[丧尸模式] {0}(丧尸) vs {1}(人类) · {2}%速 / {3}%占点",
            "[喪屍模式] {0}(喪屍) vs {1}(人類) · {2}%速 / {3}%佔點",
            "[ZOMBIE] {0} vs {1}(Human) · {2}% Spd / {3}% Cap",
            "[ゾンビ] {0} vs {1}(人間) · {2}%速 / {3}%占領",
            "[좀비] {0} vs {1}(인간) · {2}%속 / {3}%점령",
            "[ZOMBIE] {0} vs {1}(Mensch) · {2}% / {3}%",
            "[ZOMBIE] {0} vs {1}(Hum.) · {2}% / {3}%",
            "[ЗОМБИ] {0} vs {1}(Люди) · {2}% / {3}%");

        // Tank Battle Mode (Pure AI tanks, 0 AI infantry, dynamic heavy balance, blue/red sector cap, difficulty & unlimited cap)
        A("lblTankBattleMode",
            "坦克会战（纯AI坦克·0步兵）",
            "坦克會戰（純AI坦克·0步兵）",
            "Tank Battle (AI Tanks Only)",
            "戦車会戦（AI戦車のみ）",
            "전차 대전 (AI 전차 전용)",
            "Panzergefecht (Nur KI-Pz.)",
            "Bataille chars (IA chars)",
            "Танк. бой (Только танки)");
        A("tipTankBattleMode",
            "开启纯坦克会战模式（与丧尸模式平等互斥，支持局内 F8 实时切换与联机同步）：\n• 全图仅刷 AI 装甲车辆，不刷任何 AI 步兵；可在下方勾选出战车种（自行火炮/侦查坦/轻坦/中坦/重坦，至少保留 1 项）。\n• 专属坦克会战 AI 导演按每方基准与上限动态调控装甲数量和重坦比例（上限设 0 即不封顶，由您按配置自由决定规模）。\n• 支持 3 档坦克 AI 难度：简单（空炮/打炮塔/打履带）、标准（平衡）、困难（精准锁车体）。\n• 占点规则：黑圈所在的四格范围内算 3 倍占点权重，所在两列/两行条带范围内算 1 倍占点权重（都能拉动，四格内拉动更快）。\n• 刷新点严格限定在地图可玩区内并广泛分散，自动开启喷灯与维修站极速秒修。",
            "開啟純坦克會戰模式（與喪屍模式平等互斥，支援局內 F8 即時切換與聯機同步）：\n• 全圖僅刷 AI 裝甲車輛，不刷任何 AI 步兵；可在下方勾選出戰車種（自行火砲/偵查坦/輕坦/中坦/重坦，至少保留 1 項）。\n• 專屬坦克會戰 AI 導演按每方基準與上限動態調控裝甲數量和重坦比例（上限設 0 即不封頂）。\n• 支援 3 檔坦克 AI 難度：簡單（空砲/打砲塔/打履帶）、標準（平衡）、困難（精準鎖車體）。\n• 佔點規則：黑圈所在四格範圍內算 3 倍權重，所在兩列/兩行條帶內算 1 倍權重；刷新點嚴格限定在可玩圖內，自動開啟極速秒修。",
            "Enable Pure Tank Battle Mode (equal alternative to Zombie Mod, live F8 & LAN sync):\n• Spawns ONLY AI armor — ZERO AI infantry bots. Select which vehicle classes spawn below (SPG / Recon / Light / Med / Heavy; at least 1 required).\n• Dedicated Tank Battle Director dynamically scales armor count & Heavy ratio (set Max Cap = 0 for unlimited, scaled to your PC!).\n• 3 AI Difficulty tiers: Easy (miss shots + turret/track hits), Normal (balanced), Hard (precision hull lock).\n• Capture rule: 3x strongpoint weight inside the objective's 4-grid (2x2) sector block, plus 1x weight across the wider 2-column / 2-row sector strip.\n• Spawns stay strictly inside playable map bounds and auto-enable instant repair.",
            "純戦車会戦モード（ゾンビモードと対等排他・F8即時切替・LAN同期）：\n• AI装甲車両のみ出現、AI歩兵は0人。下のチェックで出撃車種を選択可能（自走砲/偵察/軽/中/重、最低1つ必須）。\n• 専用監督が基準数と上限（0で無制限）に応じて台数と重戦車比率を動的調整。\n• 3段階の難易度（簡単：空砲/砲塔・履帯、標準、困難：車体ロック）に対応。\n• 占領ルール：黒円を含む4マス内で3倍、2列/2行セクター帯域内で1倍の占領力。瞬間修理自動有効。",
            "순수 전차 대전 모드 (좀비 모드와 대등 배타적, F8 실시간 전환 & LAN 동기화):\n• AI 기갑 차량만 스폰, AI 보병 0명. 아래에서 출격 차종(자주포/정찰/경/중형/중전차, 최소 1개)을 선택 가능.\n• 전용 기갑 디렉터가 기준/상한(0=무한)에 맞춰 전차 수와 중전차 비율을 동적 조절.\n• 3단계 AI 난이도 (쉬움/보통/어려움) 지원.\n• 점령 규칙: 거점 4격자(2x2) 내 3배 가중치, 외곽 2열/2행 섹터 띠 내 1배 가중치. 즉시 수리 자동 활성.",
            "Reines Panzergefecht (gleichwertig zum Zombie-Modus, live per F8 & LAN):\n• Spawnt NUR KI-Panzer, 0 KI-Infanterie. Wähle unten die Fahrzeugklassen (SFL/Späh/Leicht/Mittel/Schwer; mind. 1).\n• Dynamischer Direktor skaliert Panzer & schwere Anteile (Max = 0 für unbegrenzt).\n• 3 KI-Schwierigkeiten: Leicht (Fehlschüsse/Turm/Kette), Normal, Schwer (Wannen-Lock).\n• Eroberung: 3x Gewicht im 4-Felder-Kernsektor, 1x im 2-Spalten/2-Zeilen-Streifen; Sofort-Reparatur aktiv.",
            "Bataille de chars pure (équivalent au mode Zombie, F8 en direct & LAN) :\n• Uniquement des blindés IA, 0 infanterie IA. Cochez ci-dessous les classes actives (Artill./Reco/Léger/Moyen/Lourd ; min. 1).\n• Directeur dynamique ajustant nombre et chars lourds (Max = 0 pour illimité).\n• 3 difficultés IA : Facile (ratés/tourelle/chenilles), Normal, Difficile (verrouillage coque).\n• Capture : poids 3x dans les 4 cases du point, poids 1x dans la bande de 2 colonnes/lignes ; réparation instantanée.",
            "Танковый бой (равноправен с Зомби, F8 и LAN):\n• Только бронетехника ИИ, 0 пехоты ИИ. Ниже можно выбрать классы техники (САУ/Разв./Лёгк./Сред./Тяж., мин. 1).\n• Танковый директор регулирует число и долю тяжёлых танков (Макс = 0 — без лимита).\n• 3 уровня сложности ИИ (Лёгк./Норм./Сложн.).\n• Захват: вес 3x внутри 4 квадратов точки, вес 1x в полосе 2 столбцов/строк; мгновенный ремонт.");
        A("lblTbTypes", "车种:", "車種:", "Types:", "車種:", "차종:", "Typ:", "Types:", "Типы:");
        A("lblTbTypeSpg", "自行火炮", "自行火砲", "SPG", "自走砲", "자주포", "SFL", "Artill.", "САУ");
        A("lblTbTypeRecon", "侦查坦", "偵查坦", "Recon", "偵察", "정찰", "Späh", "Reco", "Разв.");
        A("lblTbTypeLight", "轻坦", "輕坦", "Light", "軽戦車", "경전차", "Leicht", "Léger", "Лёгк.");
        A("lblTbTypeMedium", "中坦", "中坦", "Med", "中戦車", "중형", "Mittel", "Moyen", "Сред.");
        A("lblTbTypeHeavy", "重坦", "重坦", "Heavy", "重戦車", "중전차", "Schwer", "Lourd", "Тяж.");
        A("tipTbTypes",
            "勾选允许在「坦克会战」中刷出的 AI 装甲车种（至少须勾选 1 项，局内实时生效）：\n• 自行火炮（Brummbär / Sherman 105 / Panzer III 等）、侦查坦（Puma / Greyhound / BA-10 / Daimler）、轻坦、中坦、重坦。\n• 勾选的车型会按 AI 导演编成刷出，未勾选的车型绝不会刷出（局内取消勾选后将自动清理未勾选类型的 AI 车辆）。",
            "勾選允許在「坦克會戰」中刷出的 AI 裝甲車種（至少須勾選 1 項，局內即時生效）：\n• 自行火砲、偵查坦、輕坦、中坦、重坦。\n• 勾選的車型會按 AI 導演編成刷出，未勾選的車型絕不會刷出。",
            "Select which AI armor classes can spawn in Tank Battle Mode (at least 1 must stay checked; applies live):\n• SPG (Brummbär / Sherman 105 / Panzer III), Recon (Puma / Greyhound / BA-10 / Daimler), Light, Medium, Heavy.\n• Checked classes spawn dynamically; unchecked classes NEVER spawn and existing AI vehicles of unchecked classes are cleared.",
            "戦車会戦で出現させるAI装甲車種を選択します（最低1つ必須・試合中即時反映）：\n• 自走砲・偵察車・軽戦車・中戦車・重戦車。チェックした車種のみ出現し、外した車種は出現しません。",
            "전차 대전에서 스폰할 AI 기갑 차종을 선택합니다 (최소 1개 필수, 실시간 반영):\n• 자주포 / 정찰차 / 경전차 / 중형전차 / 중전차. 체크한 차종만 스폰되며 해제한 차종은 스폰되지 않습니다.",
            "Wähle die erlaubten KI-Fahrzeugklassen für das Panzergefecht (mind. 1 erforderlich; wirkt live):\n• SFL, Spähpanzer, Leicht, Mittel, Schwer. Nur aktivierte Klassen spawnen.",
            "Sélectionnez les classes de blindés IA autorisées en Bataille de chars (au moins 1 obligatoire ; en direct) :\n• Artillerie (SPG), Reco, Léger, Moyen, Lourd. Seules les classes cochées apparaissent.",
            "Выберите классы бронетехники ИИ для Танкового боя (нужно выбрать хотя бы 1; действует сразу):\n• САУ, Разведмашины, Лёгкие, Средние, Тяжёлые. Спавнятся только отмеченные классы.");
        A("fbTbNeedOneType",
            "坦克会战至少需要保留勾选 1 种出战车种。",
            "坦克會戰至少需要保留勾選 1 種出戰車種。",
            "Tank Battle requires at least 1 vehicle class selected.",
            "戦車会戦では最低1つの車種を選択する必要があります。",
            "전차 대전은 최소 1개 이상의 차종을 선택해야 합니다.",
            "Panzergefecht erfordert mindestens 1 ausgewählte Fahrzeugklasse.",
            "La Bataille de chars requiert au moins 1 classe cochée.",
            "Для Танкового боя должен быть выбран хотя бы 1 класс техники.");
        A("tbDiffItems",
            "难度: 简单（空炮/炮塔履带）|难度: 标准（平衡攻防）|难度: 困难（精准锁车体）",
            "難度: 簡單（空砲/砲塔履帶）|難度: 標準（平衡攻防）|難度: 困難（精準鎖車體）",
            "AI: Easy (Miss/Turret/Track)|AI: Normal (Balanced)|AI: Hard (Hull Lock)",
            "難度: 簡単（空砲/砲塔履帯）|難度: 標準（バランス）|難度: 困難（車体ロック）",
            "난이도: 쉬움 (빗나감/포탑)|난이도: 보통 (균형)|난이도: 어려움 (차체 조준)",
            "KI: Leicht (Fehl/Turm)|KI: Normal (Ausgewogen)|KI: Schwer (Wanne)",
            "IA : Facile (Raté/Tourelle)|IA : Normal (Équilibré)|IA : Difficile (Coque)",
            "ИИ: Лёгк. (Промах/Башня)|ИИ: Норм. (Баланс)|ИИ: Сложн. (В корпус)");
        A("tbDiffShortItems",
            "简单|标准|困难",
            "簡單|標準|困難",
            "Easy|Normal|Hard",
            "簡単|標準|困難",
            "쉬움|보통|어려움",
            "Leicht|Normal|Schwer",
            "Facile|Normal|Diff.",
            "Лёгк.|Норм.|Сложн.");
        A("tipTbDifficulty",
            "调节坦克会战中 AI 坦克炮手的火控瞄准难度（局内实时生效）：\n• 简单：约 36% 刻意空炮擦身而过，其余主攻炮塔与履带（不锁车体），装填/稳定节奏更宽容，适合新手练车与爽快对射。\n• 标准：空炮 / 炮塔 / 履带 / 车体混合分配，还原真实对抗节奏。\n• 困难：100% 精准锁车体（0 刻意空炮），极小散布与更快开火节奏，硬核装甲绞肉机！",
            "調節坦克會戰中 AI 坦克砲手的火控瞄準難度（局內即時生效）：\n• 簡單：約 36% 刻意空砲擦身而過，其餘主攻砲塔與履帶（不鎖車體），適合新手練習。\n• 標準：空砲 / 砲塔 / 履帶 / 車體混合分配，平衡對抗。\n• 困難：100% 精準鎖車體（0 空砲），極小散佈與更快開火節奏。",
            "Controls AI tank gunner AP fire-control difficulty in Tank Battle Mode (applies live):\n• Easy: ~36% intentional near-misses, remaining shots target Turret or Tracks (0% hull center lock) with relaxed cadence.\n• Normal: Balanced mix of near-misses, turret, tracks, and hull shots.\n• Hard: 100% precision Hull Center Lock (0% misses), tighter dispersion, and faster firing cadence.",
            "戦車会戦でのAI戦車砲手の照準難易度（試合中リアルタイム反映）：\n• 簡単：約36%が意図的な空砲、残りは砲塔や履帯を狙い車体ロックしません。\n• 標準：空砲・砲塔・履帯・車体のバランス配分。\n• 困難：100%車体中央ロック（空砲なし）、高精度・高速射撃。",
            "전차 대전 AI 전차 포수 난이도 (실시간 반영):\n• 쉬움: 약 36% 의도적 빗나감, 나머지는 포탑/궤도 조준 (차체 중앙 조준 안 함).\n• 보통: 빗나감·포탑·궤도·차체 균형 분배.\n• 어려움: 100% 정밀 차체 조준, 좁은 탄착군, 빠른 사격 주기.",
            "KI-Richtschützen-Schwierigkeit im Panzergefecht (wirkt live):\n• Leicht: ~36% Fehlschüsse, sonst Turm/Ketten (kein Wannen-Lock).\n• Normal: Ausgewogene Mischung aus Fehlschüssen, Turm, Ketten & Wanne.\n• Schwer: 100% präziser Wannen-Lock, engere Streuung, schnelleres Feuer.",
            "Difficulté du tireur IA en Bataille de chars (en direct) :\n• Facile : ~36% de tirs ratés, sinon tourelle/chenilles (jamais le centre de coque).\n• Normal : Mix équilibré ratés/tourelle/chenilles/coque.\n• Difficile : 100% verrouillage coque haute précision et cadence rapide.",
            "Сложность наводчика ИИ в Танковом бою (применяется сразу):\n• Лёгк.: ~36% намеренных промахов, остальные — в башню/гусеницы (без прицела в корпус).\n• Норм.: Сбалансированное распределение попаданий.\n• Сложн.: 100% точный прицел в корпус, минимальный разброс и быстрая стрельба.");
        A("lblTbBaseTanks", "每方基准坦克", "每方基準坦克", "Base / Side", "基準数 / 陣", "기준 / 진영", "Basis / Seite", "Base / Camp", "База / стор.");
        A("lblTbT1", "阵1", "陣1", "T1", "陣1", "팀1", "T1", "C1", "К1");
        A("lblTbT2", "阵2", "陣2", "T2", "陣2", "팀2", "T2", "C2", "К2");
        A("tipTbBaseTanks",
            "分别设置坦克会战模式中 阵营1 与 阵营2 的基准在场坦克数（各自 1–999，默认 5v5，可自由配出不对称装甲大会战如 8v3）；劣势方将由坦克导演按比例动态增派更多重坦反扑。",
            "分別設定坦克會戰模式中 陣營1 與 陣營2 的基準在場坦克數（各自 1–999，預設 5v5，可自由配出不對稱裝甲大會戰如 8v3）；劣勢方將由坦克導演按比例動態增派更多重坦反撲。",
            "Separately configure Team 1 (T1) and Team 2 (T2) base active tanks in Tank Battle Mode (1–999 each, default 5v5; supports asymmetric matchups like 8v3). The Director scales underdog heavy reinforcements proportionally.",
            "戦車会戦での陣営1・陣営2それぞれの基準戦車数を個別に設定します（各1〜999、既定5v5、8v3などの非対称戦も可能）。",
            "전차 대전에서 진영 1과 진영 2의 기준 전차 수를 각각 설정합니다 (각 1–999, 기본 5v5, 8v3 비대칭 대결 가능).",
            "Stellt die Basis-Panzerzahl für Team 1 (T1) und Team 2 (T2) getrennt ein (je 1–999, Standard 5v5, auch asymmetrisch wie 8v3).",
            "Configure séparément les chars de base du Camp 1 (C1) et Camp 2 (C2) (1–999 chacun, défaut 5v5 ; affrontements asymétriques possibles).",
            "Раздельно задаёт базовое число танков для Команды 1 (К1) и Команды 2 (К2) (1–999, по умолч. 5v5; можно задать асимметричный бой, напр. 8v3).");
        A("lblTbMaxTanks", "每方上限(0无限)", "每方上限(0無限)", "Max (0=Unlim)", "上限 (0=無限)", "상한 (0=무한)", "Max (0=Unbegr)", "Max (0=Illim)", "Макс (0=∞)");
        A("tipTbMaxTanks",
            "坦克会战单方最大在场坦克上限（0–999）：\n• 设为 0（默认）= 无限/不封顶，彻底解除旧版 10 辆上限，完全按上方基准数与劣势增援比例动态刷车（视您电脑性能自由掌控！）。\n• 设为 >0 的数字（如 15 或 30）= 将每方最高在场数硬性封顶为该值。",
            "坦克會戰單方最大在場坦克上限（0–999）：\n• 設為 0（預設）= 無限/不封頂，解除舊版 10 輛限制，依您電腦效能自由掌控。\n• 設為 >0 = 將每方最高在場數封頂為該值。",
            "Per-side maximum active tank cap in Tank Battle Mode (0–999):\n• 0 (default) = Unlimited (removes the old 10-tank cap — scales freely with Base Tanks & underdog surges as far as your PC allows!).\n• >0 = Hard cap per side.",
            "戦車会戦での陣営あたり最大戦車数（0〜999）：\n• 0（標準）＝無制限（旧10両制限を撤廃、PC性能に応じて自由に大規模戦が可能）。\n• 1以上＝その数値で上限固定。",
            "전차 대전 진영당 최대 전차 상한 (0–999):\n• 0 (기본) = 무한 (기존 10대 제한 해제, PC 사양에 맞게 자유 설정).\n• 1 이상 = 진영당 최대 대수 고정.",
            "Maximales Panzerlimit pro Seite (0–999):\n• 0 (Standard) = Unbegrenzt (hebt das alte 10er-Limit auf — skalierbar nach PC-Leistung).\n• >0 = Hartes Limit pro Seite.",
            "Plafond de chars par camp (0–999) :\n• 0 (défaut) = Illimité (supprime l'ancienne limite de 10 chars, selon la puissance de votre PC).\n• >0 = Limite stricte par camp.",
            "Максимум танков на сторону (0–999):\n• 0 (по умолч.) = Без лимита (снимает старый лимит в 10 танков, на ваш выбор по мощности ПК).\n• >0 = Жёсткий потолок на сторону.");
        A("tbMaxInfText", "不限(∞)", "不限(∞)", "Unlim(∞)", "無制限", "무한", "Unbegr.", "Illim.", "∞");
        A("lblFastVehicleRepair",
            "喷灯与维修站极速秒修（全车四部位瞬满）",
            "噴燈與維修站極速秒修（全車四部位瞬滿）",
            "Instant Vehicle Repair (Blowtorch & Repair Station)",
            "トーチ＆修理ステーション瞬間修理（全部位即満タン）",
            "토치 & 수리소 즉시 수리 (전 부위 순간 완수)",
            "Sofort-Reparatur (Brenner & Reparaturstation)",
            "Réparation instantanée (Chalumeau & Station)",
            "Мгновенный ремонт (Горелка и Ремстанция)");
        A("tipFastVehicleRepair",
            "大幅加快工程师喷灯与维修站的修车速度：触碰喷灯 0.08 秒或驶入维修站范围即可将车体、引擎、履带、炮塔全部瞬间修满（开启坦克会战时自动生效）。",
            "大幅加快工程師噴燈與維修站的修車速度：觸碰噴燈 0.08 秒或駛入維修站範圍即可將車體、引擎、履帶、砲塔全部瞬間修滿（開啟坦克會戰時自動生效）。",
            "Makes both Engineer Blowtorch and Repair Station repair Hull, Engine, Tracks, and Turret to 100% almost instantaneously (~0.1s). Auto-enabled in Tank Battle Mode.",
            "工兵のトーチと修理ステーションの修理速度を大幅高速化し、車体・エンジン・履帯・砲塔を一瞬で100%回復します（戦車会戦時は自動有効）。",
            "공병 토치 및 수리소의 수리 속도를 극대화하여 차체·엔진·궤도·포탑을 즉시 100% 복구합니다 (전차 대전 시 자동 활성).",
            "Repariert Wanne, Motor, Ketten & Turm per Schweißbrenner oder Reparaturstation sofort auf 100 % (im Panzergefecht automatisch aktiv).",
            "Répare instantanément coque, moteur, chenilles et tourelle au chalumeau ou à la station (actif auto en Bataille de chars).",
            "Мгновенно чинит корпус, двигатель, гусеницы и башню горелкой или ремстанцией (авто в Танковом бою).");
        A("tankBattleActiveFmt",
            "[坦克会战] {0}v{1} · 上限{2} · 难度:{3} · 四格占点 · 秒修",
            "[坦克會戰] {0}v{1} · 上限{2} · 難度:{3} · 四格佔點 · 秒修",
            "[TANK] {0}v{1} · Cap:{2} · AI:{3} · 4-Grid Cap · Instant Repair",
            "[戦車会戦] {0}v{1} · 上限{2} · 難度:{3} · 四区画占領 · 瞬修",
            "[전차대전] {0}v{1} · 상한:{2} · 난이도:{3} · 4칸점령 · 즉수",
            "[PANZER] {0}v{1} · Max:{2} · KI:{3} · 4-Feld · Sofort-Rep.",
            "[CHARS] {0}v{1} · Max:{2} · IA:{3} · 4-Cases · Rép. instant.",
            "[ТАНКИ] {0}v{1} · Макс:{2} · ИИ:{3} · 4-кв. · Мгн. ремонт");

        // Quick Play map, mode & weather display names (15 playable maps, 4 modes, 7 weather keys)
        A("qMap_hill400", "400号高地", "400號高地", "Hill 400", "ヒル400", "400고지", "Hügel 400", "Cote 400", "Высота 400");
        A("qMap_foy", "佛依", "佛依", "Foy", "フォワ", "푸아", "Foy", "Foy", "Фой");
        A("qMap_carentan", "卡朗唐", "卡朗唐", "Carentan", "カランタン", "카랑탕", "Carentan", "Carentan", "Карантан");
        A("qMap_kharkov", "哈尔科夫", "哈爾科夫", "Kharkov", "ハリコフ", "하르키우", "Charkow", "Kharkov", "Харьков");
        A("qMap_sme", "圣梅尔埃格利斯", "聖梅爾埃格利斯", "Sainte-Mère-Église", "サント＝メール＝エグリーズ", "생트메르에글리즈", "Sainte-Mère-Église", "Sainte-Mère-Église", "Сент-Мер-Эглиз");
        A("qMap_smdm", "圣玛丽德蒙特", "聖瑪麗德蒙特", "Sainte-Marie-du-Mont", "サント＝マリー＝デュ＝モン", "생트마리뒤몽", "Sainte-Marie-du-Mont", "Sainte-Marie-du-Mont", "Сент-Мари-дю-Мон");
        A("qMap_omaha", "奥马哈海滩", "奧馬哈海灘", "Omaha Beach", "オマハ・ビーチ", "오마하 해변", "Omaha Beach", "Omaha Beach", "Омаха-Бич");
        A("qMap_kursk", "库尔斯克", "庫爾斯克", "Kursk", "クルスク", "쿠르스크", "Kursk", "Koursk", "Курск");
        A("qMap_driel", "德里尔", "德里爾", "Driel", "ドリール", "드릴", "Driel", "Driel", "Дрил");
        A("qMap_stalingrad", "斯大林格勒", "史達林格勒", "Stalingrad", "スターリングラード", "스탈린그라드", "Stalingrad", "Stalingrad", "Сталинград");
        A("qMap_utah", "犹他海滩", "猶他海灘", "Utah Beach", "ユタ・ビーチ", "유타 해변", "Utah Beach", "Utah Beach", "Юта-Бич");
        A("qMap_phl", "紫心小道", "紫心小道", "Purple Heart Lane", "パープルハート・レーン", "퍼플 하트 레인", "Purple Heart Lane", "Purple Heart Lane", "Дорога Пурпурного сердца");
        A("qMap_hurtgen", "许特根森林", "許特根森林", "Hürtgen Forest", "ヒュルトゲンの森", "휘르트겐 숲", "Hürtgenwald", "Forêt de Hürtgen", "Хюртгенский лес");
        A("qMap_elalamein", "阿拉曼", "阿拉曼", "El Alamein", "エル・アラメイン", "엘 알라메인", "El Alamein", "El Alamein", "Эль-Аламейн");
        A("qMap_remagen", "雷马根", "雷馬根", "Remagen", "レマーゲン", "레마겐", "Remagen", "Remagen", "Ремаген");

        A("qMode_war", "冲突模式 (Warfare)", "衝突模式 (Warfare)", "Warfare", "ウォーフェア", "워페어 (Warfare)", "Kriegsführung", "Guerre (Warfare)", "Война (Warfare)");
        A("qMode_off", "进攻模式 (Offensive)", "進攻模式 (Offensive)", "Offensive", "オフェンシブ", "오펜시브 (Offensive)", "Offensive", "Offensive", "Наступление (Offensive)");
        A("qMode_skir", "遭遇战 (Skirmish)", "遭遇戰 (Skirmish)", "Skirmish", "スカーミッシュ", "스커미시 (Skirmish)", "Scharmützel", "Escarmouche", "Схватка (Skirmish)");
        A("qMode_conq", "征服模式 (Control)", "征服模式 (Control)", "Control", "コントロール", "컨트롤 (Control)", "Kontrolle", "Contrôle", "Контроль (Control)");

        A("qWth_std", "标准（白天）", "標準（白天）", "Standard (Day)", "標準（昼）", "표준 (주간)", "Standard (Tag)", "Standard (Jour)", "Стандарт (День)");
        A("qWth_night", "夜间", "夜間", "Night", "夜間", "야간", "Nacht", "Nuit", "Ночь");
        A("qWth_day", "白天", "白天", "Day", "昼間", "주간", "Tag", "Jour", "День");
        A("qWth_dusk", "黄昏", "黃昏", "Dusk", "夕暮れ", "황혼", "Dämmerung", "Crépuscule", "Сумерки");
        A("qWth_morning", "清晨", "清晨", "Morning", "早朝", "새벽", "Morgen", "Matin", "Утро");
        A("qWth_rain", "雨天", "雨天", "Rain", "雨天", "우천", "Regen", "Pluie", "Дождь");
        A("qWth_overcast", "阴天", "陰天", "Overcast", "曇天", "흐림", "Bewölkt", "Couvert", "Пасмурно");

        // Tab 1 — Match & Infantry Labels
        A("lblFriendly", "友军 Bot 数量", "友軍 Bot 數量", "Friendly Bots", "味方Bot数", "아군 봇 수", "Verbündete Bots", "Bots alliés", "Союзные боты");
        A("lblEnemy", "敌军 Bot 数量", "敵軍 Bot 數量", "Enemy Bots", "敵Bot数", "적군 봇 수", "Feindliche Bots", "Bots ennemis", "Вражеские боты");
        A("botTotalFmt",
            "总计: {0}（已取消上限；原版 50v50，>120 人需高配 CPU）",
            "總計: {0}（已取消上限；原版 50v50，>120 人需高配 CPU）",
            "Total: {0} (Uncapped; Vanilla 50v50, >120 needs strong CPU)",
            "合計: {0}（上限解除・標準 50v50、120人超は高CPU負荷）",
            "합계: {0} (상한 해제 · 원판 50v50, 120명 초과 고사양 CPU)",
            "Gesamt: {0} (Ohne Limit; Std. 50v50, >120 hohe CPU-Last)",
            "Total : {0} (Illimité ; Vanilla 50v50, >120 CPU élevé)",
            "Всего: {0} (Без лимита; 50v50, >120 — мощный CPU)");
        A("lblDifficulty", "AI 难度 (%)", "AI 難度 (%)", "AI Difficulty (%)", "AI難易度 (%)", "AI 난이도 (%)", "KI-Schwierigkeit (%)", "Difficulté IA (%)", "Сложность ИИ (%)");
        A("diffTier0",
            "当前档位：普通 / Normal（40–100%）",
            "目前檔位：普通 / Normal（40–100%）",
            "Tier: Normal (40–100%)",
            "難易度帯：普通 / Normal（40–100%）",
            "난이도 등급: 보통 / Normal (40–100%)",
            "Stufe: Normal (40–100%)",
            "Palier : Normal (40–100%)",
            "Уровень: Обычный / Normal (40–100%)");
        A("diffTier1",
            "当前档位：老兵 / Veteran（110–160%）",
            "目前檔位：老兵 / Veteran（110–160%）",
            "Tier: Veteran (110–160%)",
            "難易度帯：老兵 / Veteran（110–160%）",
            "난이도 등급: 베테랑 / Veteran (110–160%)",
            "Stufe: Veteran (110–160%)",
            "Palier : Vétéran (110–160%)",
            "Уровень: Ветеран / Veteran (110–160%)");
        A("diffTier2",
            "当前档位：精锐 / Elite（170–220%）",
            "目前檔位：精銳 / Elite（170–220%）",
            "Tier: Elite (170–220%)",
            "難易度帯：精鋭 / Elite（170–220%）",
            "난이도 등급: 정예 / Elite (170–220%)",
            "Stufe: Elite (170–220%)",
            "Palier : Élite (170–220%)",
            "Уровень: Элита / Elite (170–220%)");
        A("diffTier3",
            "当前档位：炼狱 / Hardcore（230–260%）",
            "目前檔位：煉獄 / Hardcore（230–260%）",
            "Tier: Hardcore (230–260%)",
            "難易度帯：煉獄 / Hardcore（230–260%）",
            "난이도 등급: 하드코어 / Hardcore (230–260%)",
            "Stufe: Hardcore (230–260%)",
            "Palier : Hardcore (230–260%)",
            "Уровень: Хардкор / Hardcore (230–260%)");
        A("diffTier4",
            "当前档位：地狱 (200m露头即死) / Hell (200m Lethal)",
            "目前檔位：地獄 (200m露頭即死) / Hell (200m Lethal)",
            "Tier: Hell (200m Lethal) (270–300%)",
            "難易度帯：地獄 (200m即死) / Hell (200m Lethal)",
            "난이도 등급: 지옥 (200m 노출 즉사) / Hell (200m Lethal)",
            "Stufe: Hölle (200m Tödlich) / Hell (200m Lethal)",
            "Palier : Enfer (200m Mortel) / Hell (200m Lethal)",
            "Уровень: Ад (200м смертельно) / Hell (200m Lethal)");
        A("lblBotFireRate", "AI 士兵开火频率 (%)", "AI 士兵開火頻率 (%)", "AI Soldier Fire Rate (%)",
            "AI兵士の射撃頻度 (%)", "AI 보병 사격 빈도 (%)", "KI-Soldaten Feuerrate (%)",
            "Cadence de tir des bots (%)", "Частота стрельбы ИИ (%)");
        A("lblAutoBurst", "连发/机枪点射间隔", "連發/機槍點射間隔", "Auto/MG Burst Pause",
            "自動/MG点射間隔", "자동/MG 점사 간격", "Auto/MG-Feuerpause",
            "Pause rafales Auto/MG", "Пауза очередей ИИ");
        A("lblBotHealth", "Bot 出生血量", "Bot 出生血量", "Bot Spawn Health", "Bot初期HP", "봇 기본 체력", "Bot-Startleben", "PV initiaux des bots", "ОЗ ботов при спавне");
        A("lblBotAmmo", "AI 步兵弹药规则", "AI 步兵彈藥規則", "AI Infantry Ammo", "AI歩兵の弾薬ルール", "AI 보병 탄약 규칙", "KI-Infanterie-Munition", "Munitions infanterie IA", "Боезапас пехоты ИИ");
        A("lblAtAmmo", "AI 反坦克兵弹药", "AI 反坦克兵彈藥", "AI Anti-Tank Ammo", "AI対戦車兵の弾薬", "AI 대전차병 탄약", "KI-Panzerabwehr-Muni", "Munitions AT des bots", "Боезапас ПТ-ботов");
        A("lblForbidAiAt", "禁止 AI 反坦克兵使用反坦克武器", "禁止 AI 反戰車兵使用反戰車武器", "Disable AI AT Weapons (Rockets/Rifles)",
            "AI対戦車兵の対戦車兵器を禁止", "AI 대전차병 대전차 무기 사용 금지", "KI-Panzerabwehrwaffen sperren (AT)",
            "Interdire armes antichar aux bots AT", "Запретить ПТ-оружие ИИ (РПГ/ружья)");
        A("tipForbidAiAt",
            "开启后禁止双方 AI 反坦克兵使用反坦克火箭筒（巴祖卡/铁拳/坦克杀手/PIAT）及反坦克步枪（PTRS-41/博伊斯），AI 反坦克兵自动改用普通步枪/手枪作战；玩家本人保留手动反坦克武器。局内修改约 1 秒生效，开启时上方弹药项自动停用。",
            "開啟後禁止雙方 AI 反戰車兵使用反戰車火箭筒（巴祖卡/鐵拳/坦克殺手/PIAT）及反戰車步槍（PTRS-41/博伊斯），AI 反戰車兵自動改用普通步槍/手槍作戰；玩家本人保留手動反戰車武器。局內修改約 1 秒生效，開啟時上方彈藥項自動停用。",
            "When enabled, AI Anti-Tank bots on both teams are forbidden from using AT rocket launchers (Bazooka/Panzerschreck/PIAT/Panzerfaust) and AT rifles (PTRS-41/Boys AT Rifle) and fight with regular rifles/sidearms instead; the human player keeps manual AT weapons. Updates live (~1s); disables AI Anti-Tank Ammo above.",
            "有効にすると両陣営のAI対戦車兵による対戦車ロケット（バズーカ/パンツァーシュレック/PIAT等）と対戦車ライフル（PTRS-41/ボーイズ）の使用を禁止し、通常小銃・拳銃のみで戦闘させます。プレイヤー本人は使用可能。試合中約1秒で反映。",
            "활성화하면 양 진영 AI 대전차병의 대전차 로켓(바주카/판처슈렉/PIAT 등) 및 대전차 소총(PTRS-41/보이스) 사용을 금지하고 일반 소총/권총으로 전투합니다. 플레이어는 계속 사용 가능하며 게임 중 약 1초 내 반영됩니다.",
            "Sperrt für KI-Panzerabwehr beider Seiten Raketenwerfer (Bazooka/Panzerschreck/PIAT) und Panzerbüchsen (PTRS-41/Boys); Bots nutzen stattdessen Gewehre/Pistolen. Spieler behalten AT-Waffen. Wirkt live (~1 s).",
            "Interdit aux bots Antichar des deux camps les lance-roquettes (Bazooka/Panzerschreck/PIAT) et fusils antichar (PTRS-41/Boys) ; ils combattent au fusil/pistolet. Le joueur garde ses armes AT. Effet en direct (~1 s).",
            "Запрещает ПТ-ботам обеих сторон гранатомёты (Базука/Панцершрек/PIAT) и ПТ-ружья (ПТРС-41/Бойс); они переходят на обычное оружие. У игрока ПТ-оружие остаётся. Действует сразу (~1 с).");
        A("lblWarfare", "冲突模式总时间 (分)", "衝突模式總時間 (分)", "Warfare Total Time (min)", "ウォーフェア総時間 (分)", "워페어 총 시간 (분)", "Kriegsführung Zeit (Min.)", "Temps total Guerre (min)", "Время Войны (мин)");
        A("lblOffensive", "攻防每点时间 (分)", "攻防每點時間 (分)", "Offensive Sector Time (min)", "攻防・各拠点時間 (分)", "오펜시브 거점 시간 (분)", "Offensiv Sektorzeit (Min.)", "Temps secteur Off. (min)", "Время точки Наступл. (мин)");
        A("lblSkirmish", "遭遇战总时间 (分)", "遭遇戰總時間 (分)", "Skirmish Total Time (min)", "スカーミッシュ総時間 (分)", "스커미시 총 시간 (분)", "Scharmützel Zeit (Min.)", "Temps Escarmouche (min)", "Время Схватки (мин)");
        A("lblCapture", "攻防占点耗时 (秒)", "攻防佔點耗時 (秒)", "Offensive Cap Time (s)", "オフェンシブ占領時間 (秒)", "오펜시브 점령 시간 (초)", "Offensiv-Eroberung (Sek.)", "Capture Offensive (s)", "Захват Наступления (с)");
        A("lblBotRespawn", "Bot 复活时间 (秒)", "Bot 復活時間 (秒)", "Bot Respawn Time (s)", "Bot復活時間 (秒)", "봇 부활 시간 (초)", "Bot-Respawnzeit (Sek.)", "Réapparition IA (s)", "Возрождение ИИ (с)");
        A("lblOffFlankGR", "攻防僵局自动侧翼红区 GR", "攻防僵局自動側翼紅區 GR", "Offensive Stalemate Flank GR", "攻防膠着時の自動側面GR", "공방 교착 시 자동 측면 적진 GR", "Offensiv-Patt Flanken-GR", "GR de flanc en impasse (Off.)", "Авто-фланговый GR при тупике");
        A("tipOffFlankGR",
            "攻防模式进攻受阻达到下方激活时间（默认 300 秒 / 5 分钟）时，AI 导演自动在距黑圈 150–200m 处生成红区侧翼 GR 并分兵夹击。",
            "攻防模式進攻受阻達到下方啟動時間（預設 300 秒 / 5 分鐘）時，AI 導演自動在距黑圈 150–200m 處生成紅區側翼 GR 並分兵夾擊。",
            "In Offensive mode, when the attack stalls for the activation delay configured below (default 300s / 5 min), the AI Director automatically builds a Red-Zone flanking Garrison 150–200m off the strongpoint and routes assault squads to flank.",
            "オフェンシブで攻撃が下の設定時間（既定300秒／5分）膠着すると、AIディレクターが拠点から150〜200m側面の赤ゾーンにギャリソンを自動設置し挟撃部隊を送り込みます。",
            "오펜시브 모드에서 공격이 아래 설정 시간(기본 300초 / 5분) 동안 교착되면 AI 디렉터가 거점 150~200m 측면 적진에 플랭크 거점(GR)을 자동 생성하고 분대를 우회 투입합니다.",
            "Stockt der Angriff im Offensiv-Modus für die unten eingestellte Zeit (Std. 300 s / 5 Min.), errichtet der KI-Direktor automatisch eine Flanken-Garnison 150–200 m seitlich im roten Sektor und schickt Trupps in die Flanke.",
            "En mode Offensive, si l'assaut bloque pendant le délai configuré ci-dessous (défaut 300 s / 5 min), le Directeur IA place une garnison de flanc en zone rouge à 150–200 m du point et y envoie des escouades.",
            "В режиме «Наступление» при застое атаки на заданное ниже время (по умолч. 300 с / 5 мин) ИИ-директор автоматически ставит фланговый гарнизон в красной зоне в 150–200 м от точки и направляет туда отряды.");
        A("lblOffFlankGRSec", "僵局侧翼 GR 激活时间 (秒)", "僵局側翼 GR 啟動時間 (秒)", "Stalemate Flank GR Delay (s)", "膠着側面GR発動時間 (秒)", "교착 측면 GR 활성 시간 (초)", "Flanken-GR-Verzögerung (Sek.)", "Délai GR de flanc (s)", "Задержка флангового GR (с)");
        A("tipOffFlankGRSec",
            "攻防模式进攻受阻陷入僵局后，等待多少秒自动在黑圈侧翼红区生成攻击方侧翼 GR（30–900 秒，默认 300 秒 = 5 分钟）。局内修改约 1 秒实时生效；关闭上方开关时此项停用。",
            "攻防模式進攻受阻陷入僵局後，等待多少秒自動在黑圈側翼紅區生成進攻方側翼 GR（30–900 秒，預設 300 秒 = 5 分鐘）。局內修改約 1 秒即時生效；關閉上方開關時此項停用。",
            "Offensive stalemate delay in seconds before auto-spawning an attacker Red-Zone flanking Garrison (30–900s, default 300s = 5 min). Updates live in-match (~1s); disabled when Offensive Stalemate Flank GR is off.",
            "オフェンシブで攻撃側の膠着が何秒続いたら敵側面の赤ゾーンに攻撃側ギャリソンを自動設置するかを設定します（30〜900秒、既定300秒＝5分）。試合中も約1秒で即時反映されます。",
            "오펜시브 모드에서 공격이 몇 초간 교착되면 적진 측면에 공격측 플랭크 거점(GR)을 자동 생성할지 설정합니다 (30~900초, 기본 300초 = 5분). 게임 중 약 1초 내 실시간 반영됩니다.",
            "Verzögerung in Sekunden bei einem Offensiv-Patt, bevor automatisch eine Angreifer-Flanken-Garnison im roten Sektor entsteht (30–900 s, Std. 300 s = 5 Min.). Wirkt live im Match (~1 s).",
            "Délai en secondes avant de créer automatiquement une garnison de flanc attaquante en zone rouge lors d'une impasse en Offensive (30–900 s, défaut 300 s = 5 min). Effet en direct (~1 s).",
            "Задержка в секундах при тупике атаки в «Наступлении» перед автоспавном флангового гарнизона атакующих в красной зоне (30–900 с, по умолч. 300 с = 5 мин). Действует сразу в бою (~1 с).");
        A("lblDefSpGrRespawn", "黑圈防守方 GR 夺回自动重生", "黑圈防守方 GR 奪回自動重生", "Auto-Rebuild Retaken Strongpoint GR",
            "拠点奪還時の防衛側GR自動再構築", "거점 탈환 시 방어측 GR 자동 재생성", "Verteidiger-GR bei Rückeroberung",
            "Reconstruire GR si point repris", "Авто-GR обороны при возврате точки");
        A("lblBattlePresets", "战局风格预设", "戰局風格預設", "Battle Preset",
            "戦局プリセット", "전투 프리셋", "Gefechtsstil",
            "Style de bataille", "Стиль боя");
        A("battlePresetItems",
            "均衡标准 (25v25 · 140% · 2坦/队)|钢铁步坦 (40v40 · 160% · 3坦步坦协同)|堑壕猛攻 (50v60 · 200% · 猛烈突击)|宏大战线 (70v100 · 240% · 大编制大会战)",
            "均衡標準 (25v25 · 140% · 2坦/隊)|鋼鐵步坦 (40v40 · 160% · 3坦步坦協同)|塹壕猛攻 (50v60 · 200% · 猛烈突擊)|宏大戰線 (70v100 · 240% · 大編制大會戰)",
            "Balanced (25v25 · 140% · 2 Tanks)|Combined Arms (40v40 · 160% · 3 Tanks)|Trench Assault (50v60 · 200% · HE Rush)|Grand Frontline (70v100 · 240% · Massive)",
            "バランス標準 (25v25 · 140% · 2両)|諸兵科連合 (40v40 · 160% · 3両)|塹壕強襲 (50v60 · 200% · 猛攻)|大規模前線 (70v100 · 240% · 大編成)",
            "균형 표준 (25v25 · 140% · 2대)|제병협동 (40v40 · 160% · 3대)|참호 돌격 (50v60 · 200% · 맹공)|대규모 전선 (70v100 · 240% · 대편제)",
            "Ausgewogen (25v25 · 140% · 2 Pz.)|Verbundene Waffen (40v40 · 160% · 3 Pz.)|Grabensturm (50v60 · 200%)|Großfront (70v100 · 240%)",
            "Équilibré (25v25 · 140% · 2 chars)|Interarmes (40v40 · 160% · 3 chars)|Assaut tranchées (50v60 · 200%)|Grand Front (70v100 · 240%)",
            "Баланс (25v25 · 140% · 2 танка)|Общевойсковой (40v40 · 160% · 3 танка)|Штурм окопов (50v60 · 200%)|Большой фронт (70v100 · 240%)");
        A("btnApplyStyle", "应用预设", "套用預設", "Apply",
            "適用", "적용", "Anwenden",
            "Appliquer", "Применить");
        A("tipBattlePresets",
            "一键切换 4 套经典战局节奏预设（同步调整兵力、难度、火力节奏、坦克编制与侧翼渗透 GR 周期，点击后可再按需微调）。",
            "一鍵切換 4 套經典戰局節奏預設（同步調整兵力、難度、火力節奏、坦克編制與側翼滲透 GR 週期，點擊後可再按需微調）。",
            "One-click battle style presets configuring troop counts, AI difficulty, fire cadence, armor limits, and flank GR pacing (can be customized afterward).",
            "兵力・難易度・射撃頻度・戦車編成・側面GR間隔を一括適用する4種の戦局プリセットです。",
            "병력, 난이도, 화력 템포, 전차 편제 및 측면 GR 주기를 한 번에 설정하는 4종 전투 프리셋입니다.",
            "Ein-Klick-Gefechtsvorlagen für Truppenstärke, KI-Schwierigkeit, Feuerrate, Panzer und Flanken-GR.",
            "Préréglages en un clic pour effectifs, difficulté IA, cadence de tir, chars et GR de flanc.",
            "Пресеты в один клик: численность, сложность ИИ, темп огня, бронетехника и фланговые GR.");
        A("tipDefSpGrRespawn",
            "黑圈内防守方驻军点（GR）被毁后，若在下方等待时间（默认 120 秒）内进攻方未能拿下该点，且防守方重新夺回并稳控黑圈，系统自动在点内重新生成防守方 GR（冲突与攻防模式均生效；局内修改约 1 秒生效）。",
            "黑圈內防守方駐軍點（GR）被毀後，若在下方等待時間（預設 120 秒）內進攻方未能拿下該點，且防守方重新奪回並穩控黑圈，系統自動在點內重新生成防守方 GR（衝突與攻防模式均生效；局內修改約 1 秒生效）。",
            "After a defender's strongpoint Garrison inside the black circle is destroyed, if attackers fail to capture the sector for the configured delay below (default 120s) and defenders retake and hold the black circle, a new strongpoint Garrison automatically spawns (works in Warfare & Offensive; updates live ~1s).",
            "拠点黒円内の防衛側ギャリソン（GR）が破壊された後、下の待機時間（既定120秒）内に攻撃側が拠点を奪えず防衛側が黒円を奪還・保持すると、拠点内GRを自動再構築します（ウォーフェア・攻防両対応、約1秒反映）。",
            "거점 검은 원 내 방어측 거점(GR)이 파괴된 뒤 아래 대기 시간(기본 120초) 동안 공격측이 점령하지 못하고 방어측이 거점을 탈환·유지하면 점 내 GR이 자동 재생성됩니다 (워페어/오펜시브 지원, 약 1초 반영).",
            "Wird die Verteidiger-Garnison im schwarzen Kreis zerstört und die Angreifer erobern den Sektor innerhalb der Wartezeit unten (Std. 120 s) nicht, baut sich bei Rückeroberung und Halten des Kreises automatisch eine neue GR auf (Kriegsführung & Offensiv, live ~1 s).",
            "Si la garnison défensive du point fort est détruite et que les attaquants échouent à capturer pendant le délai ci-dessous (défaut 120 s) alors que les défenseurs reprennent et tiennent le cercle, une nouvelle GR apparaît (Guerre & Offensive, ~1 s).",
            "Если гарнизон обороны в чёрном круге уничтожен, атакующие не захватили точку за время ожидания ниже (по умолч. 120 с), а оборона вернула и удержала круг — GR в точке появится снова (Война и Наступление, ~1 с).");
        A("lblDefSpGrRespawnSec", "防守 GR 重生等待时间 (秒)", "防守 GR 重生等待時間 (秒)", "Defender GR Retake Delay (s)",
            "防衛GR再構築の待機時間 (秒)", "방어 GR 재생성 대기 시간 (초)", "Verteidiger-GR-Wartezeit (Sek.)",
            "Délai reconstruction GR (s)", "Ожидание авто-GR обороны (с)");
        A("tipDefSpGrRespawnSec",
            "黑圈防守方 GR 被毁后需守住未失点的最短等待时间（30–900 秒，默认 120 秒 = 2 分钟）；期满且防守方重夺并稳控黑圈后自动重生点内 GR。局内修改约 1 秒生效；关闭上方开关时此项停用。",
            "黑圈防守方 GR 被毀後需守住未失點的最短等待時間（30–900 秒，預設 120 秒 = 2 分鐘）；期滿且防守方重奪並穩控黑圈後自動重生點內 GR。局內修改約 1 秒生效；關閉上方開關時此項停用。",
            "Minimum survival window in seconds after the defender's strongpoint GR is lost before auto-respawn triggers once defenders reclaim and hold the black circle (30–900s, default 120s = 2 min). Updates live (~1s); disabled when Auto-Rebuild Retaken Strongpoint GR is off.",
            "防衛側拠点GRが破壊されてから、防衛側が黒円を奪還・維持した際に自動再構築が発動するまでの最短待機時間（30〜900秒、既定120秒＝2分）。試合中約1秒反映；上のスイッチがオフ時は無効。",
            "방어측 거점 GR 파괴 후 방어측이 검은 원을 탈환·유지했을 때 자동 재생성이 발동하기까지의 최소 대기 시간(30~900초, 기본 120초 = 2분). 게임 중 약 1초 반영, 위 옵션 해제 시 비활성화.",
            "Mindestwartezeit in Sekunden nach Verlust der Verteidiger-GR, bevor bei Rückeroberung & Halten des Kreises die automatische GR-Erstellung auslöst (30–900 s, Std. 120 s = 2 Min.). Wirkt live (~1 s).",
            "Délai minimal en secondes après la perte de la GR défensive avant reconstruction automatique dès reprise et maintien du cercle (30–900 s, défaut 120 s = 2 min). Effet en direct (~1 s).",
            "Минимальное время ожидания в секундах после потери GR обороны до автовозрождения при возврате и удержании круга (30–900 с, по умолч. 120 с = 2 мин). Действует сразу (~1 с).");
        A("lblDefRearGrDist", "防守方点后回防 GR 距离 (米)", "防守方點後回防 GR 距離 (米)", "Defender Rear GR Distance (m)",
            "防衛側後方GR距離 (m)", "방어측 후방 GR 거리 (m)", "Verteidiger-Rück-GR Dist. (m)",
            "Dist. GR arrière déf. (m)", "Дист. тылового GR обор. (м)");
        A("tipDefRearGrDist",
            "攻防模式下防守方在黑圈据点后方自动建立回防 GR（def_rear）时距黑圈边缘的距离（30–300 米，步进 10 米，默认 100 米 = 较旧版 50 米后移 +50 米）。局内修改约 1 秒生效于后续新建回防 GR。",
            "攻防模式下防守方在黑圈據點後方自動建立回防 GR（def_rear）時距黑圈邊緣的距離（30–300 公尺，步進 10 公尺，預設 100 公尺 = 較舊版 50 公尺後移 +50 公尺）。局內修改約 1 秒生效於後續新建回防 GR。",
            "Distance in meters behind the defending strongpoint black-circle rim where the Offensive defender's rear fallback Garrison (def_rear) spawns (30–300m, step 10m, default 100m — +50m further back than old 50m). Updates live (~1s).",
            "オフェンシブで防衛側の後方リスポーンGR（def_rear）を拠点黒円の外縁から何m後方に設置するか設定します（30〜300m、10m刻み、既定100m＝旧50mより+50m後方）。試合中約1秒反映。",
            "오펜시브 모드에서 방어측 후방 복귀 거점(def_rear)이 거점 검은 원 외곽으로부터 얼마나 뒤에 생성될지 설정합니다(30~300m, 10m 단위, 기본 100m = 기존 50m 대비 +50m 후방). 약 1초 반영.",
            "Abstand in Metern hinter dem Verteidiger-Kreisrand für die hintere Ausweich-Garnison (def_rear) in Offensive (30–300 m, 10-m-Schritte, Std. 100 m = +50 m weiter hinten). Wirkt live (~1 s).",
            "Distance en mètres derrière le cercle du point fort pour la garnison de repli défensive (def_rear) en Offensive (30–300 m, pas 10 m, défaut 100 m = +50 m). Effet ~1 s.",
            "Дистанция в метрах за границей чёрного круга для тылового гарнизона обороны (def_rear) в «Наступлении» (30–300 м, шаг 10 м, по умолч. 100 м = на +50 м дальше). Действует ~1 с.");
        A("lblAllowBombTankDestroyGR", "允许轰炸/坦克炮摧毁防守黑圈 GR", "允許轟炸/坦克砲摧毀防守黑圈 GR", "Bombing/Tanks Destroy Defender SP GR",
            "爆撃・戦車砲で防衛拠点GRを破壊", "폭격·전차포의 방어 거점 GR 파괴 허용", "Bomben/Panzer zerstören Vert.-Kreis-GR",
            "Bombes/chars détruisent GR du point", "Бомбы/танки бьют GR обороны в круге");
        A("tipAllowBombTankDestroyGR",
            "仅针对防守方的黑圈据点内 GR 控制轰炸（地毯轰炸/精确打击/炮击）与坦克炮/自行火炮炮弹能否摧毁：\n• 开启（默认）：允许轰炸与坦克/自火炮弹摧毁防守方的黑圈内 GR。\n• 关闭：防守方黑圈内 GR 也免疫轰炸与坦克/自火炮弹。\n• 进攻方的 GR 及非黑圈回防 GR 始终不受轰炸/坦克炮影响，只能由步兵贴近踩/手动拆除（前哨站 OP 规则不变）。",
            "僅針對防守方的黑圈據點內 GR 控制轟炸（地毯轟炸/精確打擊/砲擊）與坦克砲/自行火砲砲彈能否摧毀：\n• 開啟（預設）：允許轟炸與坦克/自火砲彈摧毀防守方的黑圈內 GR。\n• 關閉：防守方黑圈內 GR 也免疫轟炸與坦克/自火砲彈。\n• 進攻方的 GR 及非黑圈回防 GR 始終不受轟炸/坦克砲影響，只能由步兵貼近踩/手動拆除（前哨站 OP 規則不變）。",
            "Applies STRICTLY to the defending team's strongpoint (black-circle) Garrison:\n• Enabled (Default): bombing runs, artillery, and tank/SPG shells can destroy the defender's black-circle GR.\n• Disabled: defender's black-circle GR is also immune to bombing & tank/SPG shells.\n• Attacking GRs and rear fallback GRs are ALWAYS immune to bombing/tank shells and can only be dismantled/overrun by infantry (Outposts unchanged).",
            "防衛側の拠点黒円内GRのみを対象に爆撃・砲撃・戦車砲/自走砲弾での破壊を制御します：\n• オン（既定）：防衛側黒円内GRを爆撃・戦車砲で破壊可能。\n• オフ：防衛側黒円内GRも爆撃・戦車砲ダメージを無効化。\n• 攻撃側GRおよび後方GRは常に爆撃・戦車砲無効（歩兵の手動解体のみ）。",
            "방어측 거점 검은 원 내부 GR에만 폭격·포격·전차포/자주포 파괴 여부를 적용합니다:\n• 켜짐(기본): 방어측 검은 원 GR을 폭격/전차포로 파괴 가능.\n• 꺼짐: 방어측 검은 원 GR도 폭격/전차포 면역.\n• 공격측 GR 및 후방 GR은 항상 폭격/전차포 면역(보병 직접 해체만 가능).",
            "Gilt NUR für die Verteidiger-Garnison im schwarzen Kreis:\n• Aktiv (Std.): Bomben, Artillerie & Panzer-/SPG-Granaten zerstören diese GR.\n• Aus: auch diese GR ist immun.\n• Angreifer-GRs & hintere GRs sind IMMER immun (nur Infanterie-Abbau).",
            "S'applique UNIQUEMENT à la garnison défensive dans le cercle noir :\n• Activé (Défaut) : bombes, artillerie et obus de char/automoteur peuvent la détruire.\n• Désactivé : elle est aussi immunisée.\n• Les GR attaquantes et arrière restent TOUJOURS immunisées (démantèlement à pied uniquement).",
            "Действует ТОЛЬКО на гарнизон обороны внутри чёрного круга:\n• Вкл. (умолч.): бомбы, арта и снаряды танков/САУ уничтожают этот GR.\n• Выкл.: этот GR также неуязвим.\n• GR атакующих и тыловые GR ВСЕГДА неуязвимы к бомбам/танкам (только пехотный разбор).");
        A("tipBotRespawn",
            "控制 AI 步兵阵亡后的复活等待秒数（1–60 秒，默认 5 秒）。局内修改后约 1 秒实时生效，并立即缩短当前等待中 Bot 的倒计时。",
            "控制 AI 步兵陣亡後的復活等待秒數（1–60 秒，預設 5 秒）。局內修改後約 1 秒即時生效，並立即縮短當前等待中 Bot 的倒數。",
            "Respawn delay in seconds for fallen AI infantry (1–60s, default 5s). Updates live within ~1s and immediately clamps waiting bots.",
            "AI歩兵の死亡から復活までの待機時間（1〜60秒、既定5秒）。試合中も約1秒で反映され待機中のBotにも即適用されます。",
            "AI 보병 사망 후 부활 대기 시간(1~60초, 기본 5초). 게임 중 약 1초 내 즉시 반영되며 대기 중인 봇에도 적용됩니다.",
            "Wartezeit bis zum Respawn gefallener KI-Infanterie (1–60 s, Std. 5 s). Wirkt live binnen ~1 s.",
            "Délai de réapparition des bots d'infanterie (1–60 s, défaut 5 s). Appliqué en direct (~1 s).",
            "Задержка возрождения пехоты ИИ (1–60 с, по умолч. 5 с). Действует сразу (~1 с).");
        A("hdrUniformMode", "全局着装模式与面部", "全局著裝模式與面部", "Global Uniform Mode & Heads", "全体服装モード・顔", "전체 복장 모드 · 얼굴", "Uniform-Modus & Gesichter", "Mode tenues & visages", "Режим формы и лица");
        A("hdrPerfPreset", "性能预设与快速切换", "效能預設與快速切換", "Performance Presets & Quick Switch", "性能プリセット・クイック切替", "성능 프리셋 및 빠른 전환", "Leistungs-Presets", "Préréglages Performances", "Пресеты производительности");
        A("hdrPerfBot", "Bot 性能细项（CPU / 动作流畅度）", "Bot 效能細項（CPU / 動作流暢度）", "Bot Performance (CPU / Animation)", "Bot性能詳細（CPU・動作滑らかさ）", "봇 성능 세부 (CPU / 모션)", "Bot-Leistung (CPU / Animation)", "Performances Bots (CPU / Anim)", "Производительность ИИ");
        A("hdrPerfWorld", "画面与场景优化（草地 / 植被 / 阴影 / 粒子）", "畫面與場景最佳化（草地 / 植被 / 陰影 / 粒子）", "World & Graphics (Grass / Foliage / Shadows)", "画面・シーン最適化（草・植生・影）", "화면 및 환경 최적화 (풀 / 식생 / 그림자)", "Welt & Grafik (Gras / Laub / Schatten)", "Monde & Graphismes (Herbe / Ombres)", "Графика и сцена (Трава / Тени)");
        A("lblPerfProfile", "性能档位", "效能檔位", "Perf Preset", "性能プリセット", "성능 프리셋", "Preset", "Préréglage", "Профиль");
        A("btnPerfVanilla", "0 档原版", "0 檔原版", "0 · Vanilla", "0 · 標準", "0 · 원판", "0 · Standard", "0 · Vanilla", "0 · Стандарт");
        A("btnPerfRec", "★ 推荐 (2 档)", "★ 推薦 (2 檔)", "★ Balanced (2)", "★ 推奨 (2)", "★ 권장 (2)", "★ Empf. (2)", "★ Recomm. (2)", "★ Реком. (2)");
        A("btnPerfSmooth", "丝滑60Hz+极简画面", "絲滑60Hz+極簡畫面", "60Hz Bots + Low GFX", "60Hz維持+軽量画面", "60Hz봇+최저그래픽", "60Hz Bots + Niedr. GFX", "Bots 60Hz + GFX Bas", "60Гц ИИ + Мин. граф.");
        A("perfHint",
            "选 0~5 档自动套用下方参数；手动改任意细项自动切为「自定义」并在约 1 秒内局内热生效（不改 GameUserSettings.ini，不影响联机）。",
            "選 0~5 檔自動套用下方參數；手動改任意細項自動切為「自訂」並在約 1 秒內局內熱生效（不改 GameUserSettings.ini，不影響連線）。",
            "Presets 0-5 fill all sub-options below; changing any sub-option switches to Custom and applies live (~1s) without editing GameUserSettings.ini.",
            "0〜5で下位項目を一括設定。個別変更すると「カスタム」になり約1秒で即時反映（GameUserSettings.iniは変更しません）。",
            "0~5 프리셋 선택 시 세부 항목 자동 적용. 항목 개별 변경 시 사용자 지정으로 전환되어 약 1초 내 실시간 반영됩니다.",
            "Presets 0–5 setzen alle Optionen; manuelle Änderungen wechseln zu Benutzerdefiniert und wirken live (~1 s).",
            "Les préréglages 0–5 remplissent tout ; toute modification passe en Personnalisé en direct (~1 s).",
            "Пресеты 0–5 заполняют все поля; любое ручное изменение включает Свой режим и действует сразу (~1 с).");
        A("tipPerfPreset",
            "• 0 档原版：完全关闭所有降频、去阴影、低模 LOD 和场景优化（100% 原生分辨率，仅保留防 50m 滑步修复）。\n• 1 档轻度：肉眼几乎零画损，开启屏外裁剪、关闭地图暂停小地图图标与草地阴影优化。\n• 2 档推荐：60/30/20Hz 远处平滑不抽帧 + 原生远距 URO，兼顾画质与 50–100 Bot 流畅度。\n• 3~4 档性能/强力：适合 100–160 Bot 稳帧大战（100% 原生分辨率 + 多线程渲染 CVar）。\n• 5 档极致：最大人数上限（150–255 Bot）专用（含 85% 渲染缩放 + 隐藏 80m 外友军标记）。\n• 快捷按钮「丝滑60Hz+极简画面」：可见 Bot 保持 60Hz 丝滑动作，同时屏外/远距 Bot 仍正常节流移动与 AI，并关闭阴影、删草地、隐藏无碰撞灌木（保持 100% 原生分辨率）。",
            "• 0 檔原版：完全關閉所有降頻、去陰影、低模 LOD 與場景最佳化（100% 原生解析度）。\n• 1 檔輕度：幾乎零畫損，開啟屏外裁剪、關閉地圖暫停小地圖圖示與草地陰影最佳化。\n• 2 檔推薦：60/30/20Hz 遠處平滑不抽幀 + 原生遠距 URO，兼顧畫質與 50–100 Bot 流暢度。\n• 3~4 檔：適合 100–160 Bot 穩幀大戰（100% 原生解析度 + 多執行緒 CVar）。\n• 5 檔極致：最大人數上限專用（含 85% 渲染縮放 + 隱藏 80m 外友軍標記）。\n• 「絲滑60Hz+極簡畫面」：可見 Bot 保持 60Hz 絲滑，屏外/遠距仍正常節流移動與 AI，同時關陰影、刪草地、隱藏無碰撞灌木。",
            "• 0 Vanilla: zero throttling, vanilla shadows/LOD/grass/foliage and 100% native scale.\n• 1 Light: virtually zero visual loss (off-screen cull + closed-map minimap pause).\n• 2 Balanced (Rec): smooth 60/30/20Hz + native distant URO for 50-100 bots.\n• 3-4 Perf/Strong: 100-160 bots at 100% native scale + UE4 multithreading CVars.\n• 5 Extreme: max bot count (150-255), sets 85% render scale + hides >80m friendly markers.\n• '60Hz Bots + Low GFX': keeps visible bots silky 60Hz while off-screen/distant bots still throttle movement & AI, plus shadows/grass/non-colliding bushes off (100% scale).",
            "• 0 標準：最適化オフ（100%解像度）。\n• 1 軽度：ほぼ無劣化（画面外停止・小地図停止）。\n• 2 推奨：60/30/20Hz＋遠距離UROで50〜100人向け。\n• 3〜4 性能：100〜160人向け（100%解像度＋マルチスレッドCVar）。\n• 5 極限：最大人数向け（描画85%＋80m超マーカー非表示）。\n• 「60Hz維持+軽量画面」：可視Botは60Hz維持しつつ画面外/遠距離の移動・AIは適切に節約し、影・草・無衝突茂みをオフ。",
            "• 0 원판: 모든 최적화 끄기 (100% 네이티브).\n• 1 경량: 화질 손실 거의 없음.\n• 2 권장: 60/30/20Hz + 원거리 URO로 50~100봇 균형.\n• 3~4 성능: 100~160봇 (100% 해상도 + 멀티스레드 CVar).\n• 5 극한: 최대 봇 수 전용 (85% 스케일 + 80m 밖 마커 숨김).\n• '60Hz봇+최저그래픽': 시야 내 봇은 60Hz 부드럽게 유지하고 화면 밖/원거리 이동·AI는 절약하며 그림자/풀/비충돌 덤불 끄기.",
            "• 0 Standard: keine Optimierung (100% nativ).\n• 1 Leicht: kaum sichtbare Änderungen.\n• 2 Empfohlen: flüssig 60/30/20 Hz + Fern-URO für 50–100 Bots.\n• 3–4 Leistung: 100–160 Bots (100% nativ + Multithreading-CVars).\n• 5 Extrem: max. Bots (85% Render-Skala + Marker >80 m aus).\n• '60Hz Bots + Niedr. GFX': sichtbare Bots 60 Hz, Off-Screen/ferne Bots drosseln Bewegung & KI.",
            "• 0 Vanilla : aucune optimisation (100% natif).\n• 1 Léger : quasi aucune perte visuelle.\n• 2 Recommandé : fluide 60/30/20 Hz + URO distant pour 50–100 bots.\n• 3–4 Perf : 100–160 bots (100% natif + CVars multithread).\n• 5 Extrême : max bots (échelle 85% + marqueurs >80 m masqués).\n• 'Bots 60Hz + GFX Bas' : bots visibles à 60 Hz tout en économisant mouvement/IA hors-écran.",
            "• 0 Стандарт: без оптимизаций (100% натив.).\n• 1 Лёгкий: почти без потерь графики.\n• 2 Реком.: плавные 60/30/20 Гц + дальний URO для 50–100 ботов.\n• 3–4 Произв.: 100–160 ботов (100% + многопоточные CVar).\n• 5 Экстрим: макс. ботов (масштаб 85% + скрытие маркеров >80 м).\n• '60Гц ИИ + Мин. граф.': видимые боты 60 Гц, а вне экрана/вдалеке движение и ИИ экономят CPU.");
        A("perfProfileItems",
            "0 档 · 原版无优化（极致画质）|1 档 · 轻度优化（高画质优先）|2 档 · ★ 均衡优化（推荐：画质与性能）|3 档 · 性能优先（100 Bot 流畅）|4 档 · 强力性能（120~160 Bot）|5 档 · ⚡ 极致性能（最大人数上限）|6 档 · 自定义（自由组合下方细项）",
            "0 檔 · 原版無最佳化（極致畫質）|1 檔 · 輕度最佳化（高畫質優先）|2 檔 · ★ 均衡最佳化（推薦：畫質與效能）|3 檔 · 效能優先（100 Bot 流暢）|4 檔 · 強力效能（120~160 Bot）|5 檔 · ⚡ 極致效能（最大人數上限）|6 檔 · 自訂（自由組合下方細項）",
            "0 · Vanilla (No Optimization)|1 · Light (High Fidelity)|2 · ★ Balanced (Recommended)|3 · Performance (100 Bots)|4 · Strong (120-160 Bots)|5 · ⚡ Extreme (Max Bots)|6 · Custom (Mix Below)",
            "0 · 標準（最適化なし）|1 · 軽度（高画質優先）|2 · ★ バランス（推奨）|3 · 性能優先（100 Bot）|4 · 強力性能（120〜160 Bot）|5 · ⚡ 極限性能（最大人数）|6 · カスタム（個別設定）",
            "0 · 원판 (최적화 없음)|1 · 경량 (고화질 우선)|2 · ★ 균형 (권장)|3 · 성능 우선 (100봇)|4 · 강력 성능 (120~160봇)|5 · ⚡ 극한 성능 (최대 인원)|6 · 사용자 지정",
            "0 · Standard (Keine Opt.)|1 · Leicht (Hohe Grafik)|2 · ★ Ausgewogen (Empf.)|3 · Leistung (100 Bots)|4 · Stark (120–160 Bots)|5 · ⚡ Extrem (Max. Bots)|6 · Benutzerdefiniert",
            "0 · Vanilla (Sans opt.)|1 · Léger (Haute qualité)|2 · ★ Équilibré (Recomm.)|3 · Performance (100 bots)|4 · Fort (120–160 bots)|5 · ⚡ Extrême (Max bots)|6 · Personnalisé",
            "0 · Стандарт (Без опт.)|1 · Лёгкий (Высокая граф.)|2 · ★ Баланс (Реком.)|3 · Производ. (100 ботов)|4 · Сильный (120–160)|5 · ⚡ Экстрим (Макс. ботов)|6 · Свой режим");

        A("lblPerfAnimRate", "Bot 动作刷新率", "Bot 動作更新率", "Bot Anim Rate", "Bot動作レート", "봇 모션 주사율", "Bot-Anim.-Rate", "Fréq. anim. bots", "Частота аним. ИИ");
        A("lblPerfBotShadow", "Bot 自身阴影", "Bot 自身陰影", "Bot Shadows", "Botの影", "봇 그림자", "Bot-Schatten", "Ombres bots", "Тени ботов");
        A("lblPerfBotLod", "Bot 模型精度", "Bot 模型精度", "Bot Model LOD", "BotモデルLOD", "봇 모델 LOD", "Bot-Modell-LOD", "LOD modèles bots", "LOD моделей ИИ");
        A("lblPerfAiThink", "AI 思维与物理", "AI 思維與物理", "AI Think & Phys", "AI思考・物理", "AI 연산 · 물리", "KI-Takt & Physik", "Cerveau IA & Phys", "ИИ и физика");
        A("lblPerfCorpse", "阵亡尸体清理", "陣亡屍體清理", "Corpse Cleanup", "死体クリーン", "시체 정리 시간", "Leichen-Cleanup", "Nettoyage corps", "Уборка тел");
        A("lblPerfOffscreenCull", "屏外裁剪（身后/遮挡 Bot 暂停骨骼，零画损）", "屏外裁剪（身後/遮擋 Bot 暫停骨骼，零畫損）", "Off-screen Bone Culling (0Hz off-screen, no loss)", "画面外ボーン停止（カメラ外の骨格停止・無劣化）", "화면 밖 본 컬링 (시야 밖 스켈레톤 정지, 무손실)", "Off-Screen-Skelett-Culling (0 Hz außerhalb)", "Culling squelette hors-écran (0 Hz, sans perte)", "Отсечение костей за экраном (0 Гц вне камеры)");
        A("lblPerfAutoGov", "自适应帧率降档（<50/37 FPS 自动收紧预算）", "自適應幀率降檔（<50/37 FPS 自動收緊預算）", "Adaptive FPS Governor (tighten below 50/37 FPS)", "自動FPSガバナー（50/37 FPS未満で予算自動削減）", "적응형 FPS 제어 (50/37 FPS 미만 시 자동 축소)", "Adaptiver FPS-Regler (Drosselung <50/37 FPS)", "Régulateur FPS adaptatif (réduit <50/37 FPS)", "Адаптивный FPS-регулятор (снижение <50/37 FPS)");
        A("lblPerfMapIconCull", "关闭地图暂停小地图图标刷新（零画损省 UI）", "關閉地圖暫停小地圖圖示更新（零畫損省 UI）", "Pause Minimap Icons When Map Closed (Saves UI)", "マップ非表示時は小地図アイコン停止（省CPU）", "지도 닫힘 시 미니맵 아이콘 갱신 중지 (UI 절약)", "Minimap-Icons pausieren wenn Karte zu (spart CPU)", "Pause icônes minicarte si carte fermée (éco CPU)", "Пауза иконок миникарты при закрытой карте");
        A("lblPerfFarMarkerCull", "隐藏 80m 外友军头顶标记（减少远距 UI 重绘）", "隱藏 80m 外友軍頭頂標記（減少遠距 UI 重繪）", "Hide Friendly Overhead Markers >80m (Saves UI)", "80m超の味方頭上マーカーを非表示（UI負荷減）", "80m 밖 아군 머리 위 마커 숨김 (UI 부하 감소)", "Verb.-Marker >80 m ausblenden (spart UI-Last)", "Masquer marqueurs alliés >80 m (allège l'UI)", "Скрыть маркеры союзников >80 м (меньше UI)");
        A("lblPerfScreenPct", "渲染分辨率缩放", "渲染解析度縮放", "Render Scale", "描画解像度スケール", "렌더 해상도 스케일", "Render-Skala", "Échelle rendu", "Масштаб рендера");
        A("screenPctNative", "100% 原生", "100% 原生", "100% Native", "100% 原寸", "100% 네이티브", "100% Nativ", "100% Natif", "100% Натив.");
        A("lblUe4ssDebug", "UE4SS 开发者调试模式（开启控制台与调试 Hook）", "UE4SS 開發者除錯模式（開啟控制台與除錯 Hook）", "UE4SS Developer Debug Mode (Console & Hooks)", "UE4SS 開発者デバッグモード（コンソール＆Hook）", "UE4SS 개발자 디버그 모드 (콘솔 및 디버그 Hook)", "UE4SS Entwickler-Debugmodus (Konsole & Hooks)", "Mode Débogage UE4SS (Console & Hooks)", "Режим отладки UE4SS (Консоль и хуки)");
        A("ue4ssDebugHint",
            "(默认关闭提帧；开启与 NVIDIA Alt+Z 录屏冲突，需重启生效)",
            "(預設關閉提幀；開啟與 NVIDIA Alt+Z 錄影衝突，需重啟生效)",
            "(Off for FPS & NVIDIA Alt+Z overlay; restart game after change)",
            "(既定オフ・オンでNVIDIA Alt+Z録画と競合、変更後再起動)",
            "(기본 꺼짐·켜면 NVIDIA Alt+Z 녹화와 충돌, 변경 후 재시작)",
            "(Aus für FPS & NVIDIA Alt+Z-Overlay; Neustart nötig)",
            "(Désactivé pour FPS & NVIDIA Alt+Z ; redémarrer)",
            "(Выкл. для FPS и NVIDIA Alt+Z; нужен перезапуск)");

        A("perfAnimItems",
            "原版 60Hz（可见丝滑，屏外/远距仍节流）|高画质（60/30/20Hz · 250m）|均衡推荐（60/30/20Hz · 160m）|性能优先（60/30/15Hz · 110m）|强力（60/25/12.5Hz · 85m）|极致（60/20/10Hz · 65m）",
            "原版 60Hz（可見絲滑，屏外/遠距仍節流）|高畫質（60/30/20Hz · 250m）|均衡推薦（60/30/20Hz · 160m）|效能優先（60/30/15Hz · 110m）|強力（60/25/12.5Hz · 85m）|極致（60/20/10Hz · 65m）",
            "Vanilla 60Hz (Visible smooth, off-screen throttled)|High (60/30/20Hz · 250m)|Balanced (60/30/20Hz · 160m)|Perf (60/30/15Hz · 110m)|Strong (60/25/12.5Hz · 85m)|Extreme (60/20/10Hz · 65m)",
            "標準 60Hz（可視滑らか・画面外/遠距離節流）|高画質 (60/30/20Hz)|バランス推奨 (60/30/20Hz)|性能優先 (60/30/15Hz)|強力 (60/25/12.5Hz)|極限 (60/20/10Hz)",
            "원판 60Hz (가시 부드러움, 화면밖/원거리 절약)|고화질 (60/30/20Hz)|균형 권장 (60/30/20Hz)|성능 우선 (60/30/15Hz)|강력 (60/25/12.5Hz)|극한 (60/20/10Hz)",
            "Standard 60 Hz (Sichtbar flüssig, fern gedrosselt)|Hoch (60/30/20 Hz)|Ausgewogen (60/30/20 Hz)|Leistung (60/30/15 Hz)|Stark (60/25/12,5 Hz)|Extrem (60/20/10 Hz)",
            "Vanilla 60 Hz (Visibles fluides, hors-écran éco)|Haut (60/30/20 Hz)|Équilibré (60/30/20 Hz)|Perf (60/30/15 Hz)|Fort (60/25/12,5 Hz)|Extrême (60/20/10 Hz)",
            "Стандарт 60 Гц (Видимые плавно, вне экрана эконом.)|Выс. (60/30/20 Гц)|Баланс (60/30/20 Гц)|Произв. (60/30/15 Гц)|Сильн. (60/25/12.5 Гц)|Экстрим (60/20/10 Гц)");
        A("perfBotShadowItems",
            "原版全开（全图阴影）|150m 身体阴影（轻度）|110m 身体阴影（推荐）|45m 近距阴影（性能）|全关（关闭全部 Bot 阴影）",
            "原版全開（全圖陰影）|150m 身體陰影（輕度）|110m 身體陰影（推薦）|45m 近距陰影（效能）|全關（關閉全部 Bot 陰影）",
            "Vanilla (All On)|150m Body Shadow|110m Body Shadow (Rec)|45m Near Only|All Off (Max FPS)",
            "標準（全てオン）|150mまで|110mまで（推奨）|45mのみ|全オフ",
            "원판 (모두 켜기)|150m까지|110m까지 (권장)|45m 근거리만|모두 끄기",
            "Standard (Alle an)|150 m|110 m (Empf.)|Nur 45 m|Alle aus",
            "Vanilla (Toutes)|150 m|110 m (Recomm.)|45 m seul.|Toutes désact.",
            "Стандарт (Все)|150 м|110 м (Реком.)|45 м|Выкл. все");
        A("perfBotLodItems",
            "原版自动 LOD|远距低模（>110m 降模）|中远低模（>45m 降模）|全员强制低模（极限）",
            "原版自動 LOD|遠距低模（>110m 降模）|中遠低模（>45m 降模）|全員強制低模（極限）",
            "Vanilla Auto LOD|Far Low LOD (T2/T3)|Mid+Far Low LOD (T1-T3)|All Low LOD (Extreme)",
            "標準自動LOD|遠距離低LOD|中〜遠距離低LOD|全員低LOD（極限）",
            "원판 자동 LOD|원거리 저LOD|중·원거리 저LOD|전원 저LOD (극한)",
            "Standard Auto-LOD|Fern niedrig|Mittel+Fern niedrig|Alle niedrig (Extrem)",
            "LOD Auto Vanilla|Loin bas|Moyen+Loin bas|Tous bas (Extrême)",
            "Авто LOD (Стандарт)|Дальн. низк.|Средн.+Дальн.|Все низк. (Экстрим)");
        A("perfAiThinkItems",
            "原版全速（保留物理推挤）|轻度错峰（关物理推挤）|均衡错峰（推荐）|性能错峰（100 Bot）|极致省 CPU（最大人数）",
            "原版全速（保留物理推擠）|輕度錯峰（關物理推擠）|均衡錯峰（推薦）|效能錯峰（100 Bot）|極致省 CPU（最大人數）",
            "Vanilla Full (Phys On)|Light Stagger (No Push)|Balanced (Rec)|Performance (100 Bots)|Extreme CPU Saver",
            "標準フル（物理あり）|軽度分散|バランス（推奨）|性能優先|極限省CPU",
            "원판 최대 (물리 켜기)|경량 분산|균형 (권장)|성능 우선|극한 CPU 절약",
            "Standard Voll|Leicht gestaffelt|Ausgewogen (Empf.)|Leistung|Extrem CPU-sparend",
            "Vanilla Complet|Léger|Équilibré (Recomm.)|Performance|Éco CPU Extrême",
            "Стандарт Полн.|Лёгкий|Баланс (Реком.)|Производ.|Экстрим CPU");
        A("perfCorpseItems",
            "原版不干预|5 秒清理（均衡）|3 秒清理（性能）|2 秒极速清理（极致）",
            "原版不干預|5 秒清理（均衡）|3 秒清理（效能）|2 秒極速清理（極致）",
            "Vanilla Lifespan|5s Cleanup|3s Cleanup|2s Fast Cleanup",
            "標準|5秒で消去|3秒で消去|2秒で即時消去",
            "원판 유지|5초 정리|3초 정리|2초 고속 정리",
            "Standard|5 s|3 s|2 s (Schnell)",
            "Vanilla|5 s|3 s|2 s (Rapide)",
            "Стандарт|5 с|3 с|2 с (Быстро)");

        A("lblPerfGrass", "草地渲染", "草地渲染", "Grass Rendering", "草地レンダリング", "풀 렌더링", "Gras-Rendering", "Rendu de l'herbe", "Рендер травы");
        A("lblPerfFoliage", "植被与灌木", "植被與灌木", "Foliage & Bushes", "植生・茂み", "식생 및 덤불", "Laub & Büsche", "Végétation", "Растительность");
        A("lblPerfWorldShadow", "全局动态阴影", "全局動態陰影", "World Shadows", "全体動的影", "전역 동적 그림자", "Weltschatten", "Ombres globales", "Глоб. тени");
        A("lblPerfPostFx", "后处理与雾效", "後處理與霧效", "PostFX & Fog", "ポスト処理・霧", "후처리 및 안개", "PostFX & Nebel", "PostFX & Brouillard", "Постэффекты и туман");
        A("lblPerfSceneParticles", "场景细节与粒子", "場景細節與粒子", "Detail & Particles", "細部・パーティクル", "디테일 · 파티클", "Details & Partikel", "Détails & Particules", "Детали и частицы");

        A("perfGrassItems",
            "原版草地|关闭草地阴影|视距减半（50%，推荐）|极近视距（20%）|彻底删除草地（无空气墙）",
            "原版草地|關閉草地陰影|視距減半（50%，推薦）|極近視距（20%）|徹底刪除草地（無空氣牆）",
            "Vanilla Grass|Disable Grass Shadows|Half Distance (50%, Rec)|Near Only (20%)|Remove Grass Completely",
            "標準の草|草の影オフ|描画距離50%（推奨）|近距離20%のみ|草を完全削除",
            "원판 풀|풀 그림자 끄기|시야 50% (권장)|근거리 20%|풀 완전 제거",
            "Standard-Gras|Gras-Schatten aus|Halbe Distanz (50%)|Nur nah (20%)|Gras komplett aus",
            "Herbe Vanilla|Ombres herbe off|Distance 50% (Rec.)|Proche (20%)|Supprimer l'herbe",
            "Трава Стандарт|Без теней травы|Дист. 50% (Реком.)|Близко (20%)|Удалить траву");
        A("perfFoliageItems",
            "原版植被|降植被细节 + 关植被阴影（推荐）|隐藏无碰撞小灌木/麦穗（无空气墙）|强制隐藏全部植被（极限·保留碰撞）",
            "原版植被|降植被細節 + 關植被陰影（推薦）|隱藏無碰撞小灌木/麥穗（無空氣牆）|強制隱藏全部植被（極限·保留碰撞）",
            "Vanilla Foliage|Low LOD + No Foliage Shadow|Hide Non-Colliding Bushes/Crops|Hide All Foliage (Extreme, Coll. stays)",
            "標準植生|低LOD+植生影オフ（推奨）|無衝突の茂み・麦を非表示|全植生を非表示（衝突残存）",
            "원판 식생|저LOD+식생 그림자 끄기|비충돌 덤불/작물 숨김|모든 식생 숨김 (충돌 유지)",
            "Standard-Laub|Niedr. LOD + Ohne Schatten|Deko-Büsche aus (keine unsichtb. Wände)|Alles Laub aus (Kollision bleibt)",
            "Végétation Vanilla|LOD bas + Sans ombre|Masquer buissons déco (sûr)|Tout masquer (Extrême, coll. reste)",
            "Стандарт|Низк. LOD + Без теней|Скрыть декор. кусты (безопасно)|Скрыть всю растит. (коллизия ост.)");
        A("perfWorldShadowItems",
            "原版阴影|中阴影（2 级联 / 70% 距离）|低阴影（1 级联 / 40% 距离）|全关全局阴影（最大帧率）",
            "原版陰影|中陰影（2 級聯 / 70% 距離）|低陰影（1 級聯 / 40% 距離）|全關全局陰影（最大幀率）",
            "Vanilla Shadows|Medium (2 Cascades / 70%)|Low (1 Cascade / 40%)|All World Shadows Off",
            "標準の影|中（2カスケード/70%）|低（1カスケード/40%）|影を完全オフ",
            "원판 그림자|중간 (2단계 / 70%)|낮음 (1단계 / 40%)|전역 그림자 끄기",
            "Standard-Schatten|Mittel (2 Kask. / 70%)|Niedrig (1 Kask. / 40%)|Alle Schatten aus",
            "Ombres Vanilla|Moyen (2 casc. / 70%)|Bas (1 casc. / 40%)|Ombres désactivées",
            "Тени Стандарт|Средн. (2 каск./70%)|Низк. (1 каск./40%)|Выкл. все тени");
        A("perfPostFxItems",
            "原版后处理|精简（关模糊/景深/光晕/SSR）|低（再关 SSAO/泛光/距离场）|极致（连同远景雾全关）",
            "原版後處理|精簡（關模糊/景深/光暈/SSR）|低（再關 SSAO/泛光/距離場）|極致（連同遠景霧全關）",
            "Vanilla PostFX|Trim (No Blur/DOF/SSR/Shafts)|Low (+No SSAO/Bloom/DF)|Extreme (+Disable Fog)",
            "標準ポスト処理|軽量（ぼかし/SSRオフ）|低（+SSAO/Bloomオフ）|極限（+霧もオフ）",
            "원판 후처리|간소화 (블러/SSR 끄기)|낮음 (+SSAO/블룸 끄기)|극한 (+안개 끄기)",
            "Standard PostFX|Schlank (Ohne Blur/SSR)|Niedrig (+Ohne SSAO/DF)|Extrem (+Nebel aus)",
            "PostFX Vanilla|Allégé (Sans flou/SSR)|Bas (+Sans SSAO/DF)|Extrême (+Sans brouillard)",
            "ПостЭффекты Стандарт|Упрощ. (Без размыт./SSR)|Низк. (+Без SSAO/DF)|Экстрим (+Без тумана)");
        A("perfSceneParticlesItems",
            "原版细节与粒子|适度精简（装饰中 / 粒子 70%）|性能（装饰低 / 视距 70% / 粒子 45%）|极致（视距 50% / 粒子 30%）",
            "原版細節與粒子|適度精簡（裝飾中 / 粒子 70%）|效能（裝飾低 / 視距 70% / 粒子 45%）|極致（視距 50% / 粒子 30%）",
            "Vanilla Detail & FX|Trim (Mid Detail / 70% FX)|Perf (Low Detail / 70% View / 45% FX)|Extreme (50% View / 30% FX)",
            "標準ディテール|軽度（装飾中・粒子70%）|性能（装飾低・距離70%・粒子45%）|極限（距離50%・粒子30%）",
            "원판 디테일/효과|경량 (장식 중 / 파티클 70%)|성능 (장식 하 / 시야 70% / 45%)|극한 (시야 50% / 30%)",
            "Standard Details|Leicht (70% Partikel)|Leistung (70% Sicht / 45% FX)|Extrem (50% Sicht / 30% FX)",
            "Détails Vanilla|Allégé (70% particules)|Perf (Vue 70% / 45% FX)|Extrême (Vue 50% / 30% FX)",
            "Детали Стандарт|Умер. (70% частиц)|Произв. (Вид 70% / 45%)|Экстрим (Вид 50% / 30%)");

        A("tipPerfAnimRate",
            "控制不同距离上 Bot 骨骼动画的刷新率：\n• 选「原版 60Hz」时，屏幕内可见 Bot 保持满血 60Hz 丝滑动作，同时屏外与远距 Bot 仍按真实距离/视锥正常节流移动组件（CMC）、Actor Tick、35m 外头部骨骼与 AI 决策，不再浪费主线程 CPU！\n• 选 1–5 档时，中远距（>65–85m）还会恢复 UE4 原生 URO 平滑插值，兼顾顺滑与更高帧率。",
            "控制不同距離上 Bot 骨骼動畫的更新率：\n• 選「原版 60Hz」時，畫面內可見 Bot 保持 60Hz 絲滑動作，同時屏外與遠距 Bot 仍正常節流移動（CMC）、Actor Tick 與 AI 決策，不再浪費 CPU。\n• 選 1–5 檔時，遠距自動啟用 UE4 原生 URO 插值。",
            "Controls bot skeletal animation rate by distance:\n• 'Vanilla 60Hz' keeps visible bots silky 60Hz while off-screen and distant bots now properly throttle movement (CMC), Actor Tick, >35m HeadMesh, and AI thinking.\n• Levels 1–5 also re-enable native UE4 URO smooth interpolation at long range (>65–85m).",
            "距離ごとのBotアニメーション更新率を設定します。\n• 「標準 60Hz」は画面内の可視Botを60Hzで滑らかに保ちつつ、画面外・遠距離Botの移動(CMC)・ActorTick・AI思考を適切に節流します。\n• 1〜5では遠距離の原生UE4 URO補間も有効化します。",
            "거리별 봇 애니메이션 주사율을 제어합니다.\n• '원판 60Hz' 선택 시 화면 내 가시 봇은 60Hz로 부드럽게 유지하면서도 화면 밖/원거리 봇의 이동(CMC)·Actor Tick·AI 연산은 정상 절약됩니다.\n• 1~5단계는 원거리 네이티브 UE4 URO 보간을 활성화합니다.",
            "Steuert die Bot-Animationsfrequenz nach Distanz:\n• 'Standard 60 Hz' hält sichtbare Bots bei vollen 60 Hz, während Off-Screen- und ferne Bots Bewegung (CMC) & KI sauber drosseln.\n• Stufen 1–5 aktivieren zudem natives UE4-URO auf Distanz.",
            "Contrôle la fréquence d'animation des bots :\n• 'Vanilla 60 Hz' garde les bots visibles fluides à 60 Hz tout en économisant mouvement (CMC) et IA pour les bots hors-écran/lointains.\n• Niveaux 1–5 : active l'URO natif UE4 à longue distance.",
            "Частота анимации ботов по дистанции:\n• «Стандарт 60 Гц» оставляет видимых ботов плавными (60 Гц), а боты вне экрана и вдалеке экономят CPU на движении (CMC) и ИИ.\n• Уровни 1–5 включают нативный URO UE4 на дальней дистанции.");
        A("tipPerfBotShadow",
            "单独裁剪 AI Bot 自身的身体、头盔和武器阴影（不影响地形建筑阴影）。100 人大战时关闭 Bot 阴影收益显著。",
            "單獨裁剪 AI Bot 自身的身體、頭盔與武器陰影（不影響地形建築陰影）。",
            "Controls shadow casting for AI bot bodies, helmets and 3P weapons independently from world shadows.",
            "AI兵士の体・ヘルメット・武器の影を個別に制御します（建物や地形の影とは独立）。",
            "AI 봇 본체/헬멧/무기 그림자만 별도로 제어합니다.",
            "Steuert Schattenwürfe von KI-Bots unabhängig von den Weltschatten.",
            "Contrôle les ombres des bots indépendamment des ombres du monde.",
            "Управляет тенями самих ботов независимо от глобальных теней.");
        A("tipPerfBotLod",
            "通过原生 SetForcedLOD 强制中远距离 Bot 使用简化模型（LOD1–LOD3），有效降低大量同屏人数时的显卡顶点压力。",
            "透過原生 SetForcedLOD 強制中遠距離 Bot 使用簡化模型（LOD1–LOD3）。",
            "Uses native SetForcedLOD to render distant/all AI bots with simpler meshes (LOD1–LOD3), cutting GPU vertex cost.",
            "SetForcedLODで中遠距離のBotに軽量モデルを使用しGPU負荷を下げます。",
            "SetForcedLOD로 원거리 봇에 저폴리곤 모델을 적용해 GPU 부하를 줄입니다.",
            "Nutzt SetForcedLOD für einfachere Bot-Modelle auf Distanz.",
            "Utilise SetForcedLOD pour simplifier les modèles des bots à distance.",
            "Принудительно снижает детализацию моделей ботов на дистанции (LOD1–LOD3).");
        A("tipPerfAiThink",
            "调节 AI 战术决策错峰频率、射线检测预算，并关闭 Bot 间无用物理推挤（bEnablePhysicsInteraction）与隐藏 1P 模型。",
            "調節 AI 戰術決策錯峰頻率、射線檢測預算，並關閉 Bot 間無用物理推擠與隱藏 1P 模型。",
            "Tunes AI tactical brain cadence, raycast budget, hidden 1P mesh culling, and bot-to-bot physics push.",
            "AI思考の分散頻度、レイキャスト上限、非表示1Pモデル停止、物理押し合い無効化を調整します。",
            "AI 두뇌 연산 주기, 레이캐스트 예산, 물리 밀치기 비활성화를 조정합니다.",
            "Steuert KI-Denktakt, Raycast-Budget und Physik-Interaktion.",
            "Règle la fréquence de réflexion IA, les raycasts et la physique.",
            "Настраивает частоту ИИ-логики, лимит трассировок и физику.");
        A("tipPerfCorpse",
            "缩短 AI 阵亡后的布娃娃尸体保留时间，避免大规模交火时大量尸体物理计算拖慢帧率。",
            "縮短 AI 陣亡後的布娃娃屍體保留時間，避免大規模交火拖慢幀率。",
            "Shortens fallen bot ragdoll lifespan to reduce physics load during heavy firefights.",
            "死亡Botのラグドール残存時間を短縮して物理負荷を減らします。",
            "사망한 봇의 래그돌 유지 시간을 줄여 물리 부하를 낮춥니다.",
            "Verkürzt die Lebensdauer gefallener Bot-Ragdolls.",
            "Réduit la durée de vie des cadavres ragdoll des bots.",
            "Сокращает время исчезновения тел ботов для снижения нагрузки физики.");
        A("tipPerfGrass",
            "实时控制 UE4 地形草地（grass.Enable / grass.CullDistanceScale / grass.DisableDynamicShadows）。草地无碰撞，彻底删除绝不会出现空气墙，户外地图帧率提升明显。",
            "即時控制 UE4 地形草地。草地無碰撞，徹底刪除絕不會出現空氣牆，戶外地圖幀率提升明顯。",
            "Live control of UE4 landscape grass. Grass has no collision, so removing it gives a large outdoor FPS boost with zero invisible walls.",
            "UE4の地形草をリアルタイム制御。草には当たり判定がないため完全削除しても見えざる壁は発生しません。",
            "UE4 지형 풀을 실시간 제어합니다. 풀은 충돌이 없어 완전히 제거해도 투명 벽이 생기지 않습니다.",
            "Steuert UE4-Landschaftsgras live. Gras hat keine Kollision — komplettes Entfernen erzeugt keine unsichtbaren Wände.",
            "Contrôle l'herbe UE4 en direct. Sans collision, la supprimer ne crée aucun mur invisible.",
            "Управляет травой UE4 в реальном времени. У травы нет коллизии — удаление безопасно.");
        A("tipPerfOffscreenCull",
            "暂停玩家身后与被建筑/地形遮挡 Bot 的骨骼动画计算（0Hz），零画损大幅降低主线程动画 CPU 开销。",
            "暫停玩家身後與被遮擋 Bot 的骨骼動畫計算（0Hz），零畫損大幅降低主執行緒 CPU 開銷。",
            "Pauses skeletal animation updates (0Hz) for bots behind the camera or occluded — large CPU savings with zero visual loss.",
            "カメラ外や遮蔽物裏のBotの骨格更新を停止(0Hz)し、画質劣化なしでCPU負荷を大幅削減します。",
            "카메라 밖이나 가려진 봇의 스켈레톤 연산을 중지(0Hz)하여 화질 손실 없이 CPU 부하를 줄입니다.",
            "Pausiert Skelett-Updates (0 Hz) für Bots außerhalb der Sicht — große CPU-Ersparnis ohne Optikverlust.",
            "Met en pause le squelette (0 Hz) des bots hors caméra ou masqués — gros gain CPU sans perte visuelle.",
            "Останавливает расчёт костей (0 Гц) для ботов вне камеры — большая экономия CPU без потерь графики.");
        A("tipPerfAutoGov",
            "当实测帧率跌破 50 FPS 或 37 FPS 时，自动临时收紧射线预算与模型 LOD；帧率恢复后自动放回。",
            "當實測幀率跌破 50 / 37 FPS 時自動收緊射線預算與模型 LOD，恢復後自動放回。",
            "Automatically tightens AI raycast budget and bot LOD when FPS dips below 50 or 37 FPS, and relaxes once FPS recovers.",
            "FPSが50/37未満に落ちた際、自動的にレイキャスト予算とLODを絞ります。",
            "FPS가 50 또는 37 미만으로 떨어지면 자동으로 레이캐스트 예산과 LOD를 축소합니다.",
            "Drosselt Raycast-Budget und LOD automatisch unter 50/37 FPS und lockert sie bei Erholung wieder.",
            "Réduit automatiquement le budget raycast et le LOD sous 50/37 FPS puis rétablit dès que possible.",
            "Автоматически снижает лимит трассировок и LOD при падении ниже 50/37 FPS.");
        A("tipPerfMapIconCull",
            "未打开战术地图（M）时，暂停约 65 个小地图玩家图标（UHLLMapIcon_Player）的每帧 UI 刷新；按 M 打开地图瞬间恢复，零体验损失（默认开启）。",
            "未開啟戰術地圖（M）時暫停約 65 個小地圖圖示每幀刷新，打開地圖瞬間恢復，零體驗損失（預設開啟）。",
            "Pauses per-frame updates of ~65 minimap player icons (UHLLMapIcon_Player) while the Tactical Map (M) is closed; resumes instantly when opened. Zero gameplay loss (on by default).",
            "戦術マップ(M)を閉じている間、約65個の小地図アイコンの毎フレーム更新を停止し、開いた瞬間に再開します（既定オン）。",
            "전술 지도(M)가 닫혀 있을 때 약 65개 미니맵 아이콘의 매 프레임 갱신을 멈추며, 지도를 열면 즉시 복구됩니다(기본 켜짐).",
            "Pausiert die Frame-Updates von ~65 Minimap-Icons solange die Taktikkarte (M) geschlossen ist (Std. aktiv).",
            "Met en pause la mise à jour des ~65 icônes minicarte lorsque la carte tactique (M) est fermée (activé par défaut).",
            "Приостанавливает обновление ~65 иконок миникарты пока карта (M) закрыта; при открытии всё сразу обновляется.");
        A("tipPerfFarMarkerCull",
            "隐藏 80 米外友军步兵的头顶标记（PlayerIndicator Slate 控件），减少大战场每帧 UI 布局重绘（敌军与坦克乘员头顶标记已默认自动关闭）。默认关闭，极致提帧可选开。",
            "隱藏 80 公尺外友軍步兵的頭頂標記，減少大戰場每幀 UI 重繪（預設關閉，極致提幀可開啟）。",
            "Hides overhead Slate indicators on friendly infantry beyond 80m to cut UI paint cost in big battles (enemy & tank crew markers are already off). Off by default; enabled in Extreme.",
            "80m以遠の味方歩兵の頭上マーカーを非表示にしてUI描画負荷を軽減します（敵・戦車乗員は常時オフ）。既定オフ。",
            "80m 밖 아군 보병의 머리 위 마커를 숨겨 대규모 교전 시 UI 렌더링 부하를 줄입니다(기본 꺼짐, 극한 프리셋에서 켜짐).",
            "Blendet Kopf-Marker verbündeter Infanterie über 80 m aus, um UI-Last zu sparen (Std. aus; aktiv im Extrem-Preset).",
            "Masque les marqueurs au-dessus des alliés au-delà de 80 m pour réduire le coût UI (désactivé par défaut ; actif en Extrême).",
            "Скрывает маркеры над союзниками дальше 80 м для снижения нагрузки на UI (по умолч. выкл.; вкл. в Экстриме).");
        A("tipPerfScreenPct",
            "实时调节 UE4 渲染分辨率比例（r.ScreenPercentage，50%–100%，步进 5%，默认 100% 原生）。仅缩放 3D 场景渲染，文字与 HUD 保持原生清晰；显卡满载或高分辨率（2K/4K）时调至 80–85% 可立竿见影提帧。",
            "即時調節 UE4 渲染解析度比例（r.ScreenPercentage，50%–100%，預設 100% 原生）。僅縮放 3D 畫面，HUD 保持清晰。",
            "Live control of UE4 3D render scale (r.ScreenPercentage, 50%–100%, 5% steps, default 100% native). Keeps UI/HUD sharp while boosting GPU-bound FPS significantly at 75–85%.",
            "UE4の3D描画解像度倍率（r.ScreenPercentage、50〜100%、5%刻み、既定100%）をリアルタイム調整。UIは鮮明なままGPU負荷を削減します。",
            "UE4 3D 렌더 해상도 배율(r.ScreenPercentage, 50~100%, 5% 단위, 기본 100%)을 실시간 조절합니다. UI는 선명하게 유지됩니다.",
            "Steuert r.ScreenPercentage (50%–100%, 5%-Schritte, Std. 100% nativ) live. UI bleibt scharf, entlastet die GPU stark.",
            "Ajuste r.ScreenPercentage (50%–100%, pas de 5%, défaut 100% natif) en direct. Garde l'interface nette tout en boostant les FPS GPU.",
            "Масштаб 3D-рендера UE4 (r.ScreenPercentage, 50–100%, шаг 5%, по умолч. 100%). Интерфейс остаётся чётким.");
        A("tipUe4ssDebug",
            "直接读写 UE4SS-settings.ini（完整保留全部注释与其他设置）：\n• 关闭（默认性能模式，推荐日常游玩与录屏）：关闭外部控制台与同进程 OpenGL 调试窗（ConsoleEnabled / GuiConsoleEnabled / GuiConsoleVisible = 0）及零监听引擎全局 Hook，可显著提帧（+8–15% FPS）并避免与 NVIDIA Alt+Z 录制面板冲突；日志仍完整写入 UE4SS.log 与 HLLBotFix.log。\n• 开启（开发者调试模式）：会创建同进程 OpenGL 调试窗，与 NVIDIA Alt+Z 覆盖层/录制面板冲突导致无法呼出，仅排查问题时按需开启。\n修改后需重启游戏生效。",
            "直接讀寫 UE4SS-settings.ini（保留所有註解與其他設定）：\n• 關閉（預設效能模式，推薦日常遊玩與錄影）：關閉外部控制台與同進程 OpenGL 除錯視窗及冗餘引擎 Hook，大幅提幀（+8–15% FPS）並避免與 NVIDIA Alt+Z 錄影面板衝突；日誌仍完整寫入 UE4SS.log 與 HLLBotFix.log。\n• 開啟（開發者除錯模式）：會建立同進程 OpenGL 除錯視窗，與 NVIDIA Alt+Z 覆蓋層/錄影面板衝突導致無法呼出，僅除錯時開啟。\n修改後需重啟遊戲生效。",
            "Reads & writes UE4SS-settings.ini cleanly (preserving all comments & other settings):\n• Unchecked (Default Perf Mode — recommended for normal gameplay & NVIDIA recording): disables the in-process OpenGL debug window & unused engine-wide hooks (+8–15% FPS) and prevents conflicts with NVIDIA Alt+Z Overlay. Logs still write to UE4SS.log and HLLBotFix.log.\n• Checked (Developer Debug Mode): creates an in-process OpenGL window that conflicts with NVIDIA Alt+Z Overlay/recording; enable only when troubleshooting.\nRestart game after changing.",
            "UE4SS-settings.ini をコメント保持のまま切り替えます：\n• オフ（既定・通常プレイ＆NVIDIA録画推奨）：同プロセスOpenGLデバッグ窓と未使用グローバルHookを無効化して高FPS化（+8〜15%）し、NVIDIA Alt+Z オーバーレイとの競合を防止します。ログは引き続き UE4SS.log と HLLBotFix.log に出力されます。\n• オン（開発者デバッグ）：同プロセスOpenGL窓が生成され NVIDIA Alt+Z オーバーレイと競合するため、トラブル調査時のみ有効にしてください。\n変更後はゲーム再起動で反映されます。",
            "UE4SS-settings.ini의 주석을 보존하며 전환합니다:\n• 해제(기본 성능 모드 — 일반 플레이 및 NVIDIA 녹화 권장): 동일 프로세스 OpenGL 디버그 창과 미사용 엔진 Hook을 꺼서 프레임(+8~15%)을 높이고 NVIDIA Alt+Z 오버레이 충돌을 방지합니다. 로그는 계속 UE4SS.log 및 HLLBotFix.log에 기록됩니다.\n• 체크(개발자 디버그): 동일 프로세스 OpenGL 창이 생성되어 NVIDIA Alt+Z 오버레이/녹화와 충돌하므로 문제 해결 시에만 켜세요.\n변경 후 게임을 재시작해야 적용됩니다.",
            "Schaltet UE4SS-settings.ini kommentarschonend um:\n• Aus (Std.-Leistung — empfohlen für Spielen & NVIDIA-Aufnahme): deaktiviert das In-Process-OpenGL-Debugfenster & ungenutzte globale Hooks (+8–15% FPS) und verhindert Konflikte mit dem NVIDIA Alt+Z-Overlay. Logs werden weiterhin in UE4SS.log und HLLBotFix.log geschrieben.\n• An (Entwickler-Debug): erstellt ein In-Process-OpenGL-Fenster, das mit dem NVIDIA Alt+Z-Overlay kollidiert; nur zur Fehlersuche aktivieren.\nWirkt nach Spielneustart.",
            "Modifie UE4SS-settings.ini en préservant les commentaires :\n• Décoché (Perf par défaut — recommandé pour jouer et enregistrer) : désactive la fenêtre OpenGL intégrée et les hooks inutilisés (+8–15% FPS) et évite tout conflit avec l'overlay NVIDIA Alt+Z. Les journaux continuent d'être écrits dans UE4SS.log et HLLBotFix.log.\n• Coché (Débogage) : crée une fenêtre OpenGL dans le processus qui entre en conflit avec l'overlay NVIDIA Alt+Z ; à activer uniquement pour le dépannage.\nRedémarrez le jeu après modification.",
            "Редактирует UE4SS-settings.ini с сохранением комментариев:\n• Выкл. (произв. по умолч. — рекомендуется для игры и записи NVIDIA): отключает встроенное OpenGL-окно отладки и лишние хуки (+8–15% FPS), предотвращая конфликт с оверлеем NVIDIA Alt+Z. Логи по-прежнему пишутся в UE4SS.log и HLLBotFix.log.\n• Вкл. (отладка): создаёт встроенное OpenGL-окно в процессе игры, конфликтующее с оверлеем NVIDIA Alt+Z; включайте только для диагностики.\nТребуется перезапуск игры.");
        A("tipPerfFoliage",
            "实时控制植被密度（foliage.DensityScale）、LOD、阴影与场景植被组件：\n• 「隐藏无碰撞小灌木/麦穗」：只隐藏无物理碰撞的装饰灌木/农作物，保留所有树干与树篱，不会撞空气墙。\n• 「强制隐藏全部植被」：极限性能用，树干/树篱物理碰撞仍保留。",
            "即時控制植被密度（foliage.DensityScale）、LOD、陰影與場景植被元件：\n• 「隱藏無碰撞小灌木/麥穗」：只隱藏無碰撞裝飾植被，保留樹幹與樹籬，不撞空氣牆。\n• 「強制隱藏全部植被」：極限效能用，物理碰撞仍保留。",
            "Controls foliage density (foliage.DensityScale), LOD, shadows and scene foliage components:\n• 'Hide Non-Colliding Bushes/Crops': hides decorative bushes/crops with zero collision while keeping trees/hedges visible (no invisible walls).\n• 'Hide All Foliage': extreme FPS mode; tree/hedge physics collision still exists.",
            "植生密度(foliage.DensityScale)・LOD・影・コンポーネントを制御：\n• 「無衝突の茂み・麦を非表示」：木や生垣は残し装飾茂みのみ非表示。\n• 「全植生非表示」：極限モード（当たり判定は残存）。",
            "식생 밀도(foliage.DensityScale)/LOD/그림자/컴포넌트 제어:\n• '비충돌 덤불/작물 숨김': 충돌 없는 장식 식생만 숨겨 투명 벽이 생기지 않습니다.\n• '모든 식생 숨김': 극한 모드(나무 충돌은 유지됨).",
            "Steuert Laub-Dichte (foliage.DensityScale), LOD, Schatten & Komponenten. 'Deko-Büsche aus' versteckt nur kollisionsfreie Büsche.",
            "Contrôle densité (foliage.DensityScale), LOD, ombres et composants. 'Masquer buissons déco' ne cache que les buissons sans collision.",
            "Управляет плотностью (foliage.DensityScale), LOD, тенями и кустами. «Скрыть декор. кусты» безопасно (без невидимых стен).");
        A("tipPerfWorldShadow",
            "实时调节 UE4 全局动态阴影（含阴影分辨率 MaxResolution / MaxCSMResolution、接触阴影 ContactShadows、胶囊/逐物体/地形阴影、光源绘制距离），并自动启用 UE4 并行动画/阴影/渲染多线程 CVar，大幅减轻渲染线程与 GPU 压力。",
            "即時調節 UE4 全局動態陰影（含陰影解析度、接觸陰影、地形/逐物件陰影與光源視距），並啟用 UE4 多執行緒渲染與並行粒子/動畫 CVar。",
            "Live control of UE4 dynamic shadows (MaxResolution/MaxCSMResolution, contact/capsule/per-object/landscape shadows, light draw distance) and enables UE4 parallel anim/shadow/basepass multithreading CVars.",
            "UE4全体の動的影（解像度・コンタクト/地形/オブジェクト影・光源距離）を調整し、UE4の並列アニメ/影/描画マルチスレッドCVarを有効化します。",
            "UE4 전역 동적 그림자(해상도/접촉/지형/오브젝트 그림자, 광원 거리)를 조절하고 UE4 병렬 애니메이션/그림자 멀티스레드 CVar를 활성화합니다.",
            "Steuert globale UE4-Schatten (Auflösung, Kontakt-/Landschafts-/Objektschatten, Lichtdistanz) und aktiviert UE4-Multithreading-CVars.",
            "Contrôle ombres dynamiques UE4 (résolution, ombres de contact/terrain/objet) et active les CVars multithread UE4.",
            "Управляет тенями UE4 (разрешение, контактные/ландшафтные тени, дальность света) и включает многопоточные CVar UE4.");
        A("tipPerfPostFx",
            "实时精简体积雾网格（r.VolumetricFog.GridPixelSize / GridSizeZ）、半透明光照体积、抗锯齿/折射/SSS/自动曝光、景深、动态模糊、SSR、SSAO、距离场光影及可选关闭远景雾。",
            "即時精簡體積霧網格、半透明光照體積、抗鋸齒/折射/SSS、景深、動態模糊、SSR、SSAO、距離場光影及可選關閉遠景霧。",
            "Trims volumetric fog grid (GridPixelSize/GridSizeZ), translucency lighting volume, AA/refraction/SSS/eye adaptation, DOF, blur, SSR, SSAO, distance-field lighting, and optionally fog.",
            "ボリューメトリック霧グリッド・半透明ライト・AA/屈折/SSS・被写界深度・ブラー・SSR・SSAO・霧などを軽量化します。",
            "볼류메트릭 안개 그리드, 반투명 조명, AA/굴절/SSS, 피사계 심도, 블러, SSR, SSAO, 안개 등 후처리를 간소화합니다.",
            "Optimiert Volumetric-Fog-Raster, Translucency-Volumen, AA/Refraktion/SSS, Blur, SSR, SSAO, Distanzfeld und optional Nebel.",
            "Allège grille de brouillard volumétrique, volume translucide, AA/réfraction/SSS, flou, SSR, SSAO et optionnellement le brouillard.",
            "Упрощает сетку объёмного тумана, полупрозрачный свет, AA/рефракцию/SSS, размытие, SSR, SSAO и туман.");
        A("tipPerfSceneParticles",
            "调节地形 LOD（r.LandscapeLODBias / LODDistributionScale）、骨骼模型 LOD、材质品质、各向异性过滤、r.DetailMode（装饰杂物）、视距，以及 Niagara CPU/GPU 粒子上限（fx.MaxNiagara*）与爆炸粒子倍率。",
            "調節地形 LOD、骨骼模型 LOD、材質品質、各向異性過濾、r.DetailMode、視距與 Niagara 粒子上限及交火粒子倍率。",
            "Tunes landscape & skeletal LOD bias, material quality, anisotropy, r.DetailMode, static view distance, and Niagara CPU/GPU particle limits (fx.MaxNiagara*) + FX spawn rate.",
            "地形LOD・骨格LOD・マテリアル品質・異方性フィルタ・装飾小物・描画距離・Niagara粒子上限を調整します。",
            "지형/스켈레탈 LOD, 머티리얼 품질, 이방성 필터, 장식 소품, 시야 및 Niagara 파티클 상한을 조절합니다.",
            "Regelt Terrain-/Skelett-LOD, Materialqualität, Anisotropie, Deko-Details, Sichtweite und Niagara-Partikellimits.",
            "Ajuste LOD terrain/squelette, qualité matériaux, anisotropie, détails, distance et limites de particules Niagara.",
            "Настраивает LOD ландшафта/скелетов, качество материалов, анизотропию, детали, дальность и лимиты Niagara.");
        A("perfBotNote",
            "提示：选「原版 60Hz」可见 Bot 依然丝滑，同时屏外/远距 Bot 仍会节流移动与 AI 省 CPU！",
            "提示：選「原版 60Hz」可見 Bot 依然絲滑，同時屏外/遠距 Bot 仍會節流移動與 AI 省 CPU！",
            "Tip: 'Vanilla 60Hz' keeps visible bots silky while off-screen/distant bots still save CPU via movement & AI throttling!",
            "ヒント：「標準 60Hz」でも画面外/遠距離Botの移動とAIは適切に節約され高FPSを両立できます。",
            "팁: '원판 60Hz'를 선택해도 화면 밖/원거리 봇의 이동과 AI 연산은 절약되어 높은 프레임을 유지합니다!",
            "Tipp: Auch bei 'Standard 60 Hz' drosseln Off-Screen-/ferne Bots jetzt Bewegung & KI für hohe FPS!",
            "Astuce : même en 'Vanilla 60 Hz', les bots hors-écran/lointains économisent désormais mouvement & IA !",
            "Совет: при «Стандарт 60 Гц» видимые боты плавные, а вне экрана/вдалеке движение и ИИ экономят CPU!");
        A("perfWorldNote",
            "安全说明：渲染调节均在内存中热生效，不改 GameUserSettings.ini，切回 0 档即 100% 还原；「隐藏全部植被」保留碰撞。",
            "安全說明：渲染調節均在記憶體中熱生效，不改 GameUserSettings.ini，切回 0 檔即 100% 還原；「隱藏全部植被」保留碰撞。",
            "Safe & Reversible: Applies in RAM only (no GameUserSettings.ini edits). Preset 0 restores vanilla; 'Hide All Foliage' keeps collision.",
            "安全設計：メモリ上でのみ即時適用（GameUserSettings.ini 未変更）。0番で完全復元、全植生非表示も衝突残存。",
            "안전 복원: RAM에서만 적용(GameUserSettings.ini 미수정). 0번으로 원복, 모든 식생 숨김 시 충돌 유지.",
            "Sicher: Wirkt nur im RAM (ohne GameUserSettings.ini). Preset 0 stellt alles wieder her; Kollision bleibt.",
            "Sûr : en RAM uniquement (sans éditer GameUserSettings.ini). Préréglage 0 restaure tout ; collisions gardées.",
            "Безопасно: только в ОЗУ (без GameUserSettings.ini). Пресет 0 возвращает стандарт; коллизия остаётся.");
        A("hdrUniformAxis", "轴心国（德军 / 非洲军团）", "軸心國（德軍 / 非洲軍團）", "Axis (Germany / DAK)", "枢軸軍（ドイツ / アフリカ）", "추축국 (독일 / 아프리카)", "Achse (Deutschland / DAK)", "Axe (Allemagne / DAK)", "Ось (Германия / ДАК)");
        A("hdrUniformAllies", "同盟国（美军 / 苏军 / 英军）", "同盟國（美軍 / 蘇軍 / 英軍）", "Allies (US / USSR / UK)", "連合軍（米 / ソ / 英）", "연합국 (미 / 소 / 영)", "Alliierte (US / UdSSR / UK)", "Alliés (US / URSS / UK)", "Союзники (США / СССР / ВБ)");
        A("lblUniformMode", "着装模式", "著裝模式", "Uniform Mode", "服装モード", "복장 모드", "Uniform-Modus", "Mode tenue", "Режим формы");
        A("lblBotHeadMode", "面部外观", "面部外觀", "Head / Face", "顔バリエーション", "얼굴", "Gesicht", "Visage", "Лица");
        A("btnResetUniform", "恢复默认标准", "恢復預設標準", "Reset Defaults", "標準に戻す", "기본값 복원", "Standard", "Réinitialiser", "Сбросить");
        A("uniformLiveHint",
            "默认各阵营统一标准军服与钢盔；保存后局内存活 AI 约 1 秒内实时换装，坦克乘员保持车组制服。",
            "預設各陣營統一標準軍服與鋼盔；儲存後局內存活 AI 約 1 秒內即時換裝，坦克乘員保持車組制服。",
            "Defaults to unified standard uniform & helmet per faction; living AI re-dress live (~1s). Tank crews keep authentic tanker gear.",
            "既定は陣営ごとの統一標準軍服とヘルメット。保存後約1秒で生存AIに即反映されます（戦車兵は専用服を維持）。",
            "기본값은 진영별 통일 표준 군복/철모입니다. 저장 시 약 1초 내 생존 AI에 즉시 적용됩니다 (전차병은 전용복 유지).",
            "Standardmäßig einheitliche Uniform & Helm je Fraktion; lebende KI wechselt live (~1 s). Panzercrews behalten ihre Kleidung.",
            "Par défaut : uniforme et casque standard unifiés par camp ; appliqué en direct (~1 s). Les équipages gardent leur tenue.",
            "По умолчанию — единая стандартная форма и каска; применяется сразу (~1 с). Танкисты сохраняют свою форму.");
        A("uniformAxisNote",
            "说明：\n• 德军北非地图（阿拉曼）自动使用非洲军团沙漠军服，仅可在下方单独搭配非洲军团头盔。\n• 坦克乘员（车长/驾驶员）固定穿着各阵营车组制服与防撞头盔。\n• 切换到「小队随机混搭」时，下方单品搭配项会被忽略。",
            "說明：\n• 德軍北非地圖（阿拉曼）自動使用非洲軍團沙漠軍服，僅可在下方單獨搭配非洲軍團頭盔。\n• 坦克乘員（車長/駕駛員）固定穿著各陣營車組制服與防撞頭盔。\n• 切換到「小隊隨機混搭」時，下方單品搭配項會被忽略。",
            "Notes:\n• On El Alamein, German forces wear DAK desert uniforms automatically; customize DAK headgear below.\n• Tank crews (driver/gunner) always keep authentic tanker uniforms & helmets.\n• Per-faction picks are ignored when using Legacy Random mode.",
            "説明：\n• 北アフリカ（エル・アラメイン）ではドイツ軍は自動でDAK砂漠服を着用します（帽子のみ選択可）。\n• 戦車乗員は各陣営専用の戦車服・ヘルメットを維持します。\n• 「ランダム混在」選択時は個別設定は無効になります。",
            "안내:\n• 북아프리카(엘 알라메인)에서는 독일군이 자동으로 DAK 사막복을 착용하며 헬멧만 선택합니다.\n• 전차 승무원은 진영별 전용 전차복을 유지합니다.\n• '무작위 혼용' 선택 시 개별 지정은 무시됩니다.",
            "Hinweise:\n• Auf El Alamein trägt die Wehrmacht automatisch DAK-Wüstenuniformen (Kopfbedeckung unten wählbar).\n• Panzerbesatzungen behalten immer ihre Panzer-Uniform.\n• Im Zufallsmodus werden Einzelauswahlen ignoriert.",
            "Notes :\n• Sur El Alamein, les Allemands portent la tenue désert DAK (casque personnalisable ci-dessous).\n• Les équipages de chars gardent leur tenue authentique.\n• Les choix individuels sont ignorés en mode aléatoire.",
            "Примечания:\n• На Эль-Аламейне немцы автоматически носят форму ДАК (ниже выбирается головной убор).\n• Экипажи танков всегда сохраняют танковую форму.\n• В случайном режиме ручной выбор игнорируется.");
        A("tipUniformCard",
            "统一设置各阵营 AI 军服、钢盔与面部外观。点击底部「保存设置」后局内实时换装生效。",
            "統一設定各陣營 AI 軍服、鋼盔與面部外觀。點擊底部「儲存設定」後局內即時換裝生效。",
            "Configure unified AI uniforms, helmets, and faces per faction. Click 'Save Settings' to re-dress living bots live.",
            "陣営ごとのAI軍服・ヘルメット・顔を設定。「設定を保存」で試合中も即時に着替えます。",
            "진영별 AI 군복, 철모, 얼굴을 통일 설정합니다. '설정 저장' 클릭 시 실시간 적용됩니다.",
            "Einheitliche KI-Uniformen, Helme und Gesichter je Fraktion. Speichern wendet Änderungen sofort an.",
            "Configurez uniformes, casques et visages IA par camp. Enregistrez pour appliquer en direct.",
            "Единая форма, каски и лица ИИ. Нажмите «Сохранить» для применения прямо в бою.");
        A("tipUniformPick",
            "选择该阵营所有步兵 AI 统一穿着的军服套装系列（各兵种自动匹配同系列对应模型）。",
            "選擇該陣營所有步兵 AI 統一穿著的軍服套裝系列（各兵種自動匹配同系列對應模型）。",
            "Select the uniform family worn by all infantry bots of this faction (role-matched automatically).",
            "この陣営の全歩兵Botが統一着用する軍服シリーズを選択します。",
            "이 진영의 모든 보병 봇이 통일 착용할 군복 시리즈를 선택합니다.",
            "Wählt die Uniformserie für alle Infanterie-Bots dieser Fraktion.",
            "Sélectionne la série d'uniformes portée par tous les bots d'infanterie de ce camp.",
            "Выберите серию формы для всей пехоты ИИ этой стороны.");
        A("tipHelmetPick",
            "选择该阵营所有步兵 AI 统一佩戴的钢盔/军帽。",
            "選擇該陣營所有步兵 AI 統一佩戴的鋼盔/軍帽。",
            "Select the helmet or cap worn by all infantry bots of this faction.",
            "この陣営の全歩兵Botが統一着用するヘルメット・帽子を選択します。",
            "이 진영의 모든 보병 봇이 통일 착용할 철모/군모를 선택합니다.",
            "Wählt den Helm oder die Mütze für alle Infanterie-Bots dieser Fraktion.",
            "Sélectionne le casque ou la casquette portée par tous les bots d'infanterie.",
            "Выберите каску или головной убор для всей пехоты ИИ.");
        A("lblGerUniform", "德军军服", "德軍軍服", "Germany Uniform", "ドイツ軍服", "독일 군복", "Deutschland Uniform", "Uniforme Allemagne", "Форма Германии");
        A("lblGerHelmet", "德军钢盔 / 军帽", "德軍鋼盔 / 軍帽", "Germany Helmet", "ドイツ軍ヘルメット", "독일 철모 / 군모", "Deutschland Helm", "Casque Allemagne", "Каска Германии");
        A("lblDakHelmet", "德军非洲军团头盔", "德軍非洲軍團頭盔", "DAK Desert Helmet", "DAK砂漠ヘルメット", "DAK 사막 철모", "DAK Wüstenhelm", "Casque DAK Désert", "Каска ДАК");
        A("lblUsUniform", "美军军服", "美軍軍服", "US Uniform", "アメリカ軍服", "미군 군복", "US-Uniform", "Uniforme US", "Форма США");
        A("lblUsHelmet", "美军钢盔 / 军帽", "美軍鋼盔 / 軍帽", "US Helmet", "アメリカ軍ヘルメット", "미군 철모 / 군모", "US-Helm", "Casque US", "Каска США");
        A("lblRusUniform", "苏军军服", "蘇軍軍服", "Soviet Uniform", "ソ連軍服", "소련 군복", "Sowjet-Uniform", "Uniforme URSS", "Форма СССР");
        A("lblRusHelmet", "苏军钢盔 / 军帽", "蘇軍鋼盔 / 軍帽", "Soviet Helmet", "ソ連軍ヘルメット", "소련 철모 / 군모", "Sowjet-Helm", "Casque URSS", "Каска СССР");
        A("lblGbHelmet", "英军钢盔", "英軍鋼盔", "UK Helmet", "イギリス軍ヘルメット", "영국 철모", "UK-Helm", "Casque UK", "Каска UK");
        A("lblGbDesertHelmet", "英军北非钢盔", "英軍北非鋼盔", "UK 8th Army Helmet", "英第8軍ヘルメット", "영 제8군 철모", "UK 8. Armee Helm", "Casque UK 8e Armée", "Каска 8-й армии");
        A("uniformModeItems",
            "统一着装（推荐，按下方搭配）|小队随机混搭（旧版）",
            "統一著裝（推薦，按下方搭配）|小隊隨機混搭（舊版）",
            "Unified (Recommended, picks below)|Legacy Squad Random",
            "統一服装（推奨・下で設定）|分隊ランダム混在（旧版）",
            "통일 복장 (권장, 아래 선택)|분대 무작위 혼용 (구버전)",
            "Einheitlich (Empfohlen)|Zufällige Trupp-Mix (Alt)",
            "Unifié (Recommandé)|Aléatoire par escouade (Ancien)",
            "Единая форма (реком.)|Случайная (старая)");
        A("headModeItems",
            "自然多样面孔（推荐）|固定面孔 #1|固定面孔 #2|固定面孔 #3|固定面孔 #4|固定面孔 #5|固定面孔 #6",
            "自然多樣面孔（推薦）|固定面孔 #1|固定面孔 #2|固定面孔 #3|固定面孔 #4|固定面孔 #5|固定面孔 #6",
            "Varied Natural Faces|Fixed Face #1|Fixed Face #2|Fixed Face #3|Fixed Face #4|Fixed Face #5|Fixed Face #6",
            "自然な複数の顔（推奨）|固定顔 #1|固定顔 #2|固定顔 #3|固定顔 #4|固定顔 #5|固定顔 #6",
            "다양한 얼굴 (권장)|고정 얼굴 #1|고정 얼굴 #2|고정 얼굴 #3|고정 얼굴 #4|고정 얼굴 #5|고정 얼굴 #6",
            "Variierte Gesichter|Festes Gesicht #1|Festes Gesicht #2|Festes Gesicht #3|Festes Gesicht #4|Festes Gesicht #5|Festes Gesicht #6",
            "Visages variés|Visage fixe #1|Visage fixe #2|Visage fixe #3|Visage fixe #4|Visage fixe #5|Visage fixe #6",
            "Разные лица (реком.)|Фикс. лицо #1|Фикс. лицо #2|Фикс. лицо #3|Фикс. лицо #4|Фикс. лицо #5|Фикс. лицо #6");
        A("gerUniformItems",
            "国防军夏季（默认）|国防军冬季|夏季罩衫|冬季罩衫|空降猎兵|纯白雪地罩衫|冬季棉袄",
            "國防軍夏季（預設）|國防軍冬季|夏季罩衫|冬季罩衫|空降獵兵|純白雪地罩衫|冬季棉襖",
            "Heer Summer (Default)|Heer Winter|Summer Smock|Winter Smock|Fallschirmjäger|Snow Smock|Winter Padded",
            "国防軍夏服（既定）|国防軍冬服|夏期スモック|冬期スモック|降下猟兵|雪上スモック|冬期防寒着",
            "국방군 하복 (기본)|국방군 동복|하계 스목|동계 스목|강하엽병|설상 스목|동계 방한복",
            "Heer Sommer (Std.)|Heer Winter|Sommer-Schlupfjacke|Winter-Schlupfjacke|Fallschirmjäger|Schneetarn|Winter-Wattiert",
            "Heer Été (Défaut)|Heer Hiver|Blouse Été|Blouse Hiver|Parachutiste|Blouse Neige|Manteau Hiver",
            "Вермахт лето (станд.)|Вермахт зима|Летний анорак|Зимний анорак|Парашютист|Снежный маскхалат|Зимняя куртка");
        A("gerHelmetItems",
            "标准钢盔（默认）|突击钢盔|罩布钢盔 A|罩布钢盔 B|罩布钢盔 C|罩布钢盔 D|空降盔|软帽（前线）|军官帽",
            "標準鋼盔（預設）|突擊鋼盔|罩布鋼盔 A|罩布鋼盔 B|罩布鋼盔 C|罩布鋼盔 D|空降盔|軟帽（前線）|軍官帽",
            "Standard Stahlhelm (Default)|Assault Helmet|Covered Helmet A|Covered Helmet B|Covered Helmet C|Covered Helmet D|Fallschirm Helmet|Field Cap|Soft Cap",
            "標準鉄兜（既定）|突撃鉄兜|カバー鉄兜 A|カバー鉄兜 B|カバー鉄兜 C|カバー鉄兜 D|降下鉄兜|略帽|野戦帽",
            "표준 철모 (기본)|돌격 철모|위장 철모 A|위장 철모 B|위장 철모 C|위장 철모 D|공수 철모|야전모|장교모",
            "Standard-Stahlhelm (Std.)|Sturmhelm|Bezugshelm A|Bezugshelm B|Bezugshelm C|Bezugshelm D|Fallschirmhelm|Feldmütze|Offiziersmütze",
            "Casque standard (Défaut)|Casque Assaut|Casque couvert A|Casque couvert B|Casque couvert C|Casque couvert D|Casque Para|Calot|Casquette",
            "Стандарт. каска (станд.)|Штурм. каска|В чехле A|В чехле B|В чехле C|В чехле D|Каска парашютиста|Пилотка|Фуражка");
        A("dakHelmetItems",
            "DAK 钢盔（默认）|DAK 风镜软帽|DAK 标准软帽|21 装甲师船帽",
            "DAK 鋼盔（預設）|DAK 風鏡軟帽|DAK 標準軟帽|21 裝甲師船帽",
            "DAK Helmet (Default)|DAK Cap Goggles|DAK Cap|21st Panzer Sidecap",
            "DAK鉄兜（既定）|DAKゴーグル帽|DAK略帽|第21装甲師団帽",
            "DAK 철모 (기본)|DAK 고글 모자|DAK 모자|21기갑사단 모자",
            "DAK Helm (Std.)|DAK Mütze Brille|DAK Feldmütze|21. Panzer Schiffchen",
            "Casque DAK (Défaut)|Casquette lunettes|Casquette DAK|Calot 21e Pz",
            "Каска ДАК (станд.)|Кепи с очками|Кепи ДАК|Пилотка 21-й тд");
        A("usUniformItems",
            "M1941 标准（默认）|冬季大衣|突击背心|空降兵|M43 雪地|雪地大衣",
            "M1941 標準（預設）|冬季大衣|突擊背心|空降兵|M43 雪地|雪地大衣",
            "M1941 Standard (Default)|Winter Coat|Assault Vest|Airborne|M43 Snow|Snow Coat",
            "M1941標準（既定）|冬コート|突撃ベスト|空挺部隊|M43雪上|雪コート",
            "M1941 표준 (기본)|동계 코트|돌격 조끼|공수부대|M43 설상|설상 코트",
            "M1941 Standard (Std.)|Wintermantel|Sturmweste|Luftlande|M43 Schnee|Schneemantel",
            "M1941 Standard (Défaut)|Manteau hiver|Gilet assaut|Aéroporté|M43 Neige|Manteau neige",
            "M1941 станд. (по умолч.)|Зимняя шинель|Штурм. жилет|Десантник|M43 снег|Снежная куртка");
        A("usHelmetItems",
            "M1 标准盔（默认）|空降网盔|空降迷彩盔|网盔+绷带|标准雪地盔|雪地盔 A|软帽",
            "M1 標準盔（預設）|空降網盔|空降迷彩盔|網盔+繃帶|標準雪地盔|雪地盔 A|軟帽",
            "M1 Standard (Default)|Para Netting|Para Camo|Para Net+Bandage|Snow Helmet|Winter Helmet A|Field Cap",
            "M1標準兜（既定）|空挺ネット|空挺迷彩|ネット+包帯|雪上兜|冬期兜 A|略帽",
            "M1 표준 (기본)|공수 그물|공수 위장|그물+붕대|설상 철모|동계 철모 A|야전모",
            "M1 Standard (Std.)|Para Netz|Para Tarn|Netz+Verband|Schneehelm|Winterhelm A|Feldmütze",
            "M1 Standard (Défaut)|Para Filet|Para Camo|Filet+Bandage|Casque Neige|Casque Hiver A|Calot",
            "M1 станд. (по умолч.)|Сетка ВДВ|Камуфляж ВДВ|Сетка+бинт|Снежная каска|Зимняя каска A|Пилотка");
        A("rusUniformItems",
            "M40 标准（默认）|M40 冬季|M43 冬季|M40 棉袄|M43 棉袄|M40 雨衣披风|M43 雨衣披风|迷彩服 1|迷彩服 2|雪地迷彩",
            "M40 標準（預設）|M40 冬季|M43 冬季|M40 棉襖|M43 棉襖|M40 雨衣披風|M43 雨衣披風|迷彩服 1|迷彩服 2|雪地迷彩",
            "M40 Standard (Default)|M40 Winter|M43 Winter|Vatnik M40|Vatnik M43|M40 Cape|M43 Cape|Camo 1|Camo 2|Snow Camo",
            "M40標準（既定）|M40冬服|M43冬服|M40綿入|M43綿入|M40マント|M43マント|迷彩 1|迷彩 2|雪上迷彩",
            "M40 표준 (기본)|M40 동복|M43 동복|M40 바트니크|M43 바트니크|M40 망토|M43 망토|위장 1|위장 2|설상 위장",
            "M40 Standard (Std.)|M40 Winter|M43 Winter|Watnik M40|Watnik M43|M40 Umhang|M43 Umhang|Tarn 1|Tarn 2|Schneetarn",
            "M40 Standard (Défaut)|M40 Hiver|M43 Hiver|Matelassé M40|Matelassé M43|Cape M40|Cape M43|Camo 1|Camo 2|Camo Neige",
            "M40 станд. (по умолч.)|M40 зима|M43 зима|Ватник M40|Ватник M43|Плащ M40|Плащ M43|Камуфляж 1|Камуфляж 2|Зим. камуфляж");
        A("rusHelmetItems",
            "标准钢盔（默认）|罩网/旧化盔|雪地钢盔|毛帽 A|毛帽 B|船形帽|军帽",
            "標準鋼盔（預設）|罩網/舊化盔|雪地鋼盔|毛帽 A|毛帽 B|船形帽|軍帽",
            "SSh-40 Standard (Default)|SSh-40 Variant|Snow Helmet|Ushanka A|Ushanka B|Pilotka|Field Cap",
            "SSh-40標準（既定）|SSh-40派生|雪上兜|ウシャンカ A|ウシャンカ B|ピロトカ|略帽",
            "SSh-40 표준 (기본)|SSh-40 변형|설상 철모|우샨카 A|우샨카 B|필롯카|야전모",
            "SSh-40 Standard (Std.)|SSh-40 Variante|Schneehelm|Uschanka A|Uschanka B|Pilotka|Feldmütze",
            "SSh-40 Standard (Défaut)|SSh-40 Variante|Casque Neige|Ouchanka A|Ouchanka B|Pilotka|Casquette",
            "СШ-40 станд. (по умолч.)|СШ-40 вариант|Зим. каска|Ушанка A|Ушанка B|Пилотка|Фуражка");
        A("gbHelmetItems",
            "网罩盔（默认）|布罩盔|贝雷/大檐帽",
            "網罩盔（預設）|布罩盔|貝雷/大簷帽",
            "Netted Helmet (Default)|Cover Helmet|Peaked Cap",
            "ネット兜（既定）|カバー兜|制帽",
            "그물 철모 (기본)|위장 철모|정모",
            "Netzhelm (Std.)|Bezugshelm|Schirmmütze",
            "Casque filet (Défaut)|Casque couvert|Casquette",
            "С сеткой (станд.)|В чехле|Фуражка");
        A("gbDesertHelmetItems",
            "沙漠盔（默认）|沙漠罩布盔|网罩盔",
            "沙漠盔（預設）|沙漠罩布盔|網罩盔",
            "Desert Helmet (Default)|Desert Cover|Netted Helmet",
            "砂漠兜（既定）|砂漠カバー兜|ネット兜",
            "사막 철모 (기본)|사막 위장 철모|그물 철모",
            "Wüstenhelm (Std.)|Wüstenbezug|Netzhelm",
            "Casque désert (Défaut)|Couvre-casque|Casque filet",
            "Пустынная (станд.)|В чехле|С сеткой");
        A("timerHint",
            "提示：已恢复原版战局倒计时、加时与时间归零判胜负。\n• 设为 0 使用原版（冲突 90 分 / 攻防每点 30 分 / 遭遇战 30 分）。\n• 局内按 F8 修改后自动保存，并立即将当前剩余时间设为该值（改回 0 恢复原版倒计时）；攻防模式攻占新据点时自动按设定值重置。",
            "提示：已恢復原版戰局倒數、加時與時間歸零判勝負。\n• 設為 0 使用原版（衝突 90 分 / 攻防每點 30 分 / 遭遇戰 30 分）。\n• 局內按 F8 修改後自動儲存，並立即將目前剩餘時間設為該值（改回 0 恢復原版倒數）；攻防模式攻佔新據點時自動按設定值重設。",
            "Tip: Vanilla countdown, Overtime & timeout win/loss are active.\n• 0 = vanilla (Warfare 90m / Offensive 30m/sector / Skirmish 30m).\n• In-match F8 edits auto-save and immediately set current remaining time (0 restores vanilla countdown); Offensive resets each captured sector.",
            "ヒント：バニラ本来の倒計時・延長戦・時間切れ勝敗判定が有効です。\n• 0＝標準（衝突90分 / 攻防各拠点30分 / 遭遇戦30分）。\n• 試合中のF8変更は自動保存され現在の残り時間に即時反映（0で標準復元）；攻防は拠点占領ごとに設定値へ再設定されます。",
            "팁: 원판 카운트다운·연장전·시간 종료 승패 판정이 활성화되었습니다.\n• 0 = 원판 기본(워페어 90분 / 오펜시브 거점당 30분 / 스커미시 30분).\n• 게임 중 F8 변경 시 자동 저장되어 남은 시간이 즉시 적용되며(0은 원판 복원), 오펜시브는 거점 점령 시마다 재설정됩니다.",
            "Hinweis: Original-Countdown, Overtime & Siegwertung sind aktiv.\n• 0 = Standard (Kriegsführung 90m / Offensiv 30m/Sektor / Scharmützel 30m).\n• F8-Änderungen im Spiel speichern automatisch und setzen die Restzeit sofort (0 stellt Standard wieder her); Offensiv resettet je Sektor.",
            "Astuce : Chrono, prolongation et victoire/défaite vanilla actifs.\n• 0 = vanilla (Guerre 90m / Offensive 30m/secteur / Escarmouche 30m).\n• Les réglages F8 en jeu s'enregistrent et fixent aussitôt le temps restant (0 rétablit le chrono vanilla) ; l'Offensive réinitialise par secteur.",
            "Совет: Активны стандартный отсчёт, овертайм и победа по времени.\n• 0 = стандарт (Война 90м / Наступление 30м/точка / Схватка 30м).\n• Правки по F8 в бою автосохраняются и сразу задают остаток времени (0 возвращает стандарт); в Наступлении таймер сбрасывается за сектор.");

        // Tab 1 — Armor & Commander Labels
        A("lblTanksEnabled", "启用 AI 坦克", "啟用 AI 坦克", "Enable AI Tanks", "AI戦車を有効化", "AI 전차 활성화", "KI-Panzer aktivieren", "Activer les chars IA", "Включить танки ИИ");
        A("lblSpgEnabled", "启用 AI 自行火炮（每方最多 1 辆）", "啟用 AI 自行火砲（每方最多 1 輛）", "Enable AI SPG (Max 1 per Side)",
            "AI自走砲を有効化（各陣営最大1両）", "AI 자주포 활성화 (진영당 최대 1대)", "KI-Selbstfahrlafette aktivieren (max. 1)",
            "Activer canon automoteur IA (max 1)", "Включить САУ ИИ (макс. 1 на сторону)");
        A("lblArmor", "每方自动坦克数", "每方自動坦克數", "Auto Tanks per Side", "各陣営の自動戦車数", "진영당 자동 전차 수", "Auto-Panzer pro Team", "Chars auto par camp", "Авто-танков на сторону");
        A("lblTankRange", "穿甲弹交战距离 (米)", "穿甲彈交戰距離 (米)", "Tank AP Range (m)", "戦車AP交戦距離 (m)", "전차 AP 교전 거리 (m)", "Panzer-AP-Reichweite (m)", "Portée AP des chars (m)", "Дистанция ББ танков (м)");
        A("lblTankSpawnDist", "坦克刷新距离 (米)", "坦克刷新距離 (米)", "Tank Spawn Distance (m)", "戦車スポーン距離 (m)", "전차 스폰 거리 (m)", "Panzer-Spawn-Distanz (m)", "Dist. apparition chars (m)", "Дистанция спавна танков (м)");
        A("lblArmorBalance", "装甲平衡导演", "裝甲平衡導演", "Armor Balance Director", "装甲バランス監督", "기갑 밸런스 디렉터", "Panzer-Balance-Direktor", "Directeur d'équilibre", "Баланс бронетехники");
        A("lblBalanceScore", "平衡触发分值", "平衡觸發分值", "Balance Trigger Score", "バランス発動スコア", "밸런스 발동 점수", "Balance-Auslösewert", "Seuil d'équilibre", "Порог баланса");
        A("lblFastSeat", "载具秒切站位", "載具秒切站位", "Instant Seat Switch", "座席即時切替", "좌석 즉시 전환", "Sofortiger Sitzwechsel", "Changement de siège", "Мгновенная смена места");
        A("lblTankIgnoreArmor", "坦克互不交战（全打HE步兵）", "坦克互不交戰（全打HE步兵）", "Ignore Enemy Tanks (HE Infantry Only)", "戦車同士は交戦しない（HE歩兵専念）", "전차 간 교전 금지 (HE 보병 전용)", "Feindpanzer ignorieren (nur HE-Inf.)", "Ignorer chars ennemis (HE infanterie)", "Танки не бьют танки (только ОФ по пех.)");
        A("lblTankTier", "AI 坦克级别", "AI 坦克級別", "AI Tank Tier", "AI戦車クラス", "AI 전차 등급", "KI-Panzerstufe", "Rang chars IA", "Класс танков");
        A("lblTankRespawnSec", "坦克被毁刷新冷却 (秒)", "坦克被毀刷新冷卻 (秒)", "Tank Respawn Cooldown (s)", "戦車撃破後リスポーン (秒)", "전차 파괴 후 리스폰 쿨 (초)", "Panzer-Respawn-CD (Sek.)", "Réapparition char détruit (s)", "КД спавна танка после гибели (с)");
        A("lblMaxTanksPerTeam", "单方最大坦克数", "單方最大坦克數", "Max Tanks per Side", "陣営ごとの最大戦車数", "진영당 최대 전차 수", "Max. Panzer pro Team", "Max chars par camp", "Макс. танков на сторону");
        A("lblMaxTanksGlobal", "全局最大坦克数", "全局最大坦克數", "Global Max Tanks", "マップ全体の最大戦車数", "전체 최대 전차 수", "Max. Panzer gesamt", "Max chars global", "Макс. танков на карте");
        A("lblAICommander", "启用 AI 指挥官导演", "啟用 AI 指揮官導演", "Enable AI Commander", "AI指揮官を有効化", "AI 지휘관 활성화", "KI-Kommandant aktivieren", "Activer Commandant IA", "Включить ИИ-командира");
        A("lblAllowBomb", "允许地毯式轰炸", "允許地毯式轟炸", "Allow Bombing Run", "絨毯爆撃を許可", "융단 폭격 허용", "Bombardement erlauben", "Autoriser bombardement", "Разрешить ковровую бомбёжку");
        A("lblAllowPrecision", "允许精确轰炸", "允許精確轟炸", "Allow Precision Strike", "精密爆撃を許可", "정밀 타격 허용", "Präzisionsschlag erlauben", "Autoriser frappe de précision", "Разрешить точечный удар");
        A("lblAllowStrafe", "允许扫射机", "允許掃射機", "Allow Strafing Run", "機銃掃射を許可", "기총 소사 허용", "Tiefflieger erlauben", "Autoriser mitraillage", "Разрешить штурмовку");
        A("lblAllowArty", "允许火箭炮 / 炮击", "允許火箭炮 / 砲擊", "Allow Artillery / Katyusha", "砲撃・カチューシャ許可", "포격 / 카튜샤 허용", "Artillerie / Katjuscha", "Autoriser artillerie", "Разрешить артобстрел");
        A("lblBombCd", "地毯轰炸冷却 (秒, 0=原版)", "地毯轟炸冷卻 (秒, 0=原版)", "Bombing Run CD (s, 0=vanilla)", "絨毯爆撃CD (秒, 0=標準)", "융단폭격 쿨 (초, 0=기본)", "Bombardement-CD (s, 0=Std.)", "CD Bombard. (s, 0=défaut)", "КД ковр. бомб (с, 0=станд.)");
        A("lblPrecisionCd", "精确轰炸冷却 (秒, 0=原版)", "精確轟炸冷卻 (秒, 0=原版)", "Precision CD (s, 0=vanilla)", "精密爆撃CD (秒, 0=標準)", "정밀타격 쿨 (초, 0=기본)", "Präzisions-CD (s, 0=Std.)", "CD Précision (s, 0=défaut)", "КД точеч. удара (с, 0=станд.)");
        A("lblStrafeCd", "扫射冷却 (秒, 0=原版)", "掃射冷卻 (秒, 0=原版)", "Strafe CD (s, 0=vanilla)", "掃射CD (秒, 0=標準)", "소사 쿨 (초, 0=기본)", "Tiefflug-CD (s, 0=Std.)", "CD Mitraill. (s, 0=défaut)", "КД штурм. (с, 0=станд.)");
        A("lblArtyCd", "炮击冷却 (秒, 0=原版)", "砲擊冷卻 (秒, 0=原版)", "Artillery CD (s, 0=vanilla)", "砲撃CD (秒, 0=標準)", "포격 쿨 (초, 0=기본)", "Artillerie-CD (s, 0=Std.)", "CD Artill. (s, 0=défaut)", "КД арты (с, 0=станд.)");
        A("lblCmdFreq", "AI 指挥频率 (%)", "AI 指揮頻率 (%)", "AI Strike Frequency (%)", "AI支援頻度 (%)", "AI 지원 빈도 (%)", "KI-Einsatzfrequenz (%)", "Fréquence IA (%)", "Частота ИИ-ударов (%)");
        A("lblCmdMaxStrikes", "同时打击上限 (轰炸/炮击/精确)", "同時打擊上限 (轟炸/砲擊/精確)", "Max Simultaneous Strikes (1-50)",
            "同時支援上限 (爆撃/砲撃/精密)", "동시 타격 상한 (폭격/포격/정밀)", "Max. parallele Schläge (1-50)",
            "Frappes simultanées max (1-50)", "Макс. одновр. ударов (1-50)");
        A("btnClearTanks", "删除所有坦克", "刪除所有坦克", "Delete All Tanks",
            "すべての戦車を削除", "모든 전차 삭제", "Alle Panzer entfernen",
            "Supprimer tous les chars", "Удалить все танки");

        // Tab 2 — Player & Map Intel Labels
        A("lblGod", "玩家无敌 (免伤)", "玩家無敵 (免傷)", "Player God Mode", "プレイヤー無敵", "플레이어 무적", "Spieler-Gottmodus", "Mode Invincible", "Бессмертие игрока");
        A("lblPlayerTankGod", "玩家所在坦克无敌（免伤）", "玩家所在坦克無敵（免傷）", "Player-Occupied Tank God Mode",
            "プレイヤー搭乗戦車を無敵化", "플레이어 탑승 전차 무적", "Spieler-Panzer unverwundbar",
            "Char occupé par le joueur invincible", "Неуязвимость танка с игроком");
        A("lblHitSound", "原生中弹音效", "原生中彈音效", "Native Hit Sound", "被弾サウンド再生", "피격 사운드", "Treffer-Soundeffekt", "Son d'impact natif", "Звук попадания");
        A("lblSpeed", "玩家移速 (%)", "玩家移速 (%)", "Player Speed (%)", "プレイヤー移動速度 (%)", "플레이어 이동 속도 (%)", "Spielertempo (%)", "Vitesse du joueur (%)", "Скорость игрока (%)");
        A("lblAmmo", "玩家弹药规则", "玩家彈藥規則", "Player Ammo Rule", "プレイヤー弾薬ルール", "플레이어 탄약 규칙", "Spieler-Munition", "Munitions joueur", "Боезапас игрока");
        A("lblTankAmmo", "玩家坦克炮弹规则", "玩家坦克砲彈規則", "Player Tank Shell Ammo Rule",
            "プレイヤー戦車砲弾ルール", "플레이어 전차 포탄 규칙", "Spieler-Panzergranaten-Regel",
            "Munitions d'obus du char joueur", "Боезапас орудия танка игрока");
        A("lblFreeRoles", "全兵种自由切换与上车", "全兵種自由切換與上車", "Unlock All Roles & Vehicles", "全兵科・全車両を解放", "모든 병과·차량 자유 이용", "Alle Rollen & Fahrzeuge", "Débloquer rôles & chars", "Все роли и техника");
        A("lblFreeTeamSwitch", "不限制玩家自由切换团队", "不限制玩家自由切換團隊", "Unrestricted Team Switching",
            "チーム切替制限を解除", "팀 전환 제한 해제", "Freier Teamwechsel", "Changement d'équipe libre", "Свободная смена команды");
        A("lblInstantFreeBuild", "免补给极速建造且无上限（GR/工事）", "免補給極速建造且無上限（GR/工事）", "Free Instant Unlimited Build (GR/Forts)",
            "無補給・爆速・無制限建築（GR/陣地）", "무보급 초고속 무제한 건설 (GR/진지)", "Gratis Sofort- & Endlosbau (GR/Bau)",
            "Construction gratuite/rapide/illimitée", "Бесплатн. быстр. стройка без лимита");
        A("lblFreeSatchelPlace", "取消炸药包放置限制（任意表面）", "取消炸藥包放置限制（任意表面）", "Unrestricted Satchel Placement",
            "サッチェル設置制限解除（任意面）", "폭약 가방 설치 제한 해제 (모든 표면)", "Sprengladung überall platzierbar",
            "Sacoche posable sur toute surface", "Снятие ограничений закладки взрывчатки");
        A("lblCommander", "指挥官配发 OP 怀表", "指揮官配發 OP 懷錶", "Commander OP Pocket Watch", "指揮官にOP懐中時計を支給", "지휘관 OP 회중시계 지급", "Kommandant OP-Taschenuhr", "Montre OP Commandant", "Карманные часы OP командира");
        A("lblKeepOP", "玩家永久 OP (不消失)", "玩家永久 OP (不消失)", "Permanent Player OP", "プレイヤーOPを永久化", "플레이어 OP 영구 유지", "Dauerhafter Spieler-OP", "OP joueur permanent", "Вечный OP игрока");
        A("lblMapInf", "地图显示敌方步兵红点", "地圖顯示敵方步兵紅點", "Show Enemy Infantry Red Dots", "敵歩兵の赤点をマップ表示", "지도에 적 보병 빨간 점 표시", "Feind-Infanterie (rote Punkte)", "Afficher infanterie ennemie", "Враж. пехота на карте (точки)");
        A("lblMapVeh", "地图显示敌方坦克与载具", "地圖顯示敵方坦克與載具", "Show Enemy Tanks & Vehicles", "敵戦車・車両をマップ表示", "지도에 적 전차·차량 표시", "Feind-Panzer auf Karte", "Afficher chars ennemis", "Враж. танки на карте");
        A("lblMapSpawns", "地图显示敌方驻军点与 OP", "地圖顯示敵方駐軍點與 OP", "Show Enemy Garrisons & OPs", "敵ギャリソン・OPをマップ表示", "지도에 적 거점·OP 표시", "Feind-Garnisonen & OPs", "Afficher garnisons/OPs", "Враж. гарнизоны и OP");
        A("btnMapAllOn", "全开敌军", "全開敵軍", "Show All Enemy", "敵表示 全オン", "적군 전체 표시", "Alle Feinde an", "Afficher ennemis", "Показать врагов");
        A("btnMapAllOff", "全关敌军", "全關敵軍", "Hide All Enemy", "敵表示 全オフ", "적군 전체 숨김", "Alle Feinde aus", "Masquer ennemis", "Скрыть врагов");
        A("mapHint",
            "• 分别开关敌方步兵、载具、驻军点/OP 在地图 (M) 与部署界面上的红标，我方图标不变。\n• 点上方按钮可一键全开/全关，局内按 F8 修改约 1 秒生效。",
            "• 分別開關敵方步兵、載具、駐軍點/OP 在地圖 (M) 與部署介面上的紅標，我方圖示不變。\n• 點上方按鈕可一鍵全開/全關，局內按 F8 修改約 1 秒生效。",
            "• Independently toggle red enemy icons (infantry, vehicles, Garrisons/OPs) on Tactical (M) & Deploy maps.\n• Use buttons above to toggle all at once; changes apply live (~1s) via F8.",
            "• 敵歩兵・車両・ギャリソン/OPの赤アイコンを戦術マップ(M)と展開画面で個別に切替できます。\n• 上のボタンで一括切替でき、試合中も F8 で約1秒反映されます。",
            "• 전술 지도(M)와 배치 지도에서 적 보병·차량·거점/OP 빨간 표시를 개별 전환합니다.\n• 위 버튼으로 일괄 전환하며 게임 중 F8로 약 1초 내 반영됩니다.",
            "• Rote Feindsymbole (Infanterie, Fahrzeuge, Garnisonen/OPs) auf Taktik- (M) & Einsatzkarte einzeln umschalten.\n• Oben alle gleichzeitig schalten; live (~1 Sek.) per F8.",
            "• Activez séparément les icônes rouges ennemies (infanterie, véhicules, garnisons/OPs) sur la carte (M).\n• Boutons ci-dessus pour tout basculer ; effet en direct (~1 s) via F8.",
            "• Отдельно включает красные значки врага (пехота, техника, гарнизоны/OP) на карте (M).\n• Кнопки выше переключают всё сразу; обновление в бою ~1 с (F8).");
        A("hdrObsCam",
            "观察者自由视角（训练场 OBS 上帝视角）",
            "觀察者自由視角（訓練場 OBS 上帝視角）",
            "Observer Free Camera (Practice Range OBS)",
            "観戦フリーカメラ（訓練場 OBS 視点）",
            "관전자 자유 시점 (훈련장 OBS 카메라)",
            "Beobachter-Freikamera (Übungsplatz-OBS)",
            "Caméra libre Observateur (OBS Stand de tir)",
            "Свободная камера наблюдателя (OBS)");
        A("btnObsCam",
            "进入 / 退出观察者视角 (快捷键 F7)",
            "進入 / 退出觀察者視角 (快速鍵 F7)",
            "Toggle Observer Free Camera (Hotkey F7)",
            "観戦フリーカメラを切替 (F7 キー)",
            "관전자 자유 시점 전환 (단축키 F7)",
            "Beobachter-Kamera umschalten (Taste F7)",
            "Activer / quitter Caméra OBS (Touche F7)",
            "Вкл / выкл камеру наблюдателя (F7)");
        A("tipObsCam",
            "复用游戏原生训练场/管理员自由飞天视角（AdminCam）。无论是否部署，按 F7 或点此按钮即可随时上天俯瞰全图看 AI 激战，再按 F7 瞬间回到原位继续战斗；观战期间 AI 不会攻击你的本体。",
            "復用遊戲原生訓練場/管理員自由飛天視角（AdminCam）。無論是否部署，按 F7 或點此按鈕即可隨時上天俯瞰全圖看 AI 激戰，再按 F7 瞬間回到原位繼續戰鬥；觀戰期間 AI 不會攻擊你的本體。",
            "Reuses HLL's native Practice Range / Admin Free Camera. Press F7 anytime (deployed or on deploy screen) to fly over the whole battlefield and watch AI fight; press F7 again to return seamlessly. AI ignores your paused soldier body while spectating.",
            "ゲーム標準の訓練場/管理者フリーカメラ（AdminCam）を使用。いつでも F7 で上空から戦場全体を観戦でき、再度 F7 で元の兵士へ即復帰。観戦中はAIが本体を攻撃しません。",
            "게임 기본 훈련장/관리자 자유 카메라(AdminCam)를 사용합니다. 언제든 F7로 상공에서 AI 전투를 관전하고 다시 F7로 복귀할 수 있으며 관전 중 AI는 본체를 공격하지 않습니다.",
            "Nutzt die native Übungsplatz-/Admin-Freikamera. Jederzeit F7 drücken, um frei über das Schlachtfeld zu fliegen und der KI zuzusehen; erneut F7 kehrt sofort zurück. KI ignoriert Ihren pausierten Soldaten.",
            "Réutilise la caméra libre native (AdminCam). Appuyez sur F7 à tout moment pour survoler le champ de bataille et regarder l'IA combattre ; rappuyez sur F7 pour revenir. L'IA ignore votre soldat en pause.",
            "Использует встроенную свободную камеру (AdminCam). Нажмите F7 в любой момент для полёта над полем боя; повторное F7 мгновенно вернёт вас к бойцу. ИИ игнорирует ваше тело в режиме наблюдения.");
        A("obsHint",
            "• 选边后无论是否部署，按 F7 即可一键开关 OBS 上帝视角（再按 F7 回到本体/部署图）。\n• 操控：WASD 飞行 · 空格/Ctrl 升降 · E/Q 变焦 · 滚轮调速 · H 透视标牌 · Home 隐藏界面。\n• 保护：观战期间 AI 步兵与坦克均不会攻击你的本体（载具内需先下车）。",
            "• 選邊後無論是否部署，按 F7 即可一鍵開關 OBS 上帝視角（再按 F7 回到本體/部署圖）。\n• 操控：WASD 飛行 · 空白鍵/Ctrl 升降 · E/Q 變焦 · 滾輪調速 · H 透視標牌 · Home 隱藏介面。\n• 保護：觀戰期間 AI 步兵與坦克均不會攻擊你的本體（載具內需先下車）。",
            "• Press F7 anytime (on deploy screen or deployed) to fly freely; press F7 again to return.\n• Controls: WASD fly · Space/Ctrl up/down · E/Q zoom · Scroll speed · H markers · Home UI.\n• Safety: AI infantry & tanks ignore your paused body (exit vehicles first).",
            "• 陣営選択後は展開前でも F7 で即切替（再押下で本体/展開画面へ復帰）。\n• 操作：WASD 飛行 · Space/Ctrl 昇降 · E/Q ズーム · ホイール速度 · H マーカー · Home UI。\n• 保護：観戦中はAI歩兵・戦車とも本体を攻撃しません（車両からは降車要）。",
            "• 진영 선택 후 배치 전에도 F7로 즉시 전환 (다시 F7로 본체/배치 화면 복귀).\n• 조작: WASD 비행 · Space/Ctrl 승강 · E/Q 줌 · 휠 속도 · H 표시 · Home UI.\n• 보호: 관전 중 AI 보병·전차가 본체를 공격하지 않습니다 (차량 하차 필요).",
            "• Nach Teamwahl jederzeit F7 drücken (auch vor Einsatz; erneut F7 kehrt zurück).\n• Steuerung: WASD · Leertaste/Strg Höhe · E/Q Zoom · Mausrad Tempo · H Marker · Pos1 UI.\n• Schutz: KI ignoriert Ihren Soldaten im OBS-Modus (Fahrzeuge vorher verlassen).",
            "• Après choix d'équipe, F7 à tout moment (même avant déploiement ; F7 pour revenir).\n• Contrôles : WASD · Espace/Ctrl hauteur · E/Q zoom · Molette vitesse · H repères · Début ATH.\n• Sécurité : l'IA ignore votre corps en OBS (sortez du véhicule d'abord).",
            "• После выбора стороны жмите F7 в любой момент (даже до высадки; F7 вернёт назад).\n• Упр.: WASD · Пробел/Ctrl высота · E/Q зум · Колесо скорость · H метки · Home HUD.\n• Защита: ИИ не атакует тело в OBS (выйдите из техники заранее).");

        // ComboBox option lists (pipe-separated)
        A("ammoItems",
            "有限弹药|无限后备弹药（需正常换弹）|无限弹匣（免换弹）",
            "有限彈藥|無限後備彈藥（需正常換彈）|無限彈匣（免換彈）",
            "Finite Ammo (Vanilla)|Infinite Reserve (Normal Reload)|Infinite Magazine (No Reload)",
            "有限弾薬（バニラ）|無限予備弾（通常リロード）|無限マガジン（リロード不要）",
            "유한 탄약 (기본)|무한 예비 탄약 (정상 재장전)|무한 탄창 (재장전 없음)",
            "Begrenzte Munition (Standard)|Unendl. Reserve (Nachladen)|Unendl. Magazin (kein Nachladen)",
            "Munitions limitées (Vanilla)|Réserve infinie (Rechargement)|Chargeur infini (Sans recharger)",
            "Огранич. боезапас (Стандарт)|Беск. резерв (с перезарядкой)|Беск. магазин (без перезарядки)");
        A("tankAmmoItems",
            "默认（有限炮弹）|后备弹药无限（需换弹）|无限弹药（免换弹）",
            "預設（有限砲彈）|後備彈藥無限（需換彈）|無限彈藥（免換彈）",
            "Default (Finite Shells)|Infinite Reserve (Must Reload)|Infinite Ammo (No Reload)",
            "標準（有限砲弾）|予備弾無限（要装填）|無限弾薬（装填不要）",
            "기본 (유한 포탄)|예비 탄약 무한 (재장전 필요)|무한 탄약 (재장전 없음)",
            "Standard (Begrenzt)|Unendl. Reserve (Nachladen)|Unendl. Munition (Kein Nachl.)",
            "Défaut (Obus limités)|Réserve infinie (Rechargement)|Munitions infinies (Sans rech.)",
            "По умолч. (Огранич.)|Беск. резерв (С перезарядкой)|Беск. снаряды (Без перезарядки)");
        A("botAmmoItems",
            "有限弹药（原版）|无限后备弹药（要换弹，默认）|无限弹药（不用换弹）",
            "有限彈藥（原版）|無限後備彈藥（要換彈，預設）|無限彈藥（不用換彈）",
            "Finite Ammo (Vanilla)|Infinite Reserve (Must Reload, Default)|Infinite Ammo (No Reload)",
            "有限弾薬（バニラ）|無限予備弾（要リロード・既定）|無限弾薬（リロード不要）",
            "유한 탄약 (기본)|무한 예비 탄약 (재장전 필요, 기본값)|무한 탄약 (재장전 없음)",
            "Begrenzte Munition (Standard)|Unendl. Reserve (Nachladen, Std.)|Unendl. Munition (kein Nachladen)",
            "Munitions limitées (Vanilla)|Réserve infinie (Rechargement, Défaut)|Munitions infinies (Sans recharger)",
            "Огранич. боезапас (Стандарт)|Беск. резерв (с перезарядкой, умолч.)|Беск. патроны (без перезарядки)");
        A("atAmmoItems",
            "有限弹药（原版后备）|无限后备，需换弹（默认）|无限弹匣（旧版）",
            "有限彈藥（原版後備）|無限後備，需換彈（預設）|無限彈匣（舊版）",
            "Finite Ammo (Vanilla Reserve)|Infinite Reserve + Reload (Default)|Infinite Magazine (Legacy)",
            "有限弾薬（バニラ予備）|無限予備・要リロード（既定）|無限マガジン（旧方式）",
            "유한 탄약 (기본 예비)|무한 예비 + 재장전 (기본값)|무한 탄창 (구버전)",
            "Begrenzte Munition (Standard)|Unendl. Reserve + Nachladen (Std.)|Unendl. Magazin (Alt)",
            "Munitions limitées (Vanilla)|Réserve infinie + Recharg. (Défaut)|Chargeur infini (Ancien)",
            "Огранич. (станд. резерв)|Беск. резерв + перезарядка (по умолч.)|Беск. магазин (старый)");
        A("autoBurstItems",
            "0 · 持续连发（不间断）|1 · 0.6~2秒点射（密集）|2 · 1~3秒点射|3 · 2~4秒点射|4 · 3~5秒点射（默认）|5 · 4~6秒点射|6 · 5~7秒点射|7 · 6~8秒点射|8 · 7~9秒点射|9 · 8~10秒点射|10 · 9~11秒点射",
            "0 · 持續連發（不間斷）|1 · 0.6~2秒點射（密集）|2 · 1~3秒點射|3 · 2~4秒點射|4 · 3~5秒點射（預設）|5 · 4~6秒點射|6 · 5~7秒點射|7 · 6~8秒點射|8 · 7~9秒點射|9 · 8~10秒點射|10 · 9~11秒點射",
            "0 · Continuous Auto|1 · 0.6–2s Burst (Fast)|2 · 1–3s Burst|3 · 2–4s Burst|4 · 3–5s Burst (Default)|5 · 4–6s Burst|6 · 5–7s Burst|7 · 6–8s Burst|8 · 7–9s Burst|9 · 8–10s Burst|10 · 9–11s Burst",
            "0 · 連続フルオート|1 · 0.6~2秒点射 (密)|2 · 1~3秒点射|3 · 2~4秒点射|4 · 3~5秒点射 (既定)|5 · 4~6秒点射|6 · 5~7秒点射|7 · 6~8秒点射|8 · 7~9秒点射|9 · 8~10秒点射|10 · 9~11秒点射",
            "0 · 지속 연사 (무휴지)|1 · 0.6~2초 점사 (밀집)|2 · 1~3초 점사|3 · 2~4초 점사|4 · 3~5초 점사 (기본)|5 · 4~6초 점사|6 · 5~7초 점사|7 · 6~8초 점사|8 · 7~9초 점사|9 · 8~10초 점사|10 · 9~11초 점사",
            "0 · Dauerfeuer|1 · 0,6–2s Stöße (Dicht)|2 · 1–3s Stöße|3 · 2–4s Stöße|4 · 3–5s Stöße (Std.)|5 · 4–6s Stöße|6 · 5–7s Stöße|7 · 6–8s Stöße|8 · 7–9s Stöße|9 · 8–10s Stöße|10 · 9–11s Stöße",
            "0 · Tir continu|1 · Rafales 0,6–2s|2 · Rafales 1–3s|3 · Rafales 2–4s|4 · Rafales 3–5s (Déf.)|5 · Rafales 4–6s|6 · Rafales 5–7s|7 · Rafales 6–8s|8 · Rafales 7–9s|9 · Rafales 8–10s|10 · Rafales 9–11s",
            "0 · Непрерывный огонь|1 · Пауза 0.6–2с|2 · Пауза 1–3с|3 · Пауза 2–4с|4 · Пауза 3–5с (Умолч.)|5 · Пауза 4–6с|6 · Пауза 5–7с|7 · Пауза 6–8с|8 · Пауза 7–9с|9 · Пауза 8–10с|10 · Пауза 9–11с");
        A("catItems",
            "全部载具|坦克|侦察装甲车|运兵卡车|补给车|半履带车|其他轻型车",
            "全部載具|坦克|偵察裝甲車|運兵卡車|補給車|半履帶車|其他輕型車",
            "All Vehicles|Tanks|Recon Vehicles|Transport Trucks|Supply Trucks|Halftracks|Other Light",
            "全車両|戦車|偵察装甲車|輸送トラック|補給トラック|ハーフトラック|その他軽車両",
            "전체 차량|전차|정찰 장갑차|수송 트럭|보급 트럭|하프트랙|기타 경차량",
            "Alle Fahrzeuge|Panzer|Aufklärer|Truppentransporter|Versorgungs-LKW|Halbketten|Sonstige",
            "Tous véhicules|Chars|Blindés reco|Camions transport|Camions ravit.|Halftracks|Autres légers",
            "Вся техника|Танки|Развед. броневики|Транспорт|Снабжение|БТР / полугус.|Прочие лёгкие");
        A("sideItems",
            "友军载具|敌军载具", "友軍載具|敵軍載具", "Friendly Vehicle|Enemy Vehicle",
            "味方車両|敵車両", "아군 차량|적군 차량", "Verbündetes Fahrzeug|Feindliches Fahrzeug",
            "Véhicule allié|Véhicule ennemi", "Союзная техника|Вражеская техника");
        A("tankTierItems",
            "默认（中坦为主 + 平衡出重坦）|仅轻坦|仅中坦|中坦以下（轻坦 + 中坦）|中坦 + 重坦|仅重坦|全级别混编（轻/中/重）",
            "預設（中坦為主 + 平衡出重坦）|僅輕坦|僅中坦|中坦以下（輕坦 + 中坦）|中坦 + 重坦|僅重坦|全級別混編（輕/中/重）",
            "Default (Med + Heavy Balance)|Light Tanks Only|Medium Tanks Only|Light + Medium (No Heavy)|Medium + Heavy|Heavy Tanks Only|All Tiers Mixed (L/M/H)",
            "既定（中戦車主体＋均衡重戦車）|軽戦車のみ|中戦車のみ|中戦車以下（軽＋中）|中戦車＋重戦車|重戦車のみ|全クラス混成（軽/中/重）",
            "기본 (중형 위주 + 밸런스 중전차)|경전차만|중형전차만|중형 이하 (경+중형)|중형 + 중전차|중전차만|전 등급 혼성 (경/중형/중)",
            "Standard (Mittel + Schw. Bal.)|Nur leichte Panzer|Nur mittlere Panzer|Leicht + Mittel (ohne Schwer)|Mittel + Schwer|Nur schwere Panzer|Alle Klassen (L/M/S)",
            "Défaut (Moyen + Lourd éq.)|Chars légers seuls|Chars moyens seuls|Léger + Moyen (sans lourd)|Moyen + Lourd|Chars lourds seuls|Tous rangs mixtes (L/M/H)",
            "Стандарт (Средн. + Тяж. бал.)|Только лёгкие|Только средние|Лёгкие + Средние (без тяж.)|Средние + Тяжёлые|Только тяжёлые|Все классы (Л/С/Т)");
        A("spawnModeItems",
            "玩家前方约 12 米|准星指向的地面|离黑圈最近的 HQ|后方 GR / 战线后方赶赴|自定义坐标（厘米）",
            "玩家前方約 12 公尺|準星指向的地面|離黑圈最近的 HQ|後方 GR / 戰線後方趕赴|自訂座標（公分）",
            "~12m Ahead of Player|Crosshair Ground Point|Nearest HQ to Objective|Rear GR / Frontline Approach|Custom Coordinates (cm)",
            "プレイヤー前方約12m|照準先の地面|拠点最寄りのHQ|後方GR / 戦線後方から出撃|カスタム座標 (cm)",
            "플레이어 전방 약 12m|조준점 지면|거점 최인접 HQ|후방 GR / 전선 후방 출격|사용자 지정 좌표 (cm)",
            "~12 m vor Spieler|Bodenpunkt am Fadenkreuz|Nächstes HQ zum Ziel|Hintere GR / Frontanfahrt|Eigene Koordinaten (cm)",
            "~12 m devant le joueur|Sol sous le viseur|QG le plus proche|Garnison arrière (GR)|Coordonnées (cm)",
            "~12 м перед игроком|Точка под прицелом|Ближайший штаб к цели|Тыловой GR / подход к фронту|Свои координаты (см)");
        A("crewModeItems",
            "空载（无人，可直接上车驾驶与开炮）|AI 双人乘员（玩家上车自动让位）|AI 仅炮手（玩家开车，AI 自动开炮）",
            "空載（無人，可直接上車駕駛與開砲）|AI 雙人乘員（玩家上車自動讓位）|AI 僅砲手（玩家開車，AI 自動開砲）",
            "Empty (Unmanned, drive & shoot yourself)|AI 2-Crew (Yields seat when player enters)|AI Gunner Only (Player drives, AI shoots)",
            "無人（自分で操縦・砲撃可能）|AI 2名乗員（搭乗時は自動で譲席）|AI砲手のみ（プレイヤー操縦・AI砲撃）",
            "무인 (직접 운전 및 사격)|AI 2인 승무원 (플레이어 탑승 시 양보)|AI 포수 전용 (플레이어 운전, AI 사격)",
            "Leer (selbst fahren & schießen)|KI-2er-Crew (räumt Platz für Spieler)|Nur KI-Schütze (Spieler fährt)",
            "Vide (conduite & tir libres)|Équipage IA (cède sa place au joueur)|Tireur IA seul (joueur conduit)",
            "Пустой (управляйте сами)|Экипаж ИИ 2 чел. (уступает игроку)|Только наводчик ИИ (игрок за рулём)");

        // Roles (17 roles pipe-separated matching roleKeys order)
        A("roleItems",
            "步枪兵|突击兵|自动步枪兵|医疗兵|支援兵|机枪手|反坦克兵|工程兵|小队长|坦克车长|坦克乘员|炮兵观察员|炮兵支援|炮兵工程师|侦察队长|狙击手|指挥官",
            "步槍兵|突擊兵|自動步槍兵|醫療兵|支援兵|機槍手|反坦克兵|工程兵|小隊長|坦克車長|坦克乘員|砲兵觀察員|砲兵支援|砲兵工程師|偵察隊長|狙擊手|指揮官",
            "Rifleman|Assault|Auto Rifleman|Medic|Support|Machine Gunner|Anti-Tank|Engineer|Officer|Tank Commander|Crewman|Arty Observer|Arty Support|Arty Engineer|Spotter|Sniper|Commander",
            "小銃兵|突撃兵|自動小銃兵|衛生兵|支援兵|機関銃手|対戦車兵|工兵|分隊長|戦車長|戦車乗員|砲兵観測手|砲兵支援|砲兵工兵|偵察分隊長|狙撃手|指揮官",
            "소총수|돌격병|자동소총수|의무병|지원병|기관총수|대전차병|공병|분대장|전차장|전차병|포병 관측병|포병 지원|포병 공병|정찰 분대장|저격수|지휘관",
            "Schütze|Sturmsoldat|Automatikschütze|Sanitäter|Unterstützer|MG-Schütze|Panzerabwehr|Pionier|Offizier|Panzerkommandant|Besatzung|Art.-Beobachter|Art.-Unterstützer|Art.-Pionier|Aufklärer|Scharfschütze|Kommandant",
            "Fusilier|Assaut|Fusilier auto|Médecin|Soutien|Mitrailleur|Antichar|Ingénieur|Officier|Chef de char|Équipage|Obs. artillerie|Soutien artill.|Ing. artillerie|Éclaireur|Tireur d'élite|Commandant",
            "Стрелок|Штурмовик|Автоматчик|Медик|Поддержка|Пулемётчик|Бронебойщик|Инженер|Офицер|Командир танка|Член экипажа|Наблюдатель арт.|Поддержка арт.|Инженер арт.|Разведчик|Снайпер|Командир");

        // Tab 3 Spawner labels & buttons
        A("lblCat", "类别", "類別", "Category", "カテゴリ", "분류", "Kategorie", "Catégorie", "Категория");
        A("lblModel", "车辆型号（自动加载全图蓝图）", "車輛型號（自動載入全圖藍圖）", "Vehicle Model (Auto-loaded)",
            "車両モデル（全マップ自動読込）", "차량 모델 (자동 로드)", "Fahrzeugmodell (Auto)", "Modèle de véhicule", "Модель техники");
        A("lblSide", "刷出阵营", "刷出陣營", "Faction", "陣営", "진영", "Seite", "Camp", "Сторона");
        A("lblLocMode", "刷出位置", "刷出位置", "Spawn Location", "出現位置", "소환 위치", "Spawnpunkt", "Position", "Место спавна");
        A("lblYaw", "朝向 (度)", "朝向 (度)", "Yaw (deg)", "向き (度)", "방향 (도)", "Winkel (°)", "Cap (°)", "Курс (°)");
        A("lblCrew", "乘员模式", "乘員模式", "Crew Mode", "乗員モード", "승무원 모드", "Besatzung", "Équipage", "Экипаж");
        A("btnSpawn", "立即刷出一辆", "立即刷出一輛", "Spawn Vehicle", "車両を出現", "차량 소환", "Fahrzeug spawnen", "Faire apparaître", "Заспавнить");
        A("btnRole", "切换为该兵种", "切換為該兵種", "Switch Role", "兵科を切替", "병과 전환", "Rolle wechseln", "Changer de rôle", "Сменить роль");
        A("btnOP", "在脚下建立永久 OP", "在腳下建立永久 OP", "Place Permanent OP Here", "足元に永久OPを設置", "발밑에 영구 OP 설치", "Dauer-OP hier setzen", "Placer OP permanent", "Поставить вечный OP");
        A("posPrefix", "玩家当前坐标 (cm): ", "玩家目前座標 (cm): ", "Player Position (cm): ",
            "プレイヤー現在座標 (cm): ", "플레이어 현재 좌표 (cm): ", "Spielerposition (cm): ", "Position joueur (cm) : ", "Координаты игрока (см): ");
        A("spawnTip",
            "支持空载或 AI 乘员刷车（AI 乘员置换 2 个步兵名额，绝不超 Bot 上限）；选「后方 GR」可在指定阵营后方驻军点刷出坦克自动赶赴前线（无后方 GR 时自动回退战线后方/HQ）。",
            "支援空載或 AI 乘員刷車（AI 乘員置換 2 個步兵名額，絕不超 Bot 上限）；選「後方 GR」可在指定陣營後方駐軍點刷出坦克自動趕赴前線（無後方 GR 時自動回退戰線後方/HQ）。",
            "Spawn empty or AI-crewed tanks freely (AI crews swap 2 infantry slots, never exceeding bot caps). Pick 'Rear GR' to deploy for either side at a rear Garrison and advance to the front (auto-falls back to rear line/HQ).",
            "無人・AI乗員戦車を自由に出現可能（AI乗員は歩兵枠2名と入替、総Bot上限超過なし）。「後方GR」を選ぶと指定陣営の後方ギャリソンから前線へ進撃します（無い場合は後方/HQへ自動フォールバック）。",
            "무인 또는 AI 승무원 전차를 자유롭게 소환할 수 있습니다(AI 승무원은 보병 2명 슬롯 전환). '후방 GR' 선택 시 지정 진영 후방 거점에서 전선으로 출격합니다(없으면 후방/HQ로 자동 대체).",
            "Spawnt leere oder KI-Panzer (KI-Crew tauscht 2 Infanterie-Plätze). Mit 'Hintere GR' startet ein KI-Panzer an einer hinteren Garnison und rückt an die Front vor (Fallback: Hinterland/HQ).",
            "Fait apparaître chars vides ou IA (l'équipage IA remplace 2 bots). Choisissez « Garnison arrière (GR) » pour déployer un char vers le front depuis une garnison arrière (repli auto sur l'arrière/QG).",
            "Спавнит пустые или ИИ-танки (экипаж ИИ заменяет 2 пехотинцев). «Тыловой GR» выпускает танк у тылового гарнизона выбранной стороны с маршем к фронту (резерв — тыл/штаб).");
        A("roleTip",
            "部署界面加入任意小队即可自由切换任意兵种（无人数限制）；指挥官也可直接手持怀表左键放置永久 OP。",
            "部署介面加入任意小隊即可自由切換任意兵種（無人數限制）；指揮官也可直接手持懷錶左鍵放置永久 OP。",
            "Join any squad on the deployment screen to switch to any role without limits; Commander can also place a permanent OP with the pocket watch.",
            "展開画面で任意の分隊に参加すれば制限なく全兵科に切替可能。指揮官は懐中時計の左クリックでも永久OPを設置できます。",
            "배치 화면에서 아무 분대에나 합류하면 인원 제한 없이 모든 병과로 전환 가능하며, 지휘관은 회중시계로도 영구 OP를 설치할 수 있습니다.",
            "Tritt einem beliebigen Trupp bei, um jede Rolle ohne Limit zu wählen; der Kommandant kann auch per Taschenuhr einen Dauer-OP setzen.",
            "Rejoignez n'importe quelle escouade pour choisir tout rôle sans limite ; le Commandant peut aussi poser un OP permanent à la montre.",
            "Вступите в любой отряд для свободного выбора любой роли; командир также может ставить вечный OP карманными часами.");

        // Tab 4 Scoreboard
        A("scoreWait", "等待单人对局连接…", "等待單人對局連線…", "Waiting for local solo match…",
            "ソロ対局の接続待機中…", "로컬 솔로 매치 대기 중…", "Warte auf lokales Solo-Match…",
            "En attente d'une partie solo…", "Ожидание локального матча…");
        A("scoreCols",
            "阵营|作战单位|击杀|阵亡|战斗得分", "陣營|作戰單位|擊殺|陣亡|戰鬥得分", "Side|Unit|Kills|Deaths|Score",
            "陣営|ユニット|キル|デス|スコア", "진영|유닛|킬|데스|점수", "Seite|Einheit|Kills|Tode|Punkte",
            "Camp|Unité|Élim.|Morts|Score", "Сторона|Боец|Убийства|Смерти|Счёт");
        A("scoreSideFriendly", "友军", "友軍", "Friendly", "味方", "아군", "Verbündet", "Allié", "Союзник");
        A("scoreSideEnemy", "敌军", "敵軍", "Enemy", "敵軍", "적군", "Feind", "Ennemi", "Враг");
        A("scorePlayer", "玩家（我）", "玩家（我）", "PLAYER (You)", "プレイヤー（自分）", "플레이어 (나)", "SPIELER (Du)", "JOUEUR (Vous)", "ИГРОК (Вы)");
        A("scoreGunsDefault",
            "每次确认击杀敌人计 10 分（同步写入局内 Tab 原生计分板）", "每次確認擊殺敵人計 10 分（同步寫入局內 Tab 原生記分板）",
            "Each confirmed kill awards 10 points (synced to the native in-game Tab scoreboard)",
            "キル確認ごとに 10 ポイント加算（ゲーム内 Tab スコアボードと同期）",
            "적 처치 확인 시 10점 부여 (인게임 Tab 점수판과 실시간 동기화)",
            "Jeder bestätigte Abschuss gibt 10 Punkte (synchronisiert mit Tab-Punktestand)",
            "Chaque élimination vaut 10 pts (synchronisé avec le tableau Tab en jeu)",
            "Каждое убийство даёт 10 очков (синхронизировано с таблицей Tab в игре)");
        A("scoreSummaryFmt",
            "战场存活：友军 {0} 人 · 敌军 {1} 人 · AI 坦克 {2} 辆（总载具 {3} 辆）",
            "戰場存活：友軍 {0} 人 · 敵軍 {1} 人 · AI 坦克 {2} 輛（總載具 {3} 輛）",
            "Alive: Friendly {0} · Enemy {1} · AI Tanks {2} (Total Vehicles {3})",
            "生存：味方 {0} · 敵 {1} · AI戦車 {2} 両（総車両 {3} 両）",
            "생존: 아군 {0}명 · 적군 {1}명 · AI 전차 {2}대 (총 차량 {3}대)",
            "Aktiv: Verb. {0} · Feind {1} · KI-Panzer {2} (Gesamt {3})",
            "Actifs : Alliés {0} · Ennemis {1} · Chars IA {2} (Total {3})",
            "В бою: Союзн. {0} · Враг {1} · Танки ИИ {2} (Всего техн. {3})");
        A("scoreGunsFmt",
            "重火器统计：坦克穿甲弹 {0} 发 · 坦克高爆弹 {1} 发 · 反坦克火箭 {2} 发   |   击杀 +10 分",
            "重火器統計：坦克穿甲彈 {0} 發 · 坦克高爆彈 {1} 發 · 反坦克火箭 {2} 發   |   擊殺 +10 分",
            "Heavy Fire: Tank AP {0} · Tank HE {1} · Infantry AT Rockets {2}   |   +10 pts/kill",
            "重火器：戦車AP {0}発 · 戦車HE {1}発 · 対戦車ロケット {2}発   |   +10点/キル",
            "중화기: 전차 AP {0}발 · 전차 HE {1}발 · 대전차 로켓 {2}발   |   +10점/킬",
            "Schwere Waffen: Panzer-AP {0} · Panzer-HE {1} · AT-Raketen {2}   |   +10 Pkt./Kill",
            "Armes lourdes : AP {0} · HE {1} · Roquettes AT {2}   |   +10 pts/élim.",
            "Тяж. огонь: ББ {0} · ОФ {1} · Ракеты ПТ {2}   |   +10 очков/убийство");

        // Bottom buttons & status
        A("btnSave", "保存设置", "儲存設定", "Save Settings", "設定を保存", "설정 저장", "Speichern", "Enregistrer", "Сохранить");
        A("btnLaunch", "保存并启动单机", "儲存並啟動單機", "Save & Launch Solo", "保存して起動", "저장 후 실행", "Speichern & Starten", "Enregistrer & Lancer", "Сохранить и запуск");
        A("fbDefault",
            "仅限本机单人离线对局 · 局内按 F8 / Insert 随时呼出", "僅限本機單人離線對局 · 局內按 F8 / Insert 隨時呼出",
            "Offline local solo only · Press F8 / Insert anytime in-game", "オフラインソロ専用 · 試合中 F8 / Insert で随時呼出",
            "오프라인 로컬 솔로 전용 · 게임 중 F8 / Insert로 호출", "Nur Offline-Solo · Im Spiel F8 / Einfg drücken",
            "Solo local hors-ligne · F8 / Inser en jeu", "Только локальный офлайн · F8 / Insert в игре");
        A("fbSaved", "设置已保存并同步局内 · {0}", "設定已儲存並同步局內 · {0}", "Saved & synced live · {0}",
            "設定を保存・同期しました · {0}", "설정 저장 및 실시간 동기화 완료 · {0}", "Gespeichert & synchronisiert · {0}",
            "Enregistré & synchronisé · {0}", "Сохранено и синхронизировано · {0}");
        A("fbNeedMatch", "进入单人对局并选择阵营后即可执行", "進入單人對局並選擇陣營後即可執行", "Join a local solo match & pick a side first",
            "ソロ対局に入り陣営を選択してから実行してください", "솔로 매치에 진입하고 진영을 선택한 후 실행하세요",
            "Bitte erst ein lokales Match betreten & Seite wählen", "Rejoignez une partie solo et choisissez un camp",
            "Сначала войдите в соло-матч и выберите сторону");
        A("fbCmdSent", "指令已发送，等待游戏执行…", "指令已發送，等待遊戲執行…", "Command sent, waiting for game…",
            "コマンド送信済み、実行待機中…", "명령 전송 완료, 게임 실행 대기 중…", "Befehl gesendet, warte auf Spiel…",
            "Commande envoyée, en attente…", "Команда отправлена, ожидание…");
        A("fbRunning", "游戏已在运行，设置已实时应用（按 F8 切回）", "遊戲已在執行，設定已即時套用（按 F8 切回）",
            "Game already running; settings applied live (press F8 to return)", "ゲーム起動中。設定は即時反映済み（F8で復帰）",
            "게임이 이미 실행 중이며 설정이 즉시 반영되었습니다 (F8로 복귀)", "Spiel läuft bereits; Änderungen live aktiv (F8 zurück)",
            "Jeu déjà lancé ; réglages appliqués (F8 pour revenir)", "Игра уже запущена; настройки применены (F8 — назад)");
        A("fbLaunching", "正在启动单机游戏… 进图后按 F8 随时呼出", "正在啟動單機遊戲… 進圖後按 F8 隨時呼出",
            "Launching solo game… Press F8 in-match anytime", "ソロゲームを起動中… 開始後 F8 で呼出可能",
            "솔로 게임 실행 중… 진입 후 언제든 F8로 호출", "Starte Solo-Spiel… Im Match jederzeit F8 drücken",
            "Lancement du jeu solo… F8 disponible en partie", "Запуск игры… В матче нажимайте F8");
        A("fbQuickTravel", "已发送直进/换图指令，等待游戏加载战局…", "已發送直進/換圖指令，等待遊戲載入戰局…",
            "Map travel request sent, waiting for game to load…", "マップ移動指令を送信、読込待機中…",
            "전장 이동 명령 전송 완료, 로딩 대기 중…", "Kartenwechsel gesendet, warte auf Laden…",
            "Changement de carte envoyé, chargement…", "Запрос перехода отправлен, ждём загрузку…");
        A("fbUe4ssOn", "UE4SS 开发者调试模式已开启（重启游戏生效）", "UE4SS 開發者除錯模式已開啟（重啟遊戲生效）",
            "UE4SS Developer Debug Mode enabled (restart game to apply)", "UE4SS デバッグモードを有効化（再起動で反映）",
            "UE4SS 개발자 디버그 모드 켜짐 (게임 재시작 후 적용)", "UE4SS Entwickler-Debugmodus aktiviert (Spiel neu starten)",
            "Mode débogage UE4SS activé (redémarrer le jeu)", "Режим отладки UE4SS включён (перезапустите игру)");
        A("fbUe4ssOff", "UE4SS 开发者调试模式已关闭（性能模式，重启游戏生效）", "UE4SS 開發者除錯模式已關閉（效能模式，重啟遊戲生效）",
            "UE4SS Debug Mode disabled (Perf mode; restart game to apply)", "UE4SS デバッグモードを無効化（性能モード・再起動で反映）",
            "UE4SS 디버그 모드 꺼짐 (성능 모드, 게임 재시작 후 적용)", "UE4SS Debugmodus deaktiviert (Leistung; Neustart)",
            "Mode débogage UE4SS désactivé (Perf ; redémarrer le jeu)", "Отладка UE4SS выключена (произв.; перезапустите игру)");
        A("stGameUp", "游戏已启动 · 进入地图后自动连接", "遊戲已啟動 · 進入地圖後自動連線", "Game running · Auto-connects on map load",
            "ゲーム起動中 · マップ読込後に自動接続", "게임 실행 중 · 맵 로드 시 자동 연결", "Spiel aktiv · Verbindet beim Kartenstart",
            "Jeu actif · Connexion auto sur carte", "Игра запущена · Автоподключение на карте");
        A("stStandby", "局外预备模式 · 可预先调参后启动", "局外預備模式 · 可預先調參後啟動", "Pre-game standby · Configure & launch",
            "待機モード · 事前設定して起動可能", "대기 모드 · 사전 설정 후 실행", "Bereitschaft · Konfigurieren & starten",
            "Veille · Configurer et lancer", "Ожидание · Настройте и запустите");
        A("stLiveFmt", "{0}\n友军 {1}  敌军 {2}  AI坦克 {3}", "{0}\n友軍 {1}  敵軍 {2}  AI坦克 {3}", "{0}\nAlly {1}  Enemy {2}  AI Tanks {3}",
            "{0}\n味方 {1}  敵 {2}  AI戦車 {3}", "{0}\n아군 {1}  적군 {2}  AI전차 {3}", "{0}\nVerb. {1}  Feind {2}  KI-Panzer {3}",
            "{0}\nAllié {1}  Enn. {2}  Chars IA {3}", "{0}\nСоюзн. {1}  Враг {2}  Танки ИИ {3}");
        A("stReadErr", "无法读取本地状态", "無法讀取本地狀態", "Cannot read local status", "ステータス読取不可",
            "로컬 상태를 읽을 수 없음", "Status nicht lesbar", "Statut illisible", "Нет доступа к статусу");
        A("stNoGameRoot",
            "未检测到游戏主程序\n请将整合包放至 Steam / Epic 游戏根目录",
            "未偵測到遊戲主程式\n請將整合包放至 Steam / Epic 遊戲根目錄",
            "Game executable not found\nPlace mod in Steam / Epic game root",
            "ゲーム本体が未検出です\nSteam / Epic フォルダ直下に配置してください",
            "게임 실행 파일 미감지\nSteam / Epic 게임 루트에 배치하세요",
            "Spiel-EXE nicht gefunden\nIn Steam- / Epic-Spielordner legen",
            "Jeu introuvable\nPlacez le mod dans le dossier Steam / Epic",
            "Файл игры не найден\nПоместите мод в папку Steam / Epic");
        A("fbNoGameRoot",
            "未找到游戏主程序：请将整合包覆盖到 Steam (HLL.exe) 或 Epic (HLLEpicGamesStore.exe) 根目录",
            "未找到遊戲主程式：請將整合包覆蓋至 Steam (HLL.exe) 或 Epic (HLLEpicGamesStore.exe) 根目錄",
            "Game exe not found: extract mod into Steam (HLL.exe) or Epic (HLLEpicGamesStore.exe) root",
            "ゲーム本体未検出：Steam (HLL.exe) または Epic (HLLEpicGamesStore.exe) フォルダ直下へ配置してください",
            "게임 파일 없음: Steam (HLL.exe) 또는 Epic (HLLEpicGamesStore.exe) 루트 폴더에 덮어써 주세요",
            "Spiel-EXE fehlt: Mod in den Steam- (HLL.exe) oder Epic-Ordner (HLLEpicGamesStore.exe) entpacken",
            "Exécutable introuvable : placez le mod dans la racine Steam (HLL.exe) ou Epic (HLLEpicGamesStore.exe)",
            "Исполняемый файл не найден: скопируйте мод в корень Steam (HLL.exe) или Epic (HLLEpicGamesStore.exe)");
        A("fbNoLauncher",
            "缺少 HLLoffline_start.exe（请检查杀毒软件隔离区或重新解压覆盖）",
            "缺少 HLLoffline_start.exe（請檢查防毒隔離區或重新解壓覆蓋）",
            "Missing HLLoffline_start.exe (check antivirus quarantine or re-extract mod)",
            "HLLoffline_start.exe が見つかりません（ウイルス対策隔離または再展開を確認）",
            "HLLoffline_start.exe 없음 (백신 격리함 확인 또는 모드 재설치 필요)",
            "HLLoffline_start.exe fehlt (Antivirus-Quarantäne prüfen oder Mod neu entpacken)",
            "HLLoffline_start.exe manquant (vérifiez l'antivirus ou réextrayez le mod)",
            "Нет HLLoffline_start.exe (проверьте карантин антивируса или переустановите мод)");
        A("msgNoGameRoot",
            "未在当前目录检测到 Hell Let Loose 游戏主程序：\n• Steam 版：HLL\\Binaries\\Win64\\HLL-Win64-Shipping.exe\n• Epic 版：HLL\\Binaries\\Win64\\HLLEpicGamesStore-Win64-Shipping.exe\n\n请将整合包全部文件解压并直接覆盖到游戏根目录（与 HLL.exe 或 HLLEpicGamesStore.exe 同级），再从此控制台启动。",
            "未在目前目錄偵測到 Hell Let Loose 遊戲主程式：\n• Steam 版：HLL\\Binaries\\Win64\\HLL-Win64-Shipping.exe\n• Epic 版：HLL\\Binaries\\Win64\\HLLEpicGamesStore-Win64-Shipping.exe\n\n請將整合包全部檔案解壓並直接覆蓋至遊戲根目錄（與 HLL.exe 或 HLLEpicGamesStore.exe 同層），再由此控制台啟動。",
            "Hell Let Loose executable was not found in this folder:\n• Steam: HLL\\Binaries\\Win64\\HLL-Win64-Shipping.exe\n• Epic: HLL\\Binaries\\Win64\\HLLEpicGamesStore-Win64-Shipping.exe\n\nPlease extract all mod files directly into your game root folder (next to HLL.exe or HLLEpicGamesStore.exe) and launch from there.",
            "このフォルダに Hell Let Loose 本体が見つかりません：\n• Steam版：HLL\\Binaries\\Win64\\HLL-Win64-Shipping.exe\n• Epic版：HLL\\Binaries\\Win64\\HLLEpicGamesStore-Win64-Shipping.exe\n\n整合パックの全ファイルをゲーム直下フォルダ（HLL.exe または HLLEpicGamesStore.exe と同じ階層）へ上書き展開してから起動してください。",
            "현재 폴더에서 Hell Let Loose 실행 파일을 찾을 수 없습니다:\n• Steam: HLL\\Binaries\\Win64\\HLL-Win64-Shipping.exe\n• Epic: HLL\\Binaries\\Win64\\HLLEpicGamesStore-Win64-Shipping.exe\n\n모드 파일 전체를 게임 루트 폴더(HLL.exe 또는 HLLEpicGamesStore.exe와 같은 위치)에 덮어쓴 뒤 다시 실행하세요.",
            "Hell Let Loose wurde in diesem Ordner nicht gefunden:\n• Steam: HLL\\Binaries\\Win64\\HLL-Win64-Shipping.exe\n• Epic: HLL\\Binaries\\Win64\\HLLEpicGamesStore-Win64-Shipping.exe\n\nBitte alle Mod-Dateien direkt in den Spiel-Hauptordner (neben HLL.exe oder HLLEpicGamesStore.exe) entpacken und erneut starten.",
            "L'exécutable Hell Let Loose est introuvable dans ce dossier :\n• Steam : HLL\\Binaries\\Win64\\HLL-Win64-Shipping.exe\n• Epic : HLL\\Binaries\\Win64\\HLLEpicGamesStore-Win64-Shipping.exe\n\nVeuillez extraire tous les fichiers du mod dans le dossier racine du jeu (à côté de HLL.exe ou HLLEpicGamesStore.exe) puis relancer.",
            "Исполняемый файл Hell Let Loose не найден в этой папке:\n• Steam: HLL\\Binaries\\Win64\\HLL-Win64-Shipping.exe\n• Epic: HLL\\Binaries\\Win64\\HLLEpicGamesStore-Win64-Shipping.exe\n\nРаспакуйте все файлы мода в корневую папку игры (рядом с HLL.exe или HLLEpicGamesStore.exe) и запустите консоль оттуда.");
        A("msgNoLauncher",
            "未找到单机启动器 HLLoffline_start.exe，可能未完整解压或被杀毒软件误拦截。\n请重新覆盖整合包并将游戏根目录加入安全软件白名单。",
            "未找到單機啟動器 HLLoffline_start.exe，可能未完整解壓或遭防毒軟體誤攔截。\n請重新覆蓋整合包並將遊戲根目錄加入防毒白名單。",
            "Offline launcher HLLoffline_start.exe was not found. It may be missing from extraction or quarantined by antivirus.\nPlease re-extract the mod and add your game root folder to antivirus exclusions.",
            "オフライン起動ツール HLLoffline_start.exe が見つかりません。展開漏れ、またはセキュリティソフトに隔離された可能性があります。\n再展開の上、ゲームフォルダを除外設定に追加してください。",
            "오프라인 런처 HLLoffline_start.exe를 찾을 수 없습니다. 압축 해제가 누락되었거나 백신에 격리되었을 수 있습니다.\n모드를 다시 덮어쓰고 게임 폴더를 백신 예외로 등록하세요.",
            "Der Offline-Launcher HLLoffline_start.exe fehlt. Möglicherweise unvollständig entpackt oder vom Antivirus in Quarantäne verschoben.\nBitte Mod neu entpacken und den Spielordner als Ausnahme hinzufügen.",
            "Le lanceur hors-ligne HLLoffline_start.exe est introuvable (extraction incomplète ou mise en quarantaine antivirus).\nVeuillez réextraire le mod et ajouter le dossier du jeu aux exclusions antivirus.",
            "Не найден офлайн-лаунчер HLLoffline_start.exe — возможно, архив распакован не полностью или файл удалён антивирусом.\nПереустановите мод и добавьте папку игры в исключения антивируса.");

        // Command reply translations
        A("cmdOK", "车辆已成功刷出", "車輛已成功刷出", "Vehicle spawned", "車両を出現させました", "차량 소환 완료", "Fahrzeug gespawnt", "Véhicule apparu", "Техника заспавнена");
        A("cmdNoClass", "未能加载该车型蓝图", "未能載入該車型藍圖", "Blueprint class unavailable", "車両ブループリント読込失敗", "차량 블루프린트 로드 실패", "Fahrzeug-Blueprint fehlt", "Blueprint véhicule introuvable", "Модель техники недоступна");
        A("cmdBlocked", "目标位置空间不足，请换开阔地面或选 HQ", "目標位置空間不足，請換開闊地面或選 HQ", "Spawn spot blocked; try open ground or HQ",
            "出現位置が塞がっています（開けた場所かHQを選択）", "소환 위치가 막혀 있습니다 (개활지 또는 HQ 선택)", "Spawnpunkt blockiert; offenes Gelände/HQ wählen",
            "Zone bloquée ; essayez terrain dégagé ou QG", "Место занято; выберите открытое место или штаб");
        A("cmdNoPoint", "位置无效，请先部署角色或选择 HQ 刷车", "位置無效，請先部署角色或選擇 HQ 刷車", "Invalid position; deploy first or pick HQ",
            "位置が無効です（先に展開するかHQを選択）", "위치가 유효하지 않습니다 (먼저 배치하거나 HQ 선택)", "Ungültige Position; erst spawnen oder HQ wählen",
            "Position invalide ; déployez-vous ou choisissez QG", "Неверная точка; высадитесь или выберите штаб");
        A("cmdNoMotor", "未找到坦克物理底盘", "未找到坦克物理底盤", "Tank physics chassis not found", "戦車の物理シャーシ未検出", "전차 물리 섀시 없음", "Panzer-Chassis nicht gefunden", "Châssis physique introuvable", "Шасси танка не найдено");
        A("cmdJoin", "请先进入部署界面（会自动编入小队）", "請先進入部署介面（會自動編入小隊）", "Enter deployment screen first", "先に展開画面へ入ってください", "먼저 배치 화면에 진입하세요", "Zuerst Einsatzbildschirm öffnen", "Ouvrez l'écran de déploiement", "Откройте экран высадки");
        A("cmdRole", "已切换兵种", "已切換兵種", "Role switched", "兵科を切替えました", "병과 전환 완료", "Rolle gewechselt", "Rôle changé", "Роль изменена");
        A("cmdRoleQ", "已预约兵种（下次复活生效）", "已預約兵種（下次復活生效）", "Role queued (applies next respawn)", "兵科予約済み（次回リスポーン適用）", "병과 예약됨 (다음 부활 시 적용)", "Rolle vorgemerkt (nächster Spawn)", "Rôle en file (prochain spawn)", "Роль назначена (при след. спавне)");
        A("cmdRoleFail", "兵种切换未完成", "兵種切換未完成", "Role switch failed", "兵科切替に失敗", "병과 전환 실패", "Rollenwechsel fehlgeschlagen", "Échec changement de rôle", "Не удалось сменить роль");
        A("cmdPost", "永久前哨站（OP）已在脚下建立", "永久前哨站（OP）已在腳下建立", "Permanent Outpost (OP) placed here", "永久前哨基地(OP)を設置しました", "영구 전초기지(OP)가 설치되었습니다", "Dauerhafter OP hier platziert", "OP permanent placé ici", "Вечный OP установлен здесь");
        A("cmdGarr", "永久驻军点已在脚下建立", "永久駐軍點已在腳下建立", "Permanent Garrison placed here", "永久ギャリソンを設置しました", "영구 거점이 설치되었습니다", "Dauerhafte Garnison platziert", "Garnison permanente placée", "Вечный гарнизон установлен");
        A("cmdCleared", "已清除场上全部坦克", "已清除場上全部坦克", "All active tanks cleared",
            "戦場の全戦車を削除しました", "전장의 모든 전차를 삭제했습니다", "Alle aktiven Panzer entfernt",
            "Tous les chars actifs supprimés", "Все активные танки удалены");
        A("cmdTravel", "正在切换到新战局", "正在切換到新戰局", "Traveling to selected match",
            "選択マップへ移動中", "선택 전장으로 이동 중", "Wechsle zu gewähltem Match",
            "Chargement de la partie", "Переход на выбранную карту");
        A("cmdTravelFail", "切图指令未执行", "切圖指令未執行", "Map travel failed",
            "マップ移動に失敗", "전장 이동 실패", "Kartenwechsel fehlgeschlagen",
            "Échec changement de carte", "Ошибка перехода на карту");

        // Tooltips (?) for every single option
        A("tipFriendly",
            "己方步兵 AI 数量（已取消 255 人数上限，支持 0–9999 按电脑配置自由设定）。默认 25v25 兼顾流畅与稳定；原版满编为 49+50（50v50）；总计超过 120 人需要高配 CPU。AI 坦克乘员独立编制，不计入此人数。",
            "己方步兵 AI 數量（已取消 255 人數上限，支援 0–9999 依電腦效能自由設定）。預設 25v25 兼顧流暢與穩定；原版滿編為 49+50（50v50）；總計超過 120 人需要高配 CPU。AI 坦克乘員獨立編制，不計入此人數。",
            "Friendly infantry AI bots (255 cap removed — set freely from 0–9999 as far as your PC can handle!). Default 25v25 for stability; vanilla full match is 49+50 (50v50); >120 total bots requires a strong CPU. AI tank crews are counted separately.",
            "味方歩兵AIの人数（255人上限を撤廃、PC性能に応じて0〜9999まで自由設定）。安定性のため既定は25v25、バニラ満員は49+50（50v50）。合計120人超は高性能CPUが必要です。AI戦車乗員は別枠です。",
            "아군 보병 AI 수 (255명 상한 해제, PC 사양에 맞게 0~9999 자유 설정). 기본값은 25v25이며 원판 풀방은 49+50 (50v50)입니다. 총 120명 초과 시 고사양 CPU가 필요합니다. AI 전차 승무원은 별도입니다.",
            "Verbündete Infanterie-Bots (255er-Limit aufgehoben — frei einstellbar 0–9999 je nach PC-Leistung). Standard 25v25; Vanilla-Match 49+50; >120 Bots erfordern eine starke CPU. Panzerbesatzungen zählen extra.",
            "Bots d'infanterie alliés (limite de 255 supprimée — réglable de 0 à 9999 selon votre PC). Défaut 25v25 ; match vanilla 49+50 ; >120 bots requiert un CPU puissant. Les équipages de chars sont séparés.",
            "Союзные пехотные боты (лимит 255 снят — задавайте свободно от 0 до 9999 по мощности ПК). По умолчанию 25v25; стандарт 49+50; >120 ботов требуют мощный CPU. Экипажи танков считаются отдельно.");
        A("tipEnemy",
            "敌方步兵 AI 数量（已取消 255 人数上限，支持 0–9999 按电脑配置自由设定）。默认 25v25 兼顾流畅与稳定；原版满编为 49+50（50v50）；总计超过 120 人需要高配 CPU。局内调整实时生效。",
            "敵方步兵 AI 數量（已取消 255 人數上限，支援 0–9999 依電腦效能自由設定）。預設 25v25 兼顧流暢與穩定；原版滿編為 49+50（50v50）；總計超過 120 人需要高配 CPU。局內調整即時生效。",
            "Enemy infantry AI bots (255 cap removed — set freely from 0–9999 as far as your PC can handle!). Default 25v25 for stability; vanilla full match is 49+50 (50v50); >120 total bots requires a strong CPU. Applies live in-match.",
            "敵歩兵AIの人数（255人上限を撤廃、PC性能に応じて0〜9999まで自由設定）。安定性のため既定は25v25、バニラ満員は49+50（50v50）。合計120人超は高性能CPUが必要です。試合中でもリアルタイムに反映されます。",
            "적군 보병 AI 수 (255명 상한 해제, PC 사양에 맞게 0~9999 자유 설정). 기본값은 25v25이며 원판 풀방은 49+50 (50v50)입니다. 총 120명 초과 시 고사양 CPU가 필요합니다. 게임 중 실시간 반영됩니다.",
            "Feindliche Infanterie-Bots (255er-Limit aufgehoben — frei einstellbar 0–9999 je nach PC-Leistung). Standard 25v25; Vanilla-Match 49+50; >120 Bots erfordern eine starke CPU. Wirkt live im Match.",
            "Bots d'infanterie ennemis (limite de 255 supprimée — réglable de 0 à 9999 selon votre PC). Défaut 25v25 ; match vanilla 49+50 ; >120 bots requiert un CPU puissant. Effet en direct.",
            "Вражеские пехотные боты (лимит 255 снят — задавайте свободно от 0 до 9999 по мощности ПК). По умолчанию 25v25; стандарт 49+50; >120 ботов требуют мощный CPU. Применяется сразу в бою.");
        A("tipDifficulty",
            "AI 枪法反应、命中率、动态视野与坦克瞄准速度百分比（40%–300%，默认 140%）。\n• 档位：40-100% 普通｜110-160% 老兵｜170-220% 精锐｜230-260% 炼狱｜270-300% 地狱。\n• 武器兵种视野 + 姿态暴露缩放：按枪械兵种区分视野（冲锋枪/步枪/机枪/狙击手），并对目标姿态动态缩放——站立露头/快跑约 200m 致命压制、蹲姿慢移约 135m、匍匐隐蔽约 95m。\n• 严格双射线视线检测、烟雾遮蔽与真实换弹，零透视锁头。",
            "AI 槍法反應、命中率、動態視野與坦克瞄準速度百分比（40%–300%，預設 140%）。\n• 檔位：40-100% 普通｜110-160% 老兵｜170-220% 精銳｜230-260% 煉獄｜270-300% 地獄。\n• 武器兵種視野 + 姿態暴露縮放：按槍械兵種區分視野（衝鋒槍/步槍/機槍/狙擊手），並依目標姿態動態縮放——站立露頭/奔跑約 200m 致命壓制、蹲姿慢移約 135m、匍匐隱蔽約 95m。\n• 嚴格雙射線視線檢測、煙霧遮蔽與真實換彈，零透視鎖頭。",
            "Scales AI infantry aim accuracy, reaction speed, dynamic sight, and tank gunnery (40%–300%, default 140%).\n• Tiers: 40-100% Normal | 110-160% Veteran | 170-220% Elite | 230-260% Hardcore | 270-300% Hell.\n• Weapon-role sight + posture exposure scaling: sight varies by weapon role (SMG/Rifle/MG/Sniper) and target posture — standing peek/sprint ~200m lethal, slow crouch ~135m, slow prone ~95m.\n• Strict dual-ray LOS, smoke occlusion, and real reloads — zero wallhack.",
            "AIの反応速度・命中精度・動的視界・戦車照準速度の倍率（40%〜300%、既定140%）。\n• 兵科別視界＋姿勢露出倍率：立ち姿/疾走は約200mで致命的捕捉、しゃがみ約135m、伏せ約95m。\n• 厳格な二重レイLOS・煙幕遮蔽・通常リロードを維持（透視なし）。",
            "AI 반응 속도·명중률·동적 시야 및 전차 조준 성능 배율 (40%~300%, 기본 140%).\n• 무기 병과별 시야 + 자세 노출 배율: 서서 노출/질주 약 200m 치명적 포착, 앉아 저속 이동 약 135m, 엎드려 은폐 약 95m.\n• 이중 레이캐스트 시야·연막 차폐·정상 재장전 유지 (월핵 없음).",
            "Skaliert Zielgenauigkeit, Reaktion, Sichtweite und Panzer-Zieltempo der KI (40%–300%, Std. 140%).\n• Waffenrollen-Sicht + Haltungs-Skalierung: stehend/sprintend ~200 m tödlich, geduckt ~135 m, liegend ~95 m.\n• Strikte Sichtlinie, Rauch-Verdeckung & echtes Nachladen — kein Wallhack.",
            "Ajuste précision, réaction, vision dynamique et tir des chars IA (40%–300%, défaut 140%).\n• Vision par arme + posture : debout/course ~200 m mortel, accroupi ~135 m, couché ~95 m.\n• Double rayon LOS strict, fumée et vrais rechargements — zéro wallhack.",
            "Точность, реакция, обзор и наведение танков ИИ (40%–300%, по умолч. 140%).\n• Обзор по типу оружия и позе цели: стоя/на бегу ~200 м смертельно, в приседе ~135 м, лёжа ~95 м.\n• Строгая проверка видимости, дым и честная перезарядка — без воллхака.");
        A("tipBotFireRate",
            "调节 AI 步兵的整体开火节奏与火力密度（25%–300%，默认 100%，步进 25%，局内修改约 0.5 秒即时生效）：\n• 保持各枪械原生真实射速（如 MG42 1200 RPM 与栓动拉栓节奏），绝不魔改武器参数。\n• 全自动武器与重机枪：调高会缩短连发停顿并适度延长单梭压制时长，火力压制更密集；调低则放缓压制节奏。\n• 半自动与栓动步枪：缩放发间跟枪停顿与目标重锁反应，保持精准点杀特性。",
            "調節 AI 步兵的整體開火節奏與火力密度（25%–300%，預設 100%，步進 25%，局內修改約 0.5 秒即時生效）：\n• 保留各槍械原生真實射速（如 MG42 1200 RPM 與栓動拉栓節奏），絕不魔改武器參數。\n• 全自動武器與重機槍：調高會縮短連發停頓並適度延長單梭壓制時長；調低則放緩壓制節奏。\n• 半自動與栓動步槍：縮放發間跟槍停頓與目標重鎖反應，維持精準點殺特性。",
            "Scales AI infantry firing cadence and combat fire density (25%–300%, default 100%, step 25%; applies live in-match within ~0.5s):\n• Preserves authentic native weapon ROF (e.g. MG42 1200 RPM & bolt cycling) without altering gun stats.\n• Full-auto & MGs: higher values shorten burst pauses and slightly extend suppressive bursts; lower values ease suppression cadence.\n• Semi-auto & bolt rifles: scales between-shot follow-up pause & target re-lock while keeping precision lethality.",
            "AI歩兵の射撃頻度と火力密度を調整します（25%〜300%、既定100%、25%刻み、試合中約0.5秒で即時反映）：\n• 武器固有の発射レート（MG42の1200RPMやボルト操作など）はそのまま維持します。\n• フルオート・機関銃：上げるほど連射間の休止が短くなり制圧バーストが長くなります。\n• セミオート・ボルト小銃：高精度な狙撃特性を保ったまま次弾までの間隔と再捕捉速度を調整します。",
            "AI 보병의 사격 리듬과 화력 밀도를 조절합니다 (25%~300%, 기본 100%, 25% 단위, 게임 중 약 0.5초 내 즉시 반영):\n• MG42 1200 RPM·볼트 장전 등 무기 고유의 실제 연사 속도는 그대로 유지됩니다.\n• 완전자동·기관총: 높일수록 점사 간 휴지가 짧아지고 제압 연사가 길어지며, 낮추면 템포가 완만해집니다.\n• 반자동·볼트액션 소총: 정밀 사격 특성을 유지하면서 발사 간격과 재조준 반응 속도를 조절합니다.",
            "Skaliert die Feuerfrequenz und Gefechtsdichte der KI-Infanterie (25%–300%, Std. 100%, 25%-Schritte; wirkt live im Match in ~0,5 s):\n• Bewahrt die authentische native Waffen-Kadenz (z. B. MG42 1200 SPM & Repetieren).\n• Vollauto & MGs: höhere Werte verkürzen Feuerpausen und verlängern Unterdrückungsfeuerstöße.\n• Halbauto & Repetierer: skaliert Nachzielpause & Zielerfassung bei voller Präzision.",
            "Ajuste la cadence de tir et la densité de feu de l'infanterie IA (25%–300%, défaut 100%, pas de 25% ; effet en direct ~0,5 s) :\n• Préserve la cadence native authentique des armes (ex. MG42 1200 coups/min et réarmement à verrou).\n• Armes auto & MG : plus élevé = pauses réduites et rafales de suppression allongées.\n• Semi-auto & verrou : ajuste la pause entre tirs et le reverrouillage tout en gardant la précision.",
            "Масштабирует частоту стрельбы и плотность огня пехоты ИИ (25%–300%, по умолч. 100%, шаг 25%; действует в бою за ~0,5 с):\n• Сохраняет аутентичную скорострельность оружия (MG42 1200 выстр./мин, работу затвора).\n• Автоматы и пулемёты: выше — короче паузы и длиннее очереди подавления.\n• Полуавтоматы и болтовки: регулирует паузу между выстрелами и доводку, сохраняя высокую точность.");
        A("tipAutoBurst",
            "控制 AI 机枪手（MG42/M1919 等）与全自动步枪/冲锋枪的点射停顿间隔（0–10 秒，默认 4 = 3~5 秒点射；局内修改约 1 秒即时生效）：\n• 0（持续连发）：长时间压制连发，火力最密集。\n• 1–10（N-1 ~ N+1 秒点射）：每次短促点射后停顿约 (N-1)~(N+1) 秒再开火（默认 4 即每 3~5 秒一次真实战术点射，避免不停扫射的噪音）。\n• 半自动与栓动步枪保持精准点杀不受影响，仍由上方「AI 士兵开火频率」控制。",
            "控制 AI 機槍手（MG42/M1919 等）與全自動步槍/衝鋒槍的點射停頓間隔（0–10 秒，預設 4 = 3~5 秒點射；局內修改約 1 秒即時生效）：\n• 0（持續連發）：長時間壓制連發，火力最密集。\n• 1–10（N-1 ~ N+1 秒點射）：每次短促點射後停頓約 (N-1)~(N+1) 秒再開火（預設 4 即每 3~5 秒一次真實戰術點射，避免不停掃射的噪音）。\n• 半自動與栓動步槍保持精準點殺不受影響，仍由上方「AI 士兵開火頻率」控制。",
            "Controls pause interval between bursts for AI Machine Guns (MG42/M1919) and Full-Auto rifles/SMGs (0–10s, default 4 = 3–5s bursts; updates live in ~1s):\n• 0 (Continuous Auto): sustained high-intensity suppression with brief pauses.\n• 1–10 ((N-1)–(N+1)s Bursts): crisp tactical bursts followed by a randomized (N-1)–(N+1)s pause (default 4 = 3–5s authentic cadence without constant spray).\n• Semi-auto & bolt-action rifles remain crisp and lethal, scaled by AI Soldier Fire Rate above.",
            "AI機関銃（MG42/M1919等）とフルオート小銃・SMGのバースト間隔を設定します（0〜10秒、既定4＝3〜5秒点射、試合中約1秒で即時反映）：\n• 0（連続フルオート）：長い連射と短い休止で高密度に制圧。\n• 1〜10（N-1〜N+1秒点射）：短い点射の後に約(N-1)〜(N+1)秒の休止を挟み、リアルな戦場射撃リズムを維持。\n• セミオート・ボルト小銃は上の「AI兵士の射撃頻度」で制御されます。",
            "AI 기관총(MG42/M1919 등) 및 완전자동 소총/SMG의 점사 간격을 제어합니다 (0~10초, 기본 4 = 3~5초 점사, 게임 중 약 1초 내 실시간 반영):\n• 0 (지속 연사): 짧은 휴지로 끊임없이 제압 사격.\n• 1~10 ((N-1)~(N+1)초 점사): 짧은 전술 점사 후 (N-1)~(N+1)초 휴지하여 현실적인 총성 리듬 유지.\n• 반자동·볼트액션 소총은 위의 'AI 보병 사격 빈도' 설정을 따릅니다.",
            "Steuert die Feuerpause zwischen Feuerstößen für KI-MGs (MG42/M1919) und vollautomatische Waffen (0–10 s, Std. 4 = 3–5 s Stöße; wirkt live in ~1 s):\n• 0 (Dauerfeuer): intensives Dauer-Unterdrückungsfeuer.\n• 1–10 ((N-1)–(N+1) s Stöße): kurze taktische Feuerstöße mit (N-1)–(N+1) s Pause für realistische Gefechtsakustik.\n• Halbautomatik- & Repetiergewehre bleiben präzise und folgen der KI-Feuerrate oben.",
            "Contrôle la pause entre rafales pour les mitrailleuses IA (MG42/M1919) et armes automatiques (0–10 s, défaut 4 = rafales 3–5 s ; effet en direct ~1 s) :\n• 0 (Tir continu) : feu de suppression soutenu à haute intensité.\n• 1–10 (Rafales (N-1)–(N+1) s) : rafales tactiques courtes suivies d'une pause de (N-1)–(N+1) s pour un rythme de combat réaliste.\n• Les fusils semi-auto et à verrou suivent la cadence de tir IA ci-dessus.",
            "Задаёт паузу между очередями пулемётов (MG42/M1919) и автоматов/ПП ИИ (0–10 с, по умолч. 4 = 3–5 с; применяется в бою за ~1 с):\n• 0 (Непрерывный огонь): длительное плотное подавление с короткими паузами.\n• 1–10 (Пауза (N-1)–(N+1) с): короткие тактические очереди с паузой (N-1)–(N+1) с для реалистичного звука боя.\n• Полуавтоматы и болтовки по-прежнему регулируются частотой стрельбы ИИ выше.");
        A("tipBotHealth",
            "步兵 AI 出生时的初始血量（原版标准为 100，可调 10–500）。",
            "步兵 AI 出生時的初始血量（原版標準為 100，可調 10–500）。",
            "Starting health of infantry bots on spawn (vanilla = 100, range 10–500).",
            "歩兵AIのスポーン時HP（標準100、範囲10〜500）。",
            "보병 AI 스폰 시 기본 체력 (기본값 100, 범위 10~500).",
            "Start-Lebenspunkte von Infanterie-Bots beim Spawn (Standard 100).",
            "Points de vie initiaux des bots à l'apparition (vanilla = 100).",
            "Начальное здоровье пехотных ботов (стандарт 100, диапазон 10–500).");
        A("tipBotAmmo",
            "控制 AI 步兵枪械（步枪/冲锋枪/机枪/手枪）的弹药规则（局内修改约 1 秒生效；反坦克火箭筒仍由下方「AI 反坦克兵弹药」独立控制）：\n• 有限弹药（原版）：保留原版初始弹匣，打光后自动切手枪、近距冷兵器冲锋或进圈掩护，经弹药箱补给后恢复主武器。\n• 无限后备弹药（要换弹，默认）：后备弹药无限，弹匣打空或交火间隙执行原生第三人称换弹动作。\n• 无限弹药（不用换弹）：免换弹且机枪不过热，保留栓动步枪真实拉栓节奏。",
            "控制 AI 步兵槍械（步槍/衝鋒槍/機槍/手槍）的彈藥規則（局內修改約 1 秒生效；反坦克火箭筒仍由下方「AI 反坦克兵彈藥」獨立控制）：\n• 有限彈藥（原版）：保留原版初始彈匣，打光後自動切手槍、近距冷兵器衝鋒或進圈掩護，經彈藥箱補給後恢復主武器。\n• 無限後備彈藥（要換彈，預設）：後備彈藥無限，彈匣打空或交火間隙執行原生第三人稱換彈動作。\n• 無限彈藥（不用換彈）：免換彈且機槍不過熱，保留栓動步槍真實拉栓節奏。",
            "Controls ammo rules for all AI infantry firearms (rifles/SMGs/MGs/pistols; applies live in ~1s; AT launchers remain separately controlled by AI Anti-Tank Ammo below):\n• Finite Ammo (Vanilla): uses vanilla magazine counts; when dry, bots switch to sidearms, charge in melee at close range, or push objectives until resupplied.\n• Infinite Reserve (Must Reload, Default): unlimited reserve with authentic native reload animations when mags empty or between fights.\n• Infinite Ammo (No Reload): skips reloads & MG overheat while preserving authentic bolt cycling.",
            "AI歩兵の銃器（小銃・SMG・機関銃・拳銃）の弾薬ルールを設定します（試合中約1秒で即時反映。対戦車ロケットは下の「AI対戦車兵の弾薬」で個別管理）：\n• 有限弾薬（バニラ）：標準の携行弾数を使用。弾切れ時は拳銃切替・近距離白兵戦・拠点制圧へ移行。\n• 無限予備弾（要リロード・既定）：予備弾無限。弾倉が空または戦闘合間に通常リロードを実行。\n• 無限弾薬（リロード不要）：リロード不要・MG過熱なし（ボルト動作は維持）。",
            "AI 보병 화기(소총/SMG/기관총/권총)의 탄약 규칙을 설정합니다(게임 중 약 1초 내 즉시 반영, 대전차 로켓은 아래 'AI 대전차병 탄약'에서 별도 제어):\n• 유한 탄약 (기본): 기본 탄창 수 유지. 탄약 소진 시 권총 전환·근접 돌격·거점 점령으로 대응.\n• 무한 예비 탄약 (재장전 필요, 기본값): 예비 탄약 무한. 탄창 소진 또는 교전 틈에 실제 재장전 수행.\n• 무한 탄약 (재장전 없음): 재장전 및 기관총 과열 없음(볼트액션 장전은 유지).",
            "Regelt Munition für alle KI-Infanteriewaffen (Gewehre/MPs/MGs/Pistolen; wirkt live in ~1 s; Panzerabwehr bleibt separat über KI-Panzerabwehr-Muni geregelt):\n• Begrenzte Munition (Standard): Standard-Magazine; ohne Munition Wechsel auf Pistole, Nahkampf oder Zielvorstoß.\n• Unendl. Reserve (Nachladen, Std.): Unbegrenzte Reserve mit echtem Nachladen bei leerem Magazin.\n• Unendl. Munition (kein Nachladen): Ohne Nachladen & MG-Überhitzung; Repetieren bleibt erhalten.",
            "Règle les munitions des armes d'infanterie IA (fusils/PM/MG/pistolets ; effet en direct ~1 s ; les lance-roquettes AT restent gérés par Munitions AT des bots) :\n• Munitions limitées (Vanilla) : chargeurs d'origine ; à sec, passage au pistolet, corps-à-corps ou prise d'objectif.\n• Réserve infinie (Rechargement, Défaut) : réserve illimitée avec vrais rechargements natifs.\n• Munitions infinies (Sans recharger) : sans rechargement ni surchauffe MG, tout en gardant le réarmement à verrou.",
            "Правила боезапаса стрелкового оружия пехоты ИИ (винтовки/ПП/пулемёты/пистолеты; действует сразу ~1 с; ПТ-гранатомёты управляются отдельно ниже):\n• Огранич. боезапас (Стандарт): стандартные магазины; при нехватке — переход на пистолет, ближний бой или захват точек.\n• Беск. резерв (с перезарядкой, умолч.): бесконечный резерв с реальной перезарядкой.\n• Беск. патроны (без перезарядки): без перезарядки и перегрева пулемётов с сохранением затвора.");
        A("tipAtAmmo",
            "控制 AI 反坦克兵发射火箭筒时的弹药规则：\n• 有限弹药：仅使用原版携带的后备火箭弹。\n• 无限后备，需换弹（默认）：打完一发必须执行原生换弹动作，更真实。\n• 无限弹匣：旧版免换弹行为。",
            "控制 AI 反坦克兵發射火箭筒時的彈藥規則：\n• 有限彈藥：僅使用原版攜帶的後備火箭彈。\n• 無限後備，需換彈（預設）：打完一發必須執行原生換彈動作，更真實。\n• 無限彈匣：舊版免換彈行為。",
            "Controls AI Anti-Tank launcher ammo:\n• Finite: vanilla reserve rockets only.\n• Infinite Reserve + Reload (default): fires 1 rocket then performs real native reload.\n• Infinite Magazine: legacy no-reload mode.",
            "AI対戦車兵の弾薬ルール：\n• 有限弾薬：バニラ予備弾のみ。\n• 無限予備・要リロード（既定）：1発ごとに通常リロードを実行。\n• 無限マガジン：旧式の無リロード。",
            "AI 대전차병 로켓 탄약 규칙:\n• 유한 탄약: 기본 예비 탄약만 사용.\n• 무한 예비 + 재장전(기본값): 발사 후 실제 재장전 수행.\n• 무한 탄창: 구버전 재장전 없음.",
            "Munitionsregel für KI-Panzerabwehr:\n• Begrenzt: Standard-Reserve.\n• Unendl. Reserve + Nachladen (Std.): realistisches Nachladen nach jedem Schuss.\n• Unendl. Magazin: ohne Nachladen.",
            "Munitions des bots Antichar :\n• Limitées : réserve vanilla.\n• Réserve infinie + Rechargement (défaut) : rechargement réel après chaque tir.\n• Chargeur infini : ancien mode sans rechargement.",
            "Боезапас ПТ-ботов:\n• Ограниченный: стандартный резерв.\n• Беск. резерв + перезарядка (по умолч.): реальная перезарядка после выстрела.\n• Беск. магазин: старый режим без перезарядки.");
        A("tipWarfare",
            "冲突模式（Warfare）单局总时间（分钟，1–360；设为 0 使用原版 90 分钟）。\n原版每秒倒计时与时间归零判胜负（按占领据点多寡，平局比人力）均已生效；局内调整后立即将当前剩余时间设为所选分钟数，改回 0 恢复原版倒计时。",
            "衝突模式（Warfare）單局總時間（分鐘，1–360；設為 0 使用原版 90 分鐘）。\n原版每秒倒數與時間歸零判勝負（按佔領據點多寡，平手比人力）均已生效；局內調整後立即將目前剩餘時間設為所選分鐘數，改回 0 恢復原版倒數。",
            "Total Warfare match duration in minutes (1–360; 0 = vanilla 90 min).\nVanilla countdown and timeout win/loss (most sectors owned; Manpower tiebreaker) are active. Changing this in-match immediately sets current remaining time; setting 0 restores the vanilla countdown.",
            "ウォーフェアの総試合時間（分、1〜360；0＝バニラ標準90分）。\nバニラ本来の毎秒カウントダウンと時間切れ勝敗判定（占領拠点数・同数時は人的資源）が機能します。試合中に変更すると現在の残り時間に即時反映され、0に戻すとバニラ標準に復元されます。",
            "워페어 모드 총 경기 시간(분, 1~360; 0 = 기본 90분).\n원판 초당 카운트다운과 시간 종료 승패 판정(점령 거점 수, 동률 시 인력)이 정상 작동합니다. 게임 중 변경 시 현재 남은 시간이 즉시 해당 분으로 설정되며, 0으로 돌리면 원판 카운트다운으로 복원됩니다.",
            "Gesamtdauer im Modus Kriegsführung in Minuten (1–360; 0 = Standard 90 Min.).\nOriginal-Countdown und Zeitablauf-Siegwertung (Sektoren, bei Gleichstand Mannschaftsstärke) sind aktiv. Änderungen im Match setzen die Restzeit sofort; 0 stellt den Standard-Countdown wieder her.",
            "Durée totale du mode Guerre en minutes (1–360 ; 0 = 90 min vanilla).\nLe compte à rebours et la victoire/défaite au temps (secteurs détenus, puis effectifs) sont actifs. Une modification en partie applique immédiatement le temps restant ; 0 rétablit le chrono d'origine.",
            "Общая длительность режима «Война» в минутах (1–360; 0 = стандарт 90 мин).\nРаботает стандартный отсчёт и определение победы по истечении времени (число секторов, при равенстве — людские ресурсы). Изменение в бою сразу задаёт оставшееся время; 0 возвращает стандартный отсчёт.");
        A("tipOffensive",
            "攻防模式（Offensive）每个据点的倒计时（分钟，1–180；设为 0 使用原版每点 30 分钟，首点 +2 分钟）。\n原版每秒倒计时、加时（Overtime）与时间归零判胜负均已生效；每次攻占新据点时自动按此值重置下一点倒计时。局内调整立即将当前剩余时间设为该分钟数，改回 0 恢复原版倒计时。",
            "攻防模式（Offensive）每個據點的倒數時間（分鐘，1–180；設為 0 使用原版每點 30 分鐘，首點 +2 分鐘）。\n原版每秒倒數、加時（Overtime）與時間歸零判勝負均已生效；每次攻佔新據點時自動按此值重設下一點倒數。局內調整立即將目前剩餘時間設為該分鐘數，改回 0 恢復原版倒數。",
            "Time per sector in Offensive mode in minutes (1–180; 0 = vanilla 30 min/sector, +2 min on first sector).\nVanilla countdown, Overtime, and timeout win/loss are active; capturing a sector resets the next sector timer to this value. Changing this in-match immediately sets current remaining time; setting 0 restores vanilla countdown.",
            "オフェンシブの各拠点制限時間（分、1〜180；0＝バニラ標準30分/拠点、第1拠点は+2分）。\nバニラ本来のカウントダウン・延長戦（Overtime）・勝敗判定が機能し、拠点占領ごとにこの設定値で再計測されます。試合中に変更すると現在の残り時間に即時反映され、0で標準に戻ります。",
            "오펜시브 모드 거점당 제한 시간(분, 1~180; 0 = 기본 30분/거점, 첫 거점 +2분).\n원판 카운트다운·연장전(Overtime)·시간 종료 승패 판정이 작동하며, 거점 점령 시 다음 거점 시간이 이 값으로 자동 초기화됩니다. 게임 중 변경 시 남은 시간이 즉시 적용되며 0이면 원판으로 복원됩니다.",
            "Zeit pro Sektor im Offensiv-Modus in Minuten (1–180; 0 = Standard 30 Min./Sektor, +2 Min. für Sektor 1).\nOriginal-Countdown, Overtime und Siegwertung sind aktiv; jede Eroberung setzt die Zeit auf diesen Wert zurück. Änderungen im Match setzen die Restzeit sofort; 0 stellt Standard wieder her.",
            "Durée par secteur en mode Offensive en minutes (1–180 ; 0 = 30 min/secteur vanilla, +2 min au 1er).\nCompte à rebours, prolongation (Overtime) et victoire/défaite au temps sont actifs ; chaque capture réinitialise le chrono à cette valeur. Modification en direct immédiate ; 0 rétablit le mode vanilla.",
            "Время на каждый сектор в режиме «Наступление» в минутах (1–180; 0 = стандарт 30 мин/точка, +2 мин на первую).\nРаботают стандартный отсчёт, овертайм и победа по времени; захват сектора сбрасывает таймер на это значение. Изменение в бою сразу задаёт оставшееся время; 0 возвращает стандарт.");
        A("tipSkirmish",
            "遭遇战（Skirmish）单局总时间（分钟，1–180；设为 0 使用原版 30 分钟）。\n原版每秒倒计时与时间归零判胜负均已生效；局内调整后立即将当前剩余时间设为所选分钟数，改回 0 恢复原版倒计时。",
            "遭遇戰（Skirmish）單局總時間（分鐘，1–180；設為 0 使用原版 30 分鐘）。\n原版每秒倒數與時間歸零判勝負均已生效；局內調整後立即將目前剩餘時間設為所選分鐘數，改回 0 恢復原版倒數。",
            "Total Skirmish match duration in minutes (1–180; 0 = vanilla 30 min).\nVanilla countdown and timeout win/loss are active. Changing this in-match immediately sets current remaining time; setting 0 restores the vanilla countdown.",
            "スカーミッシュの総試合時間（分、1〜180；0＝バニラ標準30分）。\nバニラ本来のカウントダウンと時間切れ勝敗判定が機能します。試合中に変更すると現在の残り時間に即時反映され、0に戻すとバニラ標準に復元されます。",
            "스커미시 모드 총 경기 시간(분, 1~180; 0 = 기본 30분).\n원판 카운트다운과 시간 종료 승패 판정이 작동합니다. 게임 중 변경 시 현재 남은 시간이 즉시 해당 분으로 설정되며, 0으로 돌리면 원판 카운트다운으로 복원됩니다.",
            "Gesamtdauer im Modus Scharmützel in Minuten (1–180; 0 = Standard 30 Min.).\nOriginal-Countdown und Zeitablauf-Siegwertung sind aktiv. Änderungen im Match setzen die Restzeit sofort; 0 stellt den Standard-Countdown wieder her.",
            "Durée totale du mode Escarmouche en minutes (1–180 ; 0 = 30 min vanilla).\nLe compte à rebours et la victoire/défaite au temps sont actifs. Une modification en partie applique immédiatement le temps restant ; 0 rétablit le chrono d'origine.",
            "Общая длительность режима «Схватка» в минутах (1–180; 0 = стандарт 30 мин).\nРаботают стандартный отсчёт и победа по истечении времени. Изменение в бою сразу задаёт оставшееся время; 0 возвращает стандартный отсчёт.");
        A("tipCapture",
            "进攻模式（Offensive）占领单个据点所需秒数。设为 0 使用原版 60 秒。",
            "進攻模式（Offensive）佔領單個據點所需秒數。設為 0 使用原版 60 秒。",
            "Seconds required to capture one sector in Offensive mode (0 = vanilla 60s).",
            "オフェンシブで1拠点を占領するのに必要な秒数（0で標準60秒）。",
            "오펜시브 모드에서 거점 1개 점령 소요 시간(초). 0이면 기본 60초.",
            "Sekunden zur Eroberung eines Sektors in Offensive (0 = Standard 60 s).",
            "Secondes pour capturer un point en Offensive (0 = 60 s vanilla).",
            "Секунд на захват точки в Наступлении (0 = стандарт 60 с).");
        A("tipTanksEnabled",
            "AI 坦克总开关：关闭后停止自动出动坦克、停止装甲平衡重坦、停止向坦克塞入 AI 乘员，并让现有 AI 坦克静默停机（仍可在「刷车」页手动刷空载坦克自己开）。",
            "AI 坦克總開關：關閉後停止自動出動坦克、停止裝甲平衡重坦、停止向坦克塞入 AI 乘員，並讓現有 AI 坦克靜默停機（仍可在「刷車」頁手動刷空載坦克自己開）。",
            "Master AI Tank switch: when OFF, stops auto tank spawns, disables Armor Balance counter-heavies, stops AI crew injection, and idles existing AI tanks (manual empty tank spawning still works).",
            "AI戦車のマスタースイッチ：オフにすると自動戦車スポーン・装甲バランス重戦車・AI乗員配置を停止し、既存AI戦車を停止します（手動の無人戦車スポーンは引き続き利用可能）。",
            "AI 전차 마스터 스위치: 끄면 자동 전차 소환, 기갑 밸런스 중전차, AI 승무원 배치를 중단하고 기존 AI 전차를 정지시킵니다(수동 무인 전차 소환은 가능).",
            "Hauptschalter für KI-Panzer: Aus stoppt Auto-Spawns, Balance-Panzer und KI-Besatzungen und legt aktive KI-Panzer still (manuelle leere Panzer funktionieren weiter).",
            "Interrupteur général chars IA : désactivé, arrête les spawns auto, l'équilibrage lourd et les équipages IA (les spawns manuels vides restent disponibles).",
            "Главный переключатель танков ИИ: при выключении отключает автоспавн, тяжёлый баланс и экипажи ИИ, останавливая активные танки ИИ (ручной спавн пустых танков доступен).");
        A("tipSpgEnabled",
            "AI 自行火炮独立开关（与上方「启用 AI 坦克」相互独立）：\n• 每方阵营最多同时出动 1 辆 AI 自行火炮（如灰熊/雪曼105/KV-2/丘吉尔AVRE/主教），不计入常规坦克导演的「每方/单方/全局最大坦克数」上限，在后方火力阵地进行曲射支援。\n• 关闭后停止自动刷出 AI 自火，并自动撤出 AI 乘员、清理纯 AI 自火（不会删除玩家正在乘坐的自火）。局内修改约 1 秒生效。",
            "AI 自行火砲獨立開關（與上方「啟用 AI 坦克」相互獨立）：\n• 每方陣營最多同時出動 1 輛 AI 自行火砲（如灰熊/雪曼105/KV-2/丘吉爾AVRE/主教），不計入常規坦克導演的「每方/單方/全局最大坦克數」上限，在後方火力陣地進行曲射支援。\n• 關閉後停止自動刷出 AI 自火，並自動撤出 AI 乘員、清理純 AI 自火（不會刪除玩家正在乘坐的自火）。局內修改約 1 秒生效。",
            "Independent AI Self-Propelled Artillery (SPG) switch (separate from Enable AI Tanks):\n• Spawns at most 1 AI SPG per faction (Brummbär / Sherman 105 / KV-2 / Churchill AVRE / Bishop) providing indirect fire from rear firing anchors; completely excluded from regular tank caps.\n• Turning OFF stops SPG spawns, releases AI crew, and cleans up AI-only SPGs (never despawns a player-occupied SPG). Updates live (~1s).",
            "AI自走砲の独立スイッチ（「AI戦車を有効化」や通常戦車上限とは別枠）：\n• 各陣営最大1両までAI自走砲を出撃させ後方陣地から曲射支援を行います。\n• オフにすると自動出撃を停止し、AI乗員を降車・AI専用自走砲を整理します（プレイヤー搭乗中の自走砲は削除しません）。約1秒反映。",
            "AI 자주포 독립 스위치('AI 전차 활성화' 및 일반 전차 상한과 별도):\n• 진영당 최대 1대의 AI 자주포가 후방 진지에서 곡사 화력 지원을 수행합니다.\n• 끄면 자주포 자동 스폰을 중단하고 AI 승무원을 해제하며 AI 전용 자주포를 정리합니다(플레이어 탑승 자주포는 유지). 약 1초 반영.",
            "Unabhängiger Schalter für KI-Selbstfahrlafetten (SPG, getrennt von KI-Panzern & Panzerlimits):\n• Max. 1 KI-SPG pro Fraktion für indirektes Feuer aus rückwärtigen Stellungen.\n• Aus stoppt SPG-Spawns, entlässt KI-Crews und entfernt reine KI-SPGs (niemals von Spielern besetzte). Wirkt live (~1 s).",
            "Interrupteur indépendant des canons automoteurs IA (séparé des chars IA et de leurs plafonds) :\n• Max 1 automoteur IA par camp en tir indirect depuis l'arrière.\n• Désactivé : arrête les spawns, libère l'équipage IA et nettoie les automoteurs IA seuls (jamais celui du joueur). Effet ~1 s.",
            "Независимый переключатель САУ ИИ (не зависит от танков ИИ и не входит в лимиты танков):\n• Макс. 1 САУ ИИ на сторону, ведёт навесной огонь с тыловых позиций.\n• Выкл.: останавливает спавн, высаживает экипаж ИИ и убирает САУ ИИ (не трогает САУ игрока). Действует ~1 с.");
        A("tipArmor",
            "开启 AI 坦克时，每方自动维持的常驻 AI 坦克数量（0–6 辆）。",
            "開啟 AI 坦克時，每方自動維持的常駐 AI 坦克數量（0–6 輛）。",
            "Number of active AI tanks maintained per team when AI Tanks are enabled (0–6).",
            "AI戦車有効時に各陣営が自動維持する戦車数（0〜6両）。",
            "AI 전차 활성화 시 진영별로 자동 유지되는 전차 수 (0~6대).",
            "Anzahl aktiver KI-Panzer pro Team bei aktivierten KI-Panzern (0–6).",
            "Nombre de chars IA maintenus par camp quand activé (0–6).",
            "Число активных танков ИИ на каждую сторону (0–6).");
        A("tipTankRange",
            "AI 坦克使用穿甲弹（AP）主动接战敌方坦克的最大距离（30–800 米，默认 300 米）。",
            "AI 坦克使用穿甲彈（AP）主動接戰敵方坦克的最大距離（30–800 公尺，預設 300 公尺）。",
            "Maximum range (meters) at which AI tanks engage enemy armor with AP shells (30–800m, default 300m).",
            "AI戦車がAP弾で敵戦車と交戦する最大距離（30〜800m、既定300m）。",
            "AI 전차가 AP탄으로 적 전차와 교전하는 최대 거리 (30~800m, 기본 300m).",
            "Maximale Kampfentfernung für KI-Panzer mit AP-Granaten (30–800 m, Standard 300 m).",
            "Portée max (m) d'engagement AP des chars IA contre les blindés (30–800 m, défaut 300 m).",
            "Макс. дистанция стрельбы ББ-снарядами танков ИИ по технике (30–800 м, по умолч. 300 м).");
        A("tipTankSpawnDist",
            "控制 AI 坦克在活跃战线据点后方多远处刷新与重新部署（150–600 米，默认 360 米；比旧版 160 米后移 +200 米，避免坦克在步兵贴脸处突兀刷出）。",
            "控制 AI 坦克在活躍戰線據點後方多遠處刷新與重新部署（150–600 公尺，預設 360 公尺；比舊版 160 公尺後移 +200 公尺，避免坦克在步兵貼臉處突兀刷出）。",
            "Controls how far behind the frontline active objective AI tanks spawn/redeploy (150–600m, default 360m — +200m further back than the old 160m).",
            "AI戦車が前線拠点の後方何mの位置にスポーン・再展開するかを設定します（150〜600m、既定360m＝旧160mより+200m後方）。",
            "AI 전차가 전선 거점 후방 얼마나 떨어진 거리에서 스폰·재배치될지 설정합니다 (150~600m, 기본 360m — 기존 160m 대비 +200m 후방).",
            "Steuert, wie weit hinter dem aktiven Front-Ziel KI-Panzer spawnen/verlegen (150–600 m, Std. 360 m — +200 m weiter hinten als 160 m).",
            "Contrôle à quelle distance derrière l'objectif actif les chars IA apparaissent/se redéploient (150–600 m, défaut 360 m, +200 m vs ancien 160 m).",
            "Задаёт, как далеко позади активной точки линии фронта появляются и передислоцируются танки ИИ (150–600 м, по умолч. 360 м — на +200 м дальше прежних 160 м).");
        A("tipArmorBalance",
            "装甲平衡导演：当一方坦克击杀分显著占优时，自动为劣势方刷出一辆反制重坦猎杀优势装甲。",
            "裝甲平衡導演：當一方坦克擊殺分顯著佔優時，自動為劣勢方刷出一輛反制重坦獵殺優勢裝甲。",
            "Armor Balance Director: automatically spawns a counter heavy tank for the underdog side when enemy armor dominates.",
            "装甲バランス監督：敵戦車が圧倒的に優勢な場合、劣勢側に対抗用の重戦車を自動出撃させます。",
            "기갑 밸런스 디렉터: 적 기갑이 압도적 우세일 때 열세 진영에 대응 중전차를 자동 투입합니다.",
            "Panzer-Balance-Direktor: Spawnt automatisch einen schweren Gegenpanzer für die unterlegene Seite.",
            "Directeur d'équilibre : fait apparaître un char lourd de contre-attaque si les blindés ennemis dominent.",
            "Баланс бронетехники: автоматически выпускает тяжёлый контр-танк проигрывающей стороне при доминировании врага.");
        A("tipBalanceScore",
            "装甲平衡触发阈值（3–12 分，默认 6）。数值越低越容易刷出反制重坦。",
            "裝甲平衡觸發閾值（3–12 分，預設 6）。數值越低越容易刷出反制重坦。",
            "Dominance score threshold (3–12, default 6) required before spawning a counter heavy tank.",
            "対抗重戦車が発動する優勢スコア閾値（3〜12、既定6）。低いほど早く発動します。",
            "대응 중전차 소환 발동 점수 임계치 (3~12, 기본 6). 낮을수록 빠르게 출격합니다.",
            "Schwellenwert (3–12, Standard 6) zum Auslösen des Gegenpanzers.",
            "Seuil de score (3–12, défaut 6) déclenchant le char lourd de riposte.",
            "Порог очков (3–12, по умолч. 6) для выпуска тяжёлого контр-танка.");
        A("tipFastSeat",
            "坦克、载具、火炮的上下车与站位切换耗时缩短至 <0.05 秒，单人开坦克极度丝滑。",
            "坦克、載具、火砲的上下車與站位切換耗時縮短至 <0.05 秒，單人開坦克極度絲滑。",
            "Reduces tank/vehicle/artillery seat switching and entry time to <0.05s for smooth solo tanking.",
            "戦車・車両・砲の座席切替と乗降を0.05秒未満に短縮し、ソロ戦車運用を快適にします。",
            "전차·차량·야포의 탑승 및 좌석 전환 시간을 0.05초 미만으로 단축합니다.",
            "Verkürzt Sitzwechsel und Einsteigen in Panzern/Fahrzeugen auf <0,05 Sek.",
            "Réduit le changement de siège en char/véhicule à <0,05 s pour jouer seul.",
            "Ускоряет смену мест и посадку в танки/артиллерию до <0,05 с для удобной игры в одиночку.");
        A("tipTankIgnoreArmor",
            "开启后双方 AI 坦克完全无视敌方坦克，专注装填高爆弹（HE）支援步兵推进与轰击据点；关闭时正常使用穿甲弹（AP）互相交战。局内修改约 1 秒实时生效。",
            "開啟後雙方 AI 坦克完全無視敵方坦克，專注裝填高爆彈（HE）支援步兵推進與轟擊據點；關閉時正常使用穿甲彈（AP）互相交戰。局內修改約 1 秒即時生效。",
            "When enabled, AI tanks on both sides completely ignore enemy tanks and focus on firing HE shells at infantry and strongpoints; when off, they duel enemy armor with AP shells normally. Updates live (~1s).",
            "有効にすると双方のAI戦車は敵戦車を無視し、HE弾での歩兵支援と拠点砲撃に専念します。オフ時は通常通りAP弾で戦車戦を行います（約1秒で即時反映）。",
            "활성화하면 양 진영 AI 전차가 적 전차를 무시하고 고폭탄(HE)으로 보병과 거점 타격에 집중합니다. 끄면 정상적으로 AP탄 전차전을 수행합니다(약 1초 내 실시간 반영).",
            "Aktiv: KI-Panzer beider Seiten ignorieren Feindpanzer komplett und bekämpfen nur Infanterie/Ziele mit HE-Granaten. Aus: normale AP-Panzerduelle. Wirkt live (~1 s).",
            "Activé : les chars IA ignorent les chars ennemis et tirent uniquement à l'obus HE sur l'infanterie. Désactivé : duels AP normaux. Effet en direct (~1 s).",
            "Если включено, танки ИИ обеих сторон игнорируют вражеские танки и бьют только ОФ-снарядами по пехоте; выкл. — обычные танковые бои ББ. Применяется сразу (~1 с).");
        A("tipTankTier",
            "筛选 AI 导演和装甲平衡刷出的坦克级别（自动适配雪地/沙漠迷彩，自动过滤无炮塔突击炮）：\n• 0 默认：常规刷中坦，装甲平衡刷重坦。\n• 1 仅轻坦 / 2 仅中坦 / 5 仅重坦：严格锁定单一级别。\n• 3 中坦以下：轻坦+中坦随机，平衡封顶中坦。\n• 4 中坦+重坦 / 6 全级别混编：混合出击。\n局内修改约 1 秒生效于后续新刷 AI 坦克，不影响手动刷车。",
            "篩選 AI 導演與裝甲平衡刷出的坦克級別（自動適配雪地/沙漠迷彩）：\n• 0 預設：常規刷中坦，裝甲平衡刷重坦。\n• 1 僅輕坦 / 2 僅中坦 / 5 僅重坦：嚴格鎖定單一級別。\n• 3 中坦以下：輕坦+中坦隨機，平衡封頂中坦。\n• 4 中坦+重坦 / 6 全級別混編：混合出擊。\n局內修改對後續新刷 AI 坦克生效，不影響手動刷車。",
            "Filters which tank classes the AI Director and Armor Balance spawn (auto-matches winter/desert camo):\n• 0 Default: Mediums normally, Heavies for Armor Balance.\n• 1 Light Only / 2 Medium Only / 5 Heavy Only: strictly locked.\n• 3 Light + Medium: random light/medium, balance capped at medium.\n• 4 Medium + Heavy / 6 All Mixed: mixed classes.\nApplies live (~1s) to subsequent AI spawns; manual spawner is unaffected.",
            "AIディレクターと装甲バランスが出撃させる戦車クラスを指定します（冬/砂漠迷彩は自動適用）：\n• 0 既定：通常は中戦車、バランス時は重戦車。\n• 1 軽のみ / 2 中のみ / 5 重のみ：単一クラスに固定。\n• 3 中戦車以下：軽＋中ランダム（重戦車なし）。\n• 4 中＋重 / 6 全混成：混成出撃。\n以降のAIスポーンに即時反映（手動スポーンには影響しません）。",
            "AI 디렉터 및 기갑 밸런스가 투입할 전차 등급을 필터링합니다 (동계/사막 위장 자동 적용):\n• 0 기본: 기본 중형, 밸런스 시 중전차.\n• 1 경전차만 / 2 중형만 / 5 중전차만: 단일 등급 고정.\n• 3 중형 이하: 경+중형 혼합 (중전차 제외).\n• 4 중형+중전차 / 6 전 등급 혼성.\n이후 새로 소환되는 AI 전차에 실시간 반영됩니다.",
            "Filtert die Panzerklassen für KI-Direktor & Balance (Tarnung automatisch):\n• 0 Standard: Mittel normal, Schwer für Balance.\n• 1 Nur Leicht / 2 Nur Mittel / 5 Nur Schwer.\n• 3 Leicht+Mittel (ohne Schwer) / 4 Mittel+Schwer / 6 Alle.\nWirkt live auf neue KI-Spawns; manueller Spawner bleibt frei.",
            "Filtre les classes de chars générées par le Directeur IA et l'Équilibre :\n• 0 Défaut : Moyens + Lourds en équilibrage.\n• 1 Légers / 2 Moyens / 5 Lourds seuls.\n• 3 Léger+Moyen (sans lourd) / 4 Moyen+Lourd / 6 Tous mixtes.\nS'applique aux prochains spawns IA sans limiter le spawn manuel.",
            "Фильтр классов танков ИИ-директора и баланса (камуфляж подбирается автоматически):\n• 0 Стандарт: средние, баланс — тяжёлые.\n• 1 Только лёгкие / 2 Только средние / 5 Только тяжёлые.\n• 3 Лёгкие+Средние (без тяж.) / 4 Средние+Тяжёлые / 6 Все классы.\nДействует на новые спавны ИИ, не ограничивает ручной спавн.");
        A("tipTankRespawnSec",
            "某方 AI 坦克被击毁后，AI 导演补刷下一辆坦克前的冷却等待秒数（15–600 秒，默认 120 秒）。开局首批坦克快速出动，仅战损后执行此冷却，确保打掉敌坦后拥有清晰的装甲优势窗口。",
            "某方 AI 坦克被擊毀後，AI 導演補刷下一輛坦克前的冷卻等待秒數（15–600 秒，預設 120 秒）。開局首批坦克快速出動，僅戰損後執行此冷卻，確保打掉敵坦後擁有裝甲優勢窗口。",
            "Cooldown in seconds (15–600s, default 120s) before the AI Director spawns a replacement after a team's tank is destroyed. Initial match tanks deploy quickly; cooldown applies after combat losses to preserve armor advantage windows.",
            "AI戦車が撃破されてから次の補充戦車が出撃するまでのクールダウン秒数（15〜600秒、既定120秒）。開幕の初期戦車は素早く出撃し、撃破後の補充にのみ適用されます。",
            "AI 전차가 파괴된 뒤 AI 디렉터가 보충 전차를 투입하기까지의 대기 시간(15~600초, 기본 120초). 경기 시작 초기 투입은 빠르게 진행되며 손실 후에만 적용됩니다.",
            "Wartezeit in Sekunden (15–600 s, Std. 120 s) nach Verlust eines Panzers, bevor der KI-Direktor Ersatz spawnt. Startpanzer rücken sofort aus.",
            "Temps d'attente en secondes (15–600 s, défaut 120 s) après destruction d'un char avant qu'un remplaçant IA n'apparaisse. Les chars initiaux déploient rapidement.",
            "Задержка в секундах (15–600 с, по умолч. 120 с) перед заменой уничтоженного танка ИИ. Стартовые танки выходят быстро; кулдаун действует после потерь в бою.");
        A("tipMaxTanksPerTeam",
            "单方阵营场上允许同时存活的坦克上限（0–8 辆，默认 2 辆）。计入该方所有存活坦克（自动+平衡+手动），AI 导演与装甲平衡均严格受此上限约束；玩家手动刷车不受阻拦。",
            "單方陣營場上允許同時存活的坦克上限（0–8 輛，預設 2 輛）。計入該方所有存活坦克（自動+平衡+手動），AI 導演與裝甲平衡均嚴格受此上限約束；玩家手動刷車不受阻攔。",
            "Maximum live tanks allowed per side simultaneously (0–8, default 2). Counts all live tanks (auto + balance + manual) and strictly caps both AI Director and Armor Balance; manual spawns are never blocked.",
            "各陣営で同時に生存できる戦車の最大数（0〜8両、既定2両）。自動・バランス・手動の全生存戦車を含めてカウントし、AIの過剰スポーンを防ぎます（手動スポーン自体は制限しません）。",
            "한 진영당 전장에 동시에 존재할 수 있는 최대 전차 수(0~8대, 기본 2대). 자동·밸런스·수동 전차를 모두 집계하여 AI 투입을 제한합니다(수동 소환은 막히지 않음).",
            "Maximale gleichzeitige Panzer pro Seite (0–8, Std. 2). Zählt alle lebenden Panzer (Auto + Balance + Manuell) und begrenzt KI-Spawns; manuelles Spawnen bleibt frei.",
            "Nombre maximal de chars actifs par camp (0–8, défaut 2). Compte tous les chars vivants et limite le Directeur IA et l'Équilibre ; le spawn manuel reste libre.",
            "Максимум живых танков на одну сторону (0–8, по умолч. 2). Учитывает все танки (авто + баланс + ручные) и ограничивает ИИ-директор; ручной спавн не блокируется.");
        A("tipMaxTanksGlobal",
            "全图双方同时存活坦克总数硬上限（0–12 辆，默认 4 辆）。达到上限时 AI 导演与装甲平衡暂停补刷，防止战场坦克过多拖慢帧率；玩家手动刷车不受阻拦。",
            "全圖雙方同時存活坦克總數硬上限（0–12 輛，預設 4 輛）。達到上限時 AI 導演與裝甲平衡暫停補刷，防止戰場坦克過多拖慢幀率；玩家手動刷車不受阻攔。",
            "Hard global cap on total simultaneous live tanks across both sides (0–12, default 4). AI Director and Armor Balance pause spawning at this cap to keep gameplay balanced and smooth; manual spawns are never blocked.",
            "マップ全体で両陣営合わせて同時に生存できる戦車の総数上限（0〜12両、既定4両）。上限到達時はAI補充を停止します（手動スポーンは制限しません）。",
            "맵 전체에서 양 진영 합산 동시에 존재할 수 있는 최대 전차 수(0~12대, 기본 4대). 상한 도달 시 AI 투입을 일시 중단합니다(수동 소환은 제한 없음).",
            "Globales Gesamtlimit gleichzeitiger Panzer beider Seiten (0–12, Std. 4). Bei Erreichen pausiert der KI-Direktor; manuelles Spawnen bleibt frei.",
            "Plafond global de chars actifs sur la carte pour les deux camps (0–12, défaut 4). Le Directeur IA se met en pause au plafond ; le spawn manuel reste libre.",
            "Общий лимит одновременно живых танков на карте для обеих сторон (0–12, по умолч. 4). При достижении лимита ИИ-директор ждёт; ручной спавн не блокируется.");
        A("tipClearTanks",
            "一键清除当前战场上所有存活的坦克（含双方 AI 坦克与手动刷出的坦克；若玩家正坐在坦克内会先安全下车）。\n不会关闭「启用 AI 坦克」，也不会影响后续自动刷新或装甲平衡补刷坦克。",
            "一鍵清除目前戰場上所有存活的坦克（含雙方 AI 坦克與手動刷出的坦克；若玩家正坐在坦克內會先安全下車）。\n不會關閉「啟用 AI 坦克」，也不會影響後續自動刷新或裝甲平衡補刷坦克。",
            "Clears all currently active tanks on the battlefield (both teams' AI & manually spawned tanks; safely exits you first if seated inside one).\nDoes NOT disable 'Enable AI Tanks' and does NOT affect future automatic or Armor Balance tank spawns.",
            "戦場に出現中のすべての戦車を一括削除します（両陣営のAI戦車・手動スポーン戦車を含む。プレイヤー搭乗中は先に安全降車）。\n「AI戦車を有効化」はオフにせず、その後の自動スポーンにも影響しません。",
            "현재 전장에 활성화된 모든 전차를 일괄 삭제합니다 (양 진영 AI·수동 전차 포함, 플레이어 탑승 시 먼저 안전 하차).\n'AI 전차 활성화'를 끄지 않으며 이후 자동/밸런스 전차 스폰에 영향을 주지 않습니다.",
            "Entfernt alle aktuell aktiven Panzer auf dem Schlachtfeld (KI- & manuelle Panzer beider Seiten; steigt sicher aus, falls du in einem sitzt).\nDeaktiviert 'KI-Panzer aktivieren' NICHT und beeinträchtigt künftige Auto-Spawns nicht.",
            "Supprime tous les chars actuellement actifs sur le champ de bataille (chars IA et manuels des deux camps ; vous fait descendre en sécurité si vous êtes dedans).\nNe désactive PAS « Activer les chars IA » et n'affecte pas les apparitions automatiques futures.",
            "Удаляет все активные танки на карте (ИИ и ручные обеих сторон; если игрок внутри — сначала безопасно высаживает).\nНЕ отключает «Включить танки ИИ» и не мешает дальнейшему автоспавну танков.");
        A("tipAICommander",
            "启用 AI 指挥官导演，自动在战场呼叫轰炸、扫射与炮击支援；若玩家切换为指挥官，AI 会立即让出己方指挥权。",
            "啟用 AI 指揮官導演，自動在戰場呼叫轟炸、掃射與砲擊支援；若玩家切換為指揮官，AI 會立即讓出己方指揮權。",
            "Enables AI Commander Director to call bombing runs, strafes, and artillery. Immediately yields control to you if you take the Commander role.",
            "AI指揮官を有効にし、爆撃・機銃掃射・砲撃を自動要請します。プレイヤーが指揮官に就くと即座に権限を譲ります。",
            "AI 지휘관 디렉터를 활성화하여 폭격·소사·포격을 자동 호출합니다. 플레이어가 지휘관이 되면 즉시 권한을 넘깁니다.",
            "Aktiviert den KI-Kommandanten für Luft- und Artillerieschläge. Gibt die Kontrolle sofort ab, sobald du Kommandant wirst.",
            "Active le Commandant IA pour les frappes aériennes et l'artillerie. Vous cède immédiatement le contrôle si vous prenez le rôle.",
            "Включает ИИ-командира для вызова ударов. Мгновенно передаёт управление вам, если вы займёте роль командира.");
        A("tipAllowBomb",
            "允许 AI 指挥官呼叫地毯式轰炸（Bombing Run），覆盖敌方步兵集群与据点。",
            "允許 AI 指揮官呼叫地毯式轟炸（Bombing Run），覆蓋敵方步兵集群與據點。",
            "Allow AI Commander to call Bombing Runs against enemy infantry clusters and strongpoints.",
            "AI指揮官による絨毯爆撃（Bombing Run）の要請を許可します。",
            "AI 지휘관의 융단 폭격(Bombing Run) 호출을 허용합니다.",
            "Erlaubt dem KI-Kommandanten Flächenbombardements (Bombing Run).",
            "Autorise le Commandant IA à lancer des bombardements en tapis (Bombing Run).",
            "Разрешить ИИ-командиру вызывать ковровую бомбардировку (Bombing Run).");
        A("tipAllowPrecision",
            "允许 AI 指挥官呼叫精确俯冲轰炸（Precision Strike），重点打击敌方坦克与密集目标。",
            "允許 AI 指揮官呼叫精確俯衝轟炸（Precision Strike），重點打擊敵方坦克與密集目標。",
            "Allow AI Commander to call Precision Strikes targeting enemy tanks and dense clusters.",
            "AI指揮官による精密爆撃（Precision Strike）を許可します（敵戦車や密集目標を狙います）。",
            "AI 지휘관의 정밀 타격(Precision Strike) 호출을 허용합니다(적 전차 및 밀집 목표 타격).",
            "Erlaubt dem KI-Kommandanten Präzisionsschläge (Precision Strike) gegen feindliche Panzer und Ansammlungen.",
            "Autorise le Commandant IA à lancer des frappes de précision (Precision Strike) sur les chars et groupes ennemis.",
            "Разрешить ИИ-командиру вызывать точечный удар (Precision Strike) по вражеским танкам и скоплениям.");
        A("tipAllowStrafe",
            "允许 AI 指挥官呼叫战斗机低空扫射（Strafing Run）。",
            "允許 AI 指揮官呼叫戰鬥機低空掃射（Strafing Run）。",
            "Allow AI Commander to call Strafing Runs.",
            "AI指揮官による機銃掃射の要請を許可します。",
            "AI 지휘관의 기총 소사 호출을 허용합니다.",
            "Erlaubt dem KI-Kommandanten Tieffliegerangriffe.",
            "Autorise le Commandant IA à lancer des mitraillages aériens.",
            "Разрешить ИИ-командиру вызывать штурмовку истребителями.");
        A("tipAllowArty",
            "允许 AI 指挥官呼叫喀秋莎火箭炮或火炮齐射支援。",
            "允許 AI 指揮官呼叫喀秋莎火箭砲或火砲齊射支援。",
            "Allow AI Commander to call Artillery Barrages / Katyusha strikes.",
            "AI指揮官による砲撃・カチューシャ支援の要請を許可します。",
            "AI 지휘관의 포격 / 카튜샤 지원을 허용합니다.",
            "Erlaubt dem KI-Kommandanten Artillerie- und Katjuscha-Schläge.",
            "Autorise le Commandant IA à lancer barrages d'artillerie et Katiouchas.",
            "Разрешить ИИ-командиру вызывать артобстрел / Катюшу.");
        A("tipBombCd",
            "AI 指挥官地毯式轰炸（Bombing Run）冷却秒数（0–1200）。设为 0 表示沿用原版冷却（约 600 秒）；不影响玩家自己的 1 秒沙盒冷却。",
            "AI 指揮官地毯式轟炸（Bombing Run）冷卻秒數（0–1200）。設為 0 表示沿用原版冷卻（約 600 秒）；不影響玩家自己的 1 秒沙盒冷卻。",
            "Cooldown in seconds for AI Commander Bombing Runs (0–1200; 0 = vanilla ~600s). Does not affect the player's own sandbox cooldown.",
            "AI指揮官の絨毯爆撃クールダウン秒数（0〜1200、0＝バニラ標準約600秒）。プレイヤー自身のCDには影響しません。",
            "AI 지휘관 융단 폭격 쿨다운(초, 0~1200, 0=기본 약 600초). 플레이어 본인의 쿨다운에는 영향 없음.",
            "Abklingzeit für KI-Bombardements in Sek. (0–1200; 0 = Standard ~600 s). Betrifft nicht den Spieler.",
            "Temps de recharge des bombardements IA en s (0–1200 ; 0 = vanilla ~600 s). N'affecte pas le joueur.",
            "Перезарядка ковровой бомбардировки ИИ в сек. (0–1200; 0 = стандарт ~600 с). Не влияет на игрока.");
        A("tipPrecisionCd",
            "AI 指挥官精确俯冲轰炸（Precision Strike）冷却秒数（0–1200）。设为 0 表示沿用原版冷却（约 1200 秒）；不影响玩家自己的 1 秒沙盒冷却。",
            "AI 指揮官精確俯衝轟炸（Precision Strike）冷卻秒數（0–1200）。設為 0 表示沿用原版冷卻（約 1200 秒）；不影響玩家自己的 1 秒沙盒冷卻。",
            "Cooldown in seconds for AI Commander Precision Strikes (0–1200; 0 = vanilla ~1200s). Does not affect the player's own sandbox cooldown.",
            "AI指揮官の精密爆撃クールダウン秒数（0〜1200、0＝バニラ標準約1200秒）。プレイヤー自身のCDには影響しません。",
            "AI 지휘관 정밀 타격 쿨다운(초, 0~1200, 0=기본 약 1200초). 플레이어 본인의 쿨다운에는 영향 없음.",
            "Abklingzeit für KI-Präzisionsschläge in Sek. (0–1200; 0 = Standard ~1200 s). Betrifft nicht den Spieler.",
            "Temps de recharge des frappes de précision IA en s (0–1200 ; 0 = vanilla ~1200 s). N'affecte pas le joueur.",
            "Перезарядка точечного удара ИИ в сек. (0–1200; 0 = стандарт ~1200 с). Не влияет на игрока.");
        A("tipStrafeCd",
            "AI 指挥官扫射技能冷却秒数（0–1200）。设为 0 表示沿用原版冷却（约 240 秒）。",
            "AI 指揮官掃射技能冷卻秒數（0–1200）。設為 0 表示沿用原版冷卻（約 240 秒）。",
            "Cooldown in seconds for AI Commander strafing runs (0 = vanilla ~240s).",
            "AI指揮官の機銃掃射クールダウン秒数（0＝バニラ標準約240秒）。",
            "AI 지휘관 기총 소사 쿨다운(초, 0=기본 약 240초).",
            "Abklingzeit für KI-Tiefflieger in Sek. (0 = Standard ~240 s).",
            "Temps de recharge des mitraillages IA en s (0 = vanilla ~240 s).",
            "Перезарядка штурмовки ИИ в сек. (0 = стандарт ~240 с).");
        A("tipArtyCd",
            "AI 指挥官炮击 / 喀秋莎冷却秒数（0–1200）。设为 0 表示沿用原版冷却。",
            "AI 指揮官砲擊 / 喀秋莎冷卻秒數（0–1200）。設為 0 表示沿用原版冷卻。",
            "Cooldown in seconds for AI Commander artillery/Katyusha strikes (0 = vanilla).",
            "AI指揮官の砲撃・カチューシャのクールダウン秒数（0＝バニラ標準）。",
            "AI 지휘관 포격/카튜샤 쿨다운(초, 0=기본).",
            "Abklingzeit für KI-Artillerie in Sek. (0 = Standard).",
            "Temps de recharge de l'artillerie IA en s (0 = vanilla).",
            "Перезарядка артиллерии ИИ в сек. (0 = стандарт).");
        A("tipCmdFreq",
            "AI 指挥官评估与呼叫全局频率倍率（25%–300%，默认 100%）。\n200% = 呼叫频率翻倍、等待间隔减半；50% = 频率减半。",
            "AI 指揮官評估與呼叫全域頻率倍率（25%–300%，預設 100%）。\n200% = 呼叫頻率翻倍、等待間隔減半；50% = 頻率減半。",
            "Global AI Commander strike frequency multiplier (25%–300%, default 100%).\n200% = twice as frequent / half wait; 50% = half as frequent.",
            "AI指揮官の支援要請頻度倍率（25%〜300%、既定100%）。\n200%で頻度2倍・待機半減、50%で半減。",
            "AI 지휘관 전체 지원 호출 빈도 배율 (25%~300%, 기본 100%).\n200% = 빈도 2배 / 대기 절반, 50% = 절반.",
            "Globale Einsatzfrequenz des KI-Kommandanten (25%–300%, Std. 100%).\n200% = doppelt so oft; 50% = halb so oft.",
            "Fréquence globale des frappes du Commandant IA (25%–300%, défaut 100%).\n200% = 2x plus fréquent ; 50% = 2x moins.",
            "Общая частота ударов ИИ-командира (25%–300%, по умолч. 100%).\n200% = вдвое чаще; 50% = вдвое реже.");
        A("tipCmdMaxStrikes",
            "设置指挥官可同时激活的轰炸、炮击/喀秋莎与精确打击（含扫射）最大并发数量（1–50，默认 5，原版仅限 1 个；局内修改约 1 秒即时生效）。\n解除引擎同类型打击并发上限后，玩家指挥官与 AI 指挥官均可同时呼叫多次地毯轰炸、火炮/喀秋莎或精确俯冲轰炸叠加覆盖目标。",
            "設定指揮官可同時啟用的轟炸、砲擊/喀秋莎與精確打擊（含掃射）最大並發數量（1–50，預設 5，原版僅限 1 個；局內修改約 1 秒即時生效）。\n解除引擎同類型打擊並發上限後，玩家指揮官與 AI 指揮官均可同時呼叫多次地毯轟炸、火砲/喀秋莎或精確俯衝轟炸疊加覆蓋目標。",
            "Sets the maximum number of concurrent Commander strikes allowed at once — Bombing Runs, Artillery/Katyusha Barrages, Precision Strikes, and Strafing Runs (1–50, default 5; vanilla caps at 1; updates live in ~1s).\nApplies to both the human Commander and AI Commander so multiple overlapping strikes can be active simultaneously.",
            "指揮官が同時に発動できる絨毯爆撃・砲撃/カチューシャ・精密爆撃（機銃掃射含む）の最大同時数を設定します（1〜50、既定5、標準は1、試合中約1秒で即時反映）。\nプレイヤー指揮官とAI指揮官の双方に適用され、複数回の支援攻撃を同時に重ねて要請できます。",
            "지휘관이 동시에 활성화할 수 있는 융단 폭격·포격/카튜샤·정밀 타격(기총 소사 포함)의 최대 동시 횟수를 설정합니다 (1~50, 기본 5, 원판 1; 게임 중 약 1초 내 실시간 반영).\n플레이어 지휘관과 AI 지휘관 모두에 적용되어 여러 타격을 동시에 중첩 호출할 수 있습니다.",
            "Legt die maximale Anzahl gleichzeitig aktiver Kommandanten-Schläge fest — Bombardement, Artillerie/Katjuscha, Präzisionsschlag & Tiefflieger (1–50, Std. 5, Standard 1; wirkt live in ~1 s).\nGilt für Spieler- und KI-Kommandanten für überlappende Großangriffe.",
            "Définit le nombre maximal de frappes du Commandant actives simultanément — Bombardement, Artillerie/Katioucha, Frappe de précision et Mitraillage (1–50, défaut 5, vanilla 1 ; effet en direct ~1 s).\nS'applique au Commandant joueur et au Commandant IA pour cumuler plusieurs frappes.",
            "Задаёт максимум одновременных ударов командира — ковровых бомбёжек, артобстрелов/Катюш, точечных ударов и штурмовок (1–50, по умолч. 5, стандарт 1; действует в бою за ~1 с).\nРаботает и для игрока-командира, и для ИИ-командира, позволяя накладывать удары одновременно.");
        A("tipGod",
            "玩家无敌：免疫枪弹、爆炸与跌落伤害，适合单人体验、观战或测试战场。",
            "玩家無敵：免疫槍彈、爆炸與跌落傷害，適合單人體驗、觀戰或測試戰場。",
            "Player God Mode: immune to bullets, explosions, and fall damage.",
            "無敵モード：銃弾・爆発・落下ダメージをすべて無効化します。",
            "플레이어 무적: 총탄·폭발·낙하 피해를 모두 무시합니다.",
            "Gottmodus: Immun gegen Kugeln, Explosionen und Fallschaden.",
            "Invincibilité : immunisé contre balles, explosions et chutes.",
            "Бессмертие: иммунитет к пулям, взрывам и урону от падения.");
        A("tipPlayerTankGod",
            "开启后，只要玩家正坐在坦克、自行火炮或装甲侦察车的任意车位（驾驶/炮手/车长），该载具立即免疫一切车体、模块与乘员伤害；普通卡车/吉普与纯 AI 或空载坦克仍正常受击。局内修改约 1 秒生效。",
            "開啟後，只要玩家正坐在坦克、自行火砲或裝甲偵察車的任意車位（駕駛/砲手/車長），該載具立即免疫一切車體、模組與乘員傷害；普通卡車/吉普與純 AI 或空載坦克仍正常受擊。局內修改約 1 秒生效。",
            "While enabled, any tank, SPG, or recon armored car occupied by the human player (in any seat) is completely invincible against hull, component, and crew damage; soft-skin trucks/jeeps and AI-only/empty tanks remain vulnerable. Updates live (~1s).",
            "有効時、プレイヤーが搭乗中の戦車・自走砲・装甲偵察車（どの座席でも）は車体・モジュール・乗員ダメージを完全に無効化します。非装甲トラック・ジープやAI専用・無人戦車は対象外。試合中約1秒反映。",
            "활성화 시 플레이어가 탑승 중인 전차·자주포·장갑 정찰차(어느 좌석이든)는 차체·부품·승무원 피해를 완전히 면역합니다. 일반 트럭/지프와 AI 전용·빈 전차는 정상 피격됩니다. 게임 중 약 1초 반영.",
            "Aktiv: jeder vom Spieler besetzte Panzer, jede SPG oder jeder Spähpanzer (beliebiger Sitz) ist gegen Rumpf-, Modul- und Crewschaden unverwundbar; LKW/Jeeps und KI-/leere Panzer bleiben verwundbar. Wirkt live (~1 s).",
            "Activé : tout char, automoteur ou blindé de reco occupé par le joueur (tout siège) est immunisé contre les dégâts de coque, modules et équipage ; camions/jeeps et chars IA/vides restent vulnérables. Effet ~1 s.",
            "Если включено, любой танк, САУ или бронеавтомобиль с игроком (на любом месте) неуязвим для урона по корпусу, модулям и экипажу; грузовики/джипы и танки без игрока уязвимы. Действует ~1 с.");
        A("tipHitSound",
            "命中敌人或爆头时播放原版清脆中弹音效反馈。",
            "命中敵人或爆頭時播放原版清脆中彈音效回饋。",
            "Plays authentic native HLL bullet hit and headshot audio feedback.",
            "敵命中時やヘッドショット時にオリジナルのヒット音を再生します。",
            "적 명중 및 헤드샷 시 원판 피격 효과음을 재생합니다.",
            "Spielt originale Treffer- und Kopfschuss-Sounds ab.",
            "Joue le son natif d'impact et de tir à la tête.",
            "Воспроизводит оригинальный звук попадания и хэдшота.");
        A("tipSpeed",
            "仅调整玩家本人的移动与冲刺速度（50%–300%，默认 100%），不影响 AI 移速。",
            "僅調整玩家本人的移動與衝刺速度（50%–300%，預設 100%），不影響 AI 移速。",
            "Scales ONLY the human player's walk/sprint speed (50%–300%, default 100%); AI speed is unaffected.",
            "プレイヤー本人の移動・スプリント速度のみを変更します（50%〜300%）。AI速度は変わりません。",
            "플레이어 본인의 이동·질주 속도만 조절합니다 (50%~300%). AI 속도에는 영향 없음.",
            "Skaliert nur die Lauf-/Sprintgeschwindigkeit des Spielers (50%–300%).",
            "Modifie uniquement la vitesse du joueur humain (50%–300%).",
            "Меняет скорость ходьбы и бега только игрока (50%–300%), не влияет на ИИ.");
        A("tipAmmo",
            "玩家武器弹药规则：有限弹药 / 无限后备弹药（需正常换弹）/ 无限弹匣（免换弹）。",
            "玩家武器彈藥規則：有限彈藥 / 無限後備彈藥（需正常換彈）/ 無限彈匣（免換彈）。",
            "Player weapon ammo mode: Finite, Infinite Reserve (normal reload), or Infinite Magazine (no reload).",
            "プレイヤー武器の弾薬設定：有限 / 無限予備（通常リロード）/ 無限マガジン。",
            "플레이어 무기 탄약 규칙: 유한 / 무한 예비(정상 재장전) / 무한 탄창.",
            "Munitionsregel für Spielerwaffen: Begrenzt, Unendl. Reserve oder Unendl. Magazin.",
            "Règle de munitions du joueur : Limitées, Réserve infinie ou Chargeur infini.",
            "Боезапас игрока: ограниченный, беск. резерв с перезарядкой или беск. магазин.");
        A("tipTankAmmo",
            "控制玩家所乘坦克、自行火炮与装甲侦察车主炮的炮弹弹药规则（不影响同轴机枪与 AI 坦克弹药；局内修改约 1 秒生效）：\n• 默认（有限炮弹）：遵循原版备弹量与正常换弹。\n• 后备弹药无限（需换弹）：主炮各弹种后备弹药自动补满，保留真实换弹流程。\n• 无限弹药（免换弹）：主炮免换弹持续射击，保留原版开炮间隔与特效。",
            "控制玩家所乘坦克、自行火砲與裝甲偵察車主砲的砲彈彈藥規則（不影響同軸機槍與 AI 坦克彈藥；局內修改約 1 秒生效）：\n• 預設（有限砲彈）：遵循原版備彈量與正常換彈。\n• 後備彈藥無限（需換彈）：主砲各彈種後備彈藥自動補滿，保留真實換彈流程。\n• 無限彈藥（免換彈）：主砲免換彈持續射擊，保留原版開砲間隔與特效。",
            "Controls main-cannon shell ammo rules for player-occupied tanks, SPGs, and recon armored cars (coaxial MGs and AI tank ammo remain untouched; updates live ~1s):\n• Default (Finite Shells): vanilla ammo reserve and reload cycle.\n• Infinite Reserve (Must Reload): tops up reserve shells while keeping authentic reload animations.\n• Infinite Ammo (No Reload): skips cannon reloads while preserving native firing cadence and FX.",
            "プレイヤー搭乗中の戦車・自走砲・偵察装甲車の主砲弾ルールを設定します（同軸機銃・AI戦車弾薬は対象外、約1秒反映）：\n• 標準（有限砲弾）：バニラ準拠の弾数と装填。\n• 予備弾無限（要装填）：予備砲弾を常時補充しつつ通常装填を維持。\n• 無限弾薬（装填不要）：装填なしで連射可能（本来の発射間隔・演出は維持）。",
            "플레이어가 탑승한 전차·자주포·정찰 장갑차 주포의 포탄 규칙을 제어합니다 (동축 기관총 및 AI 전차 탄약은 유지, 약 1초 반영):\n• 기본 (유한 포탄): 원판 탄약 수와 정상 재장전.\n• 예비 탄약 무한 (재장전 필요): 예비 포탄을 자동 보충하며 실제 재장전 유지.\n• 무한 탄약 (재장전 없음): 재장전 없이 사격 가능(고유 발사 간격·연출 유지).",
            "Regelt die Hauptgeschütz-Munition für vom Spieler besetzte Panzer, SPGs & Spähpanzer (Koax-MG & KI-Panzer bleiben unverändert; live ~1 s):\n• Standard: begrenzte Munition & Nachladen.\n• Unendl. Reserve: volle Reserve mit echtem Nachladen.\n• Unendl. Munition: kein Nachladen bei normaler Feuerrate.",
            "Règle les obus du canon principal pour les chars, automoteurs et blindés reco occupés par le joueur (MG coaxiale et chars IA inchangés ; effet ~1 s) :\n• Défaut : obus limités vanilla.\n• Réserve infinie : réserve rechargée avec vrai rechargement.\n• Munitions infinies : sans rechargement tout en gardant la cadence.",
            "Правила снарядов главного орудия танков, САУ и бронеавтомобилей игрока (спаренный пулемёт и танки ИИ не затронуты; действует ~1 с):\n• По умолч.: стандартный боезапас.\n• Беск. резерв: пополнение резерва с обычной перезарядкой.\n• Беск. снаряды: без перезарядки с сохранением темпа стрельбы.");
        A("tipFreeRoles",
            "任意小队不限兵种人数限制，且全兵种均可自由上下坦克、侦察车与火炮。",
            "任意小隊不限兵種人數限制，且全兵種均可自由上下坦克、偵察車與火砲。",
            "Removes per-squad role limits and lets any infantry role enter/operate tanks, vehicles, and artillery.",
            "分隊ごとの兵科制限を解除し、全兵科で戦車・車両・砲を自由に操作可能にします。",
            "분대별 병과 인원 제한을 해제하고 모든 병과가 전차·차량·야포에 자유롭게 탑승할 수 있습니다.",
            "Hebt Rollenlimits im Trupp auf und erlaubt jeder Rolle das Betreten von Panzern & Geschützen.",
            "Supprime les limites de rôle et permet à tout soldat de piloter chars et artillerie.",
            "Снимает лимит ролей в отряде и позволяет любой роли управлять танками и артиллерией.");
        A("tipFreeTeamSwitch",
            "取消部署界面与服务端的切换团队限制（无 15 分钟冷却、无人数上限与自动平衡锁定），玩家随时可在两个阵营间自由切换，且友军人数与小地图标识自动同步。局内修改约 1 秒生效。",
            "取消部署介面與伺服端的切換團隊限制（無 15 分鐘冷卻、無人數上限與自動平衡鎖定），玩家隨時可在兩個陣營間自由切換，且友軍人數與小地圖標記自動同步。局內修改約 1 秒生效。",
            "Removes all team-switch restrictions (no 15-min cooldown, no team-full or auto-balance lock). Switch freely between Team 1 & Team 2 anytime on the deploy screen; friendly budgets and markers refresh automatically. Updates live (~1s).",
            "展開画面およびサーバー側のチーム切替制限（クールダウン・人数差・自動バランスロック）を完全解除し、いつでも自由に陣営移動できます。試合中約1秒反映。",
            "배치 화면과 서버의 팀 전환 제한(쿨다운·인원 제한·자동 밸런스 잠금)을 해제해 언제든 자유롭게 진영을 바꿀 수 있습니다. 게임 중 약 1초 반영.",
            "Entfernt alle Teamwechsel-Sperren (kein Cooldown, kein Balance- oder Voll-Limit). Wechsle jederzeit frei zwischen beiden Seiten. Wirkt live (~1 s).",
            "Supprime toutes les restrictions de changement d'équipe (aucun délai ni verrou d'équilibre). Changez de camp librement à tout moment. Effet ~1 s.",
            "Снимает все ограничения на смену команды (без отката, баланса и лимита). Свободно меняйте сторону в любое время. Действует ~1 с.");
        A("tipInstantFreeBuild",
            "玩家建造与升级全部工事和驻军点（GR、资源节点、铁丝网、路障、掩体、地堡、修理站、反坦克炮等）均不消耗任何补给（无需附近补给箱），锤子 1 下约 0.15 秒极速完工，且解除单人与全队建造数量上限（含 GR 8 个上限）及同类间距限制。关闭后恢复原版规则。",
            "玩家建造與升級全部工事和駐軍點（GR、資源節點、鐵絲網、路障、掩體、地堡、修理站、反戰車砲等）均不消耗任何補給（無需附近補給箱），錘子 1 下約 0.15 秒極速完工，且解除單人與全隊建造數量上限（含 GR 8 個上限）及同類間距限制。關閉後恢復原版規則。",
            "Player structures & Garrisons (GRs, Nodes, Barbed Wire, Barricades, Bunkers, Repair Stations, AT Guns) cost 0 supplies (no nearby supplies needed), build/upgrade in a single ~0.15s hammer swing, and remove all per-player, per-team (incl. 8-GR cap), and same-structure spacing limits. Uncheck to restore vanilla rules.",
            "プレイヤーの建築・アップグレード（GR・ノード・有刺鉄線・バリケード・バンカー・修理場・対戦車砲等）が補給消費0・ハンマー1振（約0.15秒）で完了し、設置数上限（GR上限8含む）と間隔制限をすべて解除します。オフで標準復元。",
            "플레이어의 모든 건설·업그레이드(GR·노드·철조망·바리케이드·벙커·수리소·대전차포 등)가 보급 0소모, 망치 1회(~0.15초) 즉시 완성되며 개인·팀 건설 상한(GR 8개 포함)과 거리 제한을 모두 해제합니다. 해제 시 원판 복원.",
            "Spieler-Bauwerke & Garnisonen (GRs, Knoten, Stacheldraht, Barrikaden, Bunker, Rep.-Stationen, PAK) kosten 0 Vorräte, bauen/upgraden in 1 Hammerschlag (~0,15 s) ohne Mengen- (inkl. 8-GR-Limit) oder Abstandslimit. Aus stellt Standard wieder her.",
            "Toutes les constructions et garnisons du joueur (GR, nœuds, barbelés, barricades, bunkers, stations, canons AT) coûtent 0 ravitaillement, se terminent en 1 coup (~0,15 s) sans aucune limite de quantité ni d'espacement. Décocher pour restaurer.",
            "Все постройки и гарнизоны игрока (GR, узлы, проволока, баррикады, бункеры, ремстанции, ПТ-пушки) не требуют припасов, строятся за 1 удар молота (~0,15 с) без лимитов количества (вкл. лимит 8 GR) и дистанции. Выкл. возвращает стандарт.");
        A("tipFreeSatchelPlace",
            "取消炸药包（Satchel Charge）放置时的材质、坡度、重叠与水域/战区限制，可自由安放在地面、墙面、天花板、建筑、树木、障碍物与坦克/载具等任意物体表面（附着在移动载具上会随载具同步移动）。局内修改约 1 秒生效。",
            "取消炸藥包（Satchel Charge）放置時的材質、坡度、重疊與水域/戰區限制，可自由安放在地面、牆面、天花板、建築、樹木、障礙物與坦克/載具等任意物體表面（附著在移動載具上會隨載具同步移動）。局內修改約 1 秒生效。",
            "Removes Satchel Charge surface, slope, overlap, water, and sector placement restrictions — attach freely to any solid surface (ground, walls, ceilings, buildings, props, trees, and moving tanks/vehicles). Updates live (~1s).",
            "サッチェル爆薬の設置制限（角度・材質・重なり・水域/区域）を解除し、地面・壁・天井・建物・木・移動中の戦車など任意の物体表面に設置可能にします。試合中約1秒反映。",
            "폭약 가방(Satchel)의 표면·경사·겹침·수역/구역 설치 제한을 해제해 지면·벽·천장·건물·장애물·이동 중인 전차 등 모든 표면에 자유롭게 부착할 수 있습니다. 약 1초 반영.",
            "Entfernt alle Platzierungslimits für Sprengladungen (Winkel, Material, Überlappung, Wasser/Sektor) — haftet frei an Boden, Wänden, Decken, Gebäuden und fahrenden Panzern. Wirkt live (~1 s).",
            "Supprime les restrictions de pose de la sacoche explosive (pente, surface, chevauchement, eau/secteur) — fixable sur sol, murs, plafonds, bâtiments et chars en mouvement. Effet ~1 s.",
            "Снимает ограничения на установку заряда взрывчатки (наклон, материал, перекрытие, вода/сектор) — крепится на землю, стены, потолки, здания и движущиеся танки. Действует ~1 с.");
        A("tipCommander",
            "玩家担任指挥官时仅保留并配发小队长 OP 怀表（可随时放置个人前哨站），其余装备保持原版指挥官配置。",
            "玩家擔任指揮官時僅保留並配發小隊長 OP 懷錶（可隨時放置個人前哨站），其餘裝備保持原版指揮官配置。",
            "Equips the player Commander with ONLY the Officer OP pocket watch (to place personal Outposts); all other gear remains vanilla Commander loadout.",
            "指揮官プレイ時に小隊長用OP懐中時計のみを自動支給します（他の装備はバニラ標準のまま）。",
            "지휘관 역할 시 분대장 OP 회중시계만 자동 지급합니다 (기타 장비는 원판 기본 구성 유지).",
            "Rüstet den Spieler-Kommandanten ausschließlich mit der Offiziers-OP-Taschenuhr aus (übrige Ausrüstung bleibt Standard).",
            "Équipe le Commandant joueur uniquement de la montre OP d'officier (le reste de l'équipement reste d'origine).",
            "Выдаёт игроку-командиру только офицерские карманные часы OP (остальное снаряжение стандартное).");
        A("tipKeepOP",
            "玩家放置的个人前哨站（OP）免伤且在战线变动后依然永久保留，随时复活。",
            "玩家放置的個人前哨站（OP）免傷且在戰線變動後依然永久保留，隨時復活。",
            "Your placed Outpost (OP) is damage-immune and automatically restored if a sector shift clears it.",
            "プレイヤーが設置したOPを破壊不可にし、戦線変動でも消えないように保護します。",
            "플레이어가 설치한 OP를 무적으로 유지하며 전선 변동에도 영구 보존합니다.",
            "Dein platzierter OP ist unzerstörbar und bleibt auch bei Sektorwechseln erhalten.",
            "Votre OP reste indestructible et persiste même lors des changements de secteur.",
            "Ваш OP неуязвим и сохраняется даже при смене секторов фронта.");
        A("tipMapInf",
            "在战术地图（M）和部署地图上用原生红点实时显示敌方步兵位置。关闭后立即隐藏敌方步兵红点（约 1 秒生效），我方图标保持不变。",
            "在戰術地圖（M）和部署地圖上用原生紅點即時顯示敵方步兵位置。關閉後立即隱藏敵方步兵紅點（約 1 秒生效），我方圖示保持不變。",
            "Shows native red dots for enemy infantry on Tactical (M) & Deployment maps. Turn off to hide enemy infantry dots live (~1s) while keeping friendly icons intact.",
            "戦術マップ(M)と展開マップに敵歩兵を原生赤点でリアルタイム表示します。オフにすると約1秒で非表示になります（味方アイコンは維持）。",
            "전술 지도(M)와 배치 지도에 적 보병 위치를 붉은 점으로 실시간 표시합니다. 끄면 약 1초 내에 숨겨지며 아군 아이콘은 유지됩니다.",
            "Zeigt feindliche Infanterie als rote Punkte auf Taktikkarte (M) & Einsatzkarte. Deaktivieren blendet sie live (~1 Sek.) aus.",
            "Affiche l'infanterie ennemie en points rouges natifs sur la carte tactique (M) et de déploiement. Désactivez pour les masquer en direct (~1 s).",
            "Показывает вражескую пехоту красными точками на тактической карте (M) и экране высадки. Отключение скрывает их за ~1 с (союзники остаются).");
        A("tipMapQuickAll",
            "一键同时开启或关闭全部三项敌军地图情报（敌方步兵红点、敌方坦克与载具、敌方驻军点与 OP），点击后立即保存并同步到当前对局。",
            "一鍵同時開啟或關閉全部三項敵軍地圖情報（敵方步兵紅點、敵方坦克與載具、敵方駐軍點與 OP），點擊後立即儲存並同步至目前對局。",
            "One-click toggle for all three enemy map intel layers (infantry red dots, tanks/vehicles, and Garrisons/OPs). Saves and syncs live immediately.",
            "敵歩兵赤点・敵戦車/車両・敵ギャリソン/OPの3項目をワンクリックで一括オン/オフし、即時に保存・反映します。",
            "적 보병 빨간 점·적 전차/차량·적 거점/OP 세 항목을 한 번에 모두 켜거나 끄고 즉시 저장·반영합니다.",
            "Schaltet alle drei Feind-Aufklärungsoptionen (Infanterie, Panzer/Fahrzeuge, Garnisonen/OPs) mit einem Klick ein oder aus und speichert sofort.",
            "Active ou masque en un clic les trois couches ennemies (infanterie, chars/véhicules, garnisons/OPs) avec sauvegarde immédiate.",
            "Одним нажатием включает или скрывает все 3 слоя разведки врага (пехота, техника, гарнизоны/OP) с мгновенным сохранением.");
        A("tipMapVeh",
            "在战术地图（M）和部署地图上用原生红标实时显示敌方坦克与所有敌方载具。",
            "在戰術地圖（M）和部署地圖上用原生紅標即時顯示敵方坦克與所有敵方載具。",
            "Shows native red map icons for enemy tanks and vehicles on Tactical (M) & Deployment maps.",
            "戦術マップ(M)と展開マップに敵戦車・車両を原生赤アイコンでリアルタイム表示します。",
            "전술 지도(M)와 배치 지도에 적 전차 및 차량을 붉은 아이콘으로 실시간 표시합니다.",
            "Zeigt feindliche Panzer und Fahrzeuge als native rote Symbole auf der Karte (M).",
            "Affiche les chars et véhicules ennemis en rouge natif sur la carte tactique (M).",
            "Показывает вражеские танки и технику красными значками на карте (M).");
        A("tipMapSpawns",
            "在战术地图（M）和部署地图上用原生红标实时显示敌方驻军点（Garrison）与前哨站（OP）。",
            "在戰術地圖（M）和部署地圖上用原生紅標即時顯示敵方駐軍點（Garrison）與前哨站（OP）。",
            "Shows native red map icons for enemy Garrisons and Outposts on Tactical (M) & Deployment maps.",
            "戦術マップ(M)と展開マップに敵ギャリソン・OPを原生赤アイコンでリアルタイム表示します。",
            "전술 지도(M)와 배치 지도에 적 거점(Garrison)과 OP를 붉은 아이콘으로 표시합니다.",
            "Zeigt feindliche Garnisonen und OPs als native rote Symbole auf der Karte (M).",
            "Affiche les garnisons et OPs ennemis en rouge natif sur la carte tactique (M).",
            "Показывает вражеские гарнизоны и OP красными значками на карте (M).");
        A("tipSpawnCard",
            "在战场上任意位置（面前、准星、HQ、后方 GR 或自定义坐标）即时刷出任意阵营的坦克或载具，支持空载、AI 双人乘员或 AI 仅炮手。",
            "在戰場上任意位置（面前、準星、HQ、後方 GR 或自訂座標）即時刷出任意陣營的坦克或載具，支援空載、AI 雙人乘員或 AI 僅砲手。",
            "Instantly spawn any tank or vehicle for either team ahead of you, at your crosshair, HQ, Rear GR, or custom XYZ (empty, AI 2-crew, or AI gunner).",
            "戦場の任意位置（前方・照準・HQ・後方GR・座標指定）に任意陣営の戦車・車両を即座に出現させます。",
            "전장 원하는 위치(전방·조준점·HQ·후방 GR·좌표)에 원하는 진영의 전차나 차량을 즉시 소환합니다.",
            "Spawnt sofort beliebige Panzer/Fahrzeuge für beide Seiten (vor Spieler, Fadenkreuz, HQ, hintere GR oder XYZ).",
            "Fait apparaître instantanément tout char ou véhicule pour l'un des camps (devant, viseur, QG, GR arrière ou XYZ).",
            "Мгновенный спавн любого танка или техники любой стороны (перед собой, по прицелу, штаб, тыловой GR или XYZ).");
        A("tipRoleCard",
            "无需退队或抢名额，直接切换任意兵种；或一键在当前脚下建立永久 OP。",
            "無需退隊或搶名額，直接切換任意兵種；或一鍵在當前腳下建立永久 OP。",
            "Switch directly to any infantry/armor/commander role without slot limits, or place a permanent OP at your feet.",
            "枠制限なしで任意の兵科へ即時切替、または足元に永久OPをワンクリック設置します。",
            "자리 제한 없이 원하는 병과로 즉시 전환하거나 현재 위치에 영구 OP를 설치합니다.",
            "Direkter Wechsel zu jeder Rolle ohne Limit oder sofortiges Platzieren eines Dauer-OPs.",
            "Changez de rôle sans limite ou posez un OP permanent à vos pieds en un clic.",
            "Смена любой роли без лимитов или установка вечного OP прямо под ногами.");
        A("tipScoreCard",
            "实时展示场上全部友军、敌军与玩家本人的击杀/阵亡/得分，点击表头可排序。",
            "即時展示場上全部友軍、敵軍與玩家本人的擊殺/陣亡/得分，點擊表頭可排序。",
            "Live kills, deaths, and combat scores for you and all active bots. Click column headers to sort.",
            "プレイヤーと全Botのキル・デス・スコアをリアルタイム表示。列見出しクリックで並び替え可能。",
            "플레이어와 모든 봇의 킬/데스/점수를 실시간 표시합니다. 열 제목 클릭으로 정렬 가능.",
            "Live-Abschüsse, Tode und Punkte aller Einheiten. Spaltenkopf klicken zum Sortieren.",
            "Éliminations, morts et scores en direct. Cliquez sur un en-tête de colonne pour trier.",
            "Статистика убийств, смертей и очков в реальном времени. Клик по заголовку сортирует.");
        A("btnLan", "联机大厅 / PvE", "連線大廳 / PvE", "Online / PvE", "オンライン/PvE", "온라인 / PvE", "Online / PvE", "En ligne / PvE", "Сеть / PvE");

        return d;
    }

    int langIdx = 0;
    bool suppressLangSave = false;
    string T(string key) {
        string[] arr;
        if (!L.TryGetValue(key, out arr) || arr == null || arr.Length == 0) return key;
        return arr[langIdx >= 0 && langIdx < arr.Length ? langIdx : 0];
    }
    string[] TList(string key) { return T(key).Split('|'); }

    readonly string folder;
    readonly Dictionary<string, Control> controls = new Dictionary<string, Control>();
    readonly List<Action> refreshers = new List<Action>();
    readonly List<KeyValuePair<Control, string>> tipBindings = new List<KeyValuePair<Control, string>>();
    readonly ToolTip tip = new ToolTip { ShowAlways = true, InitialDelay = 120, AutoPopDelay = 20000, ReshowDelay = 60 };
    readonly UTF8Encoding utf = new UTF8Encoding(false);
    readonly TabControl tabs = new TabControl();
    readonly List<string[]> models = new List<string[]>();
    readonly List<string> filteredKeys = new List<string>();
    readonly System.Windows.Forms.Timer timer = new System.Windows.Forms.Timer();
    readonly System.Windows.Forms.Timer botCapSaveTimer = new System.Windows.Forms.Timer { Interval = 450 };
    readonly DataGridView grid = new DataGridView();

    Label bannerTitle, hotkeyHint, state, feedback, position, guns, summary, botTotalLbl, screenPctValLbl, ue4ssDebugHintLbl;
    TabPage scoreTab;
    CheckBox chkUe4ssDebug;
    TrackBar fireRateBar, screenPctBar;
    bool syncingBotCap = false;
    bool syncingPerf = false;
    bool syncingMapIntel = false;
    bool syncingQuick = false;
    bool suppressAutoSave = false;
    bool dirtySettings = false;
    bool loadingUe4ss = false;
    string ue4ssIniPathOverride = "";
    string gameIniPathOverride = "";
    string gameRootOverride = "";
    static readonly Color stateNormalColor = Color.FromArgb(190, 218, 208);
    static readonly Color stateWarnColor = Color.FromArgb(255, 204, 128);
    Action scheduleBotCapSaveFn;
    Action syncOffFlankGrSecEnabledFn;
    Action syncDefSpGrSecEnabledFn;
    Action syncAtAmmoEnabledFn;
    ComboBox langBox, model, side, mode, role, category, crewMode;
    ComboBox cbQuickMap, cbQuickMode, cbQuickAttacker, cbQuickWeather;
    Label quickLayerPreviewLbl, quickNativeFactionLbl, quickMatchupLbl, zombieBannerLbl;
    Label lblZombieStateBadge, lblTbStateBadge;
    Panel zombieSubCard, tankBattleSubCard, zombieSubAccent, tankBattleSubAccent, tbTypesBar;
    Button btnQuickLaunch, btnFacReset, btnFacSwap, btnFacUsRus, btnFacUkRus;
    Button btnModeNormal, btnModeZombie, btnModeTankBattle;
    CheckBox chkTankBattleHidden;
    static readonly string[] TbVehicleTypeKeys = new[] {
        "TankBattleAllowSpg", "TankBattleAllowRecon", "TankBattleAllowLight", "TankBattleAllowMedium", "TankBattleAllowHeavy"
    };
    int lastZombieTeamChoice = 1;
    bool zombieCardActiveVisual = false;
    bool tankBattleCardActiveVisual = false;
    string quickMapKey = "carentan";
    string quickModeKey = "war";
    int quickAttackerVal = 1;
    string quickWeatherKey = "std";
    readonly List<string> quickModeKeys = new List<string>();
    readonly List<string> quickWeatherKeys = new List<string>();
    NumericUpDown x, y, z, angle;
    Button spawn, choose, op, backToGame, checkUpdBtn, lanBtn, saveBtn, launchBtn, btnMapAllOn, btnMapAllOff, btnClearTanks, btnObsCam;
    string ignoredUpdateVersion = "";
    bool updateCheckBusy = false;
    bool lanEnabled = false;
    int lanPort = 7777;
    int lanMaxPlayers = 16;
    bool lanForceSameTeam = true;
    int lanHumanTeam = 2;
    bool lanHumanReplacesBot = true;
    bool lanUseCloudRelay = true;
    bool pveServerMode = false;
    string lanPassword = "";
    string lanJoinAddress = "";
    string lanPlayerName = "";
    string lanRoomName = "";
    string hubServerAddress = CloudHubClient.DefaultHubAddress;
    CloudHostRelay activeCloudRelay = null;
    int lastTankCrewMode = 1;
    string session = "", last = "", pending = "", previousScore = "";
    string lastSavedTime = "";
    string lastFeedbackMode = "default";
    string lastCmdRaw = "";
    string[] lastStatusParts = null;

    string FriendlyVehicleTitle(string key, string kind, string team) {
        string sideTag = team == "1"
            ? (langIdx <= 1 ? "[德]" : (langIdx == 3 ? "[独]" : (langIdx == 4 ? "[독]" : (langIdx == 7 ? "[ГЕР]" : "[GER]"))))
            : (langIdx <= 1 ? "[盟]" : (langIdx == 3 ? "[連]" : (langIdx == 4 ? "[연]" : (langIdx == 7 ? "[СОЮЗ]" : "[ALLY]"))));
        if (langIdx >= 2) {
            string en = key;
            if (key.Contains("tiger")) en = "Tiger I Heavy";
            else if (string.Equals(key, "bp_panther6_c", StringComparison.OrdinalIgnoreCase)) en = "Panther Medium (Legacy)";
            else if (key.Contains("panther")) en = "Panther Medium";
            else if (key.Contains("panzeriv")) en = "Panzer IV Medium";
            else if (key.Contains("panzeriii")) en = "Panzer III";
            else if (key.Contains("luchs")) en = "Luchs Light";
            else if (key.Contains("brummbar")) en = "Brummbär";
            else if (key.Contains("puma")) en = "Puma Recon";
            else if (key.Contains("jumbo_76")) en = "Sherman Jumbo 76mm";
            else if (key.Contains("jumbo_75")) en = "Sherman Jumbo 75mm";
            else if (key.Contains("sherman_105")) en = "Sherman 105mm";
            else if (key.Contains("m4a3_75")) en = "Sherman M4A3 75mm";
            else if (key.Contains("m4a1")) en = "Sherman M4A1";
            else if (key.Contains("stuart")) en = "Stuart Light";
            else if (key.Contains("greyhound")) en = "Greyhound Recon";
            else if (key.Contains("firefly")) en = "Firefly Heavy";
            else if (key.Contains("churchill_avre")) en = "Churchill AVRE";
            else if (key.Contains("churchill")) en = "Churchill Heavy";
            else if (key.Contains("cromwell")) en = "Cromwell Medium";
            else if (key.Contains("crusader")) en = "Crusader Medium";
            else if (key.Contains("tetrarch")) en = "Tetrarch Light";
            else if (key.Contains("bishop")) en = "Bishop SPG";
            else if (key.Contains("daimler")) en = "Daimler Recon";
            else if (key.Contains("is_1")) en = "IS-1 Heavy";
            else if (key.Contains("kv-2")) en = "KV-2 Heavy";
            else if (key.Contains("t34")) en = "T-34/76 Medium";
            else if (key.Contains("t70")) en = "T-70 Light";
            else if (key.Contains("ba_10")) en = "BA-10 Recon";
            else if (key.Contains("halftrack")) en = "Halftrack";
            else if (key.Contains("supply")) en = "Supply Truck";
            else if (key.Contains("transport")) en = "Transport Truck";
            else if (key.Contains("kubelwagen")) en = "Kübelwagen";
            else if (key.Contains("jeep") || key.Contains("gaz")) en = "Military Jeep";
            string envEn = key.Contains("winter") ? " (Winter)" : (key.Contains("_na_") ? " (Africa)" : (key.Contains("_can_") ? " (CAN)" : ""));
            return sideTag + " " + en + envEn + "  ·  " + key;
        }
        string cn = key;
        if (key.Contains("tiger")) cn = "虎式重坦";
        else if (string.Equals(key, "bp_panther6_c", StringComparison.OrdinalIgnoreCase)) cn = (langIdx == 1 ? "黑豹坦克（舊版）" : "黑豹坦克（旧版）");
        else if (key.Contains("panther")) cn = "黑豹坦克";
        else if (key.Contains("panzeriv")) cn = "四号中坦";
        else if (key.Contains("panzeriii")) cn = "三号坦克";
        else if (key.Contains("luchs")) cn = "山猫轻坦";
        else if (key.Contains("brummbar")) cn = "灰熊突击炮";
        else if (key.Contains("puma")) cn = "美洲狮侦察车";
        else if (key.Contains("jumbo_76")) cn = "雪曼 Jumbo 76mm 重坦";
        else if (key.Contains("jumbo_75")) cn = "雪曼 Jumbo 75mm 重坦";
        else if (key.Contains("sherman_105")) cn = "雪曼 105mm 榴弹坦克";
        else if (key.Contains("m4a3_75")) cn = "雪曼 M4A3 75mm 中坦";
        else if (key.Contains("m4a1")) cn = "雪曼 M4A1 中坦";
        else if (key.Contains("stuart")) cn = "斯图亚特轻坦";
        else if (key.Contains("greyhound")) cn = "灰狗装甲侦察车";
        else if (key.Contains("firefly")) cn = "萤火虫重坦";
        else if (key.Contains("churchill_avre")) cn = "丘吉尔 AVRE 重坦";
        else if (key.Contains("churchill")) cn = "丘吉尔重坦";
        else if (key.Contains("cromwell")) cn = "克伦威尔中坦";
        else if (key.Contains("crusader")) cn = "十字军中坦";
        else if (key.Contains("tetrarch")) cn = "领主轻坦";
        else if (key.Contains("bishop")) cn = "主教自行火炮";
        else if (key.Contains("daimler")) cn = "戴姆勒侦察车";
        else if (key.Contains("is_1")) cn = "IS-1 重坦";
        else if (key.Contains("kv-2")) cn = "KV-2 重坦";
        else if (key.Contains("t34")) cn = "T-34/76 中坦";
        else if (key.Contains("t70")) cn = "T-70 轻坦";
        else if (key.Contains("ba_10")) cn = "BA-10 侦察车";
        else if (key.Contains("halftrack")) cn = "半履带复活装甲车";
        else if (key.Contains("supply")) cn = "补给卡车/吉普";
        else if (key.Contains("transport")) cn = "运兵卡车";
        else if (key.Contains("kubelwagen")) cn = "桶车";
        else if (key.Contains("jeep") || key.Contains("gaz")) cn = "军用吉普";
        string env = key.Contains("winter") ? "(冬季)" : (key.Contains("_na_") ? "(北非)" : (key.Contains("_can_") ? "(加军)" : ""));
        return sideTag + " " + cn + env + "  ·  " + key;
    }

    internal static string DetectGamePlatform(string gameRoot) {
        if (string.IsNullOrEmpty(gameRoot)) return "";
        try {
            bool hasSteam = File.Exists(Path.Combine(gameRoot, @"HLL\Binaries\Win64\HLL-Win64-Shipping.exe"));
            bool hasEpic = File.Exists(Path.Combine(gameRoot, @"HLL\Binaries\Win64\HLLEpicGamesStore-Win64-Shipping.exe"));
            if (hasSteam && hasEpic) return "Steam+Epic";
            if (hasSteam) return "Steam";
            if (hasEpic) return "Epic";
        } catch (Exception) { }
        return "";
    }

    string ResolveGameRoot() {
        if (!string.IsNullOrEmpty(gameRootOverride)) return gameRootOverride;
        try {
            string norm = Path.GetFullPath(folder).TrimEnd('\\', '/');
            string suffix = @"HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix";
            if (norm.EndsWith(suffix, StringComparison.OrdinalIgnoreCase)) {
                string parent = norm.Substring(0, norm.Length - suffix.Length).TrimEnd('\\', '/');
                if (!string.IsNullOrEmpty(parent)) return parent;
            }
            if (!string.IsNullOrEmpty(DetectGamePlatform(norm))) return norm;
        } catch (Exception) { }
        return root;
    }

    internal string ValidateLaunchEnvironment(out string gameRoot, out string launcherPath) {
        gameRoot = ResolveGameRoot();
        launcherPath = string.IsNullOrEmpty(gameRoot) ? "" : Path.Combine(gameRoot, "HLLoffline_start.exe");
        if (string.IsNullOrEmpty(DetectGamePlatform(gameRoot))) return "noGameRoot";
        if (!File.Exists(launcherPath)) return "noLauncher";
        return "";
    }

    static string DetectRunningPlatform() {
        for (int i = 0; i < GameProcessNames.Length; i++) {
            Process[] procs = null;
            try {
                procs = Process.GetProcessesByName(GameProcessNames[i]);
                if (procs.Length > 0) return (i == 0) ? "Steam" : "Epic";
            } catch (Exception) {
            } finally {
                if (procs != null) {
                    for (int j = 0; j < procs.Length; j++) procs[j].Dispose();
                }
            }
        }
        return "";
    }

    static bool IsGameRunning() {
        return DetectRunningPlatform().Length > 0;
    }

    static IntPtr FindGameWindow() {
        for (int i = 0; i < GameProcessNames.Length; i++) {
            Process[] procs = null;
            try {
                procs = Process.GetProcessesByName(GameProcessNames[i]);
                for (int j = 0; j < procs.Length; j++) {
                    if (procs[j].MainWindowHandle != IntPtr.Zero) return procs[j].MainWindowHandle;
                }
            } catch (Exception) {
            } finally {
                if (procs != null) {
                    for (int j = 0; j < procs.Length; j++) procs[j].Dispose();
                }
            }
        }
        return IntPtr.Zero;
    }

    void UpdateStandbyBannerState(bool gameRunning) {
        if (gameRunning) {
            string runPlat = DetectRunningPlatform();
            if (string.IsNullOrEmpty(runPlat)) runPlat = DetectGamePlatform(ResolveGameRoot());
            state.Text = string.IsNullOrEmpty(runPlat) ? T("stGameUp") : ("[" + runPlat + "] " + T("stGameUp"));
            state.ForeColor = stateNormalColor;
            return;
        }
        string plat = DetectGamePlatform(ResolveGameRoot());
        if (string.IsNullOrEmpty(plat)) {
            state.Text = T("stNoGameRoot");
            state.ForeColor = stateWarnColor;
        } else {
            state.Text = "[" + plat + "] " + T("stStandby");
            state.ForeColor = stateNormalColor;
        }
    }

    static void ForceForeground(IntPtr hwnd) {
        if (hwnd == IntPtr.Zero) return;
        if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
        if (GetForegroundWindow() == hwnd) return;
        if (SetForegroundWindow(hwnd) && GetForegroundWindow() == hwnd) return;

        IntPtr fg = GetForegroundWindow();
        uint curTid = GetCurrentThreadId();
        uint fgTid = fg != IntPtr.Zero ? GetWindowThreadProcessId(fg, IntPtr.Zero) : 0;
        uint tgtTid = GetWindowThreadProcessId(hwnd, IntPtr.Zero);
        bool attachedFg = false;
        bool attachedTgt = false;
        try {
            if (fgTid != 0 && fgTid != curTid) attachedFg = AttachThreadInput(curTid, fgTid, true);
            if (tgtTid != 0 && tgtTid != curTid && tgtTid != fgTid) attachedTgt = AttachThreadInput(curTid, tgtTid, true);
            BringWindowToTop(hwnd);
            SetForegroundWindow(hwnd);
        } finally {
            if (attachedTgt) AttachThreadInput(curTid, tgtTid, false);
            if (attachedFg) AttachThreadInput(curTid, fgTid, false);
        }

        // Last-resort fallback only if AttachThreadInput could not transfer focus and Alt is not currently held
        // (avoids interfering with Alt+Z / NVIDIA Overlay or leaving VK_MENU stuck).
        if (GetForegroundWindow() != hwnd && (GetAsyncKeyState(VK_MENU) & 0x8000) == 0) {
            try {
                keybd_event(VK_MENU, 0, 0, UIntPtr.Zero);
                SetForegroundWindow(hwnd);
            } finally {
                keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, UIntPtr.Zero);
            }
        }
    }

    void ShowOverlay() {
        IntPtr gameHwnd = FindGameWindow();
        TopMost = true;
        if (!Visible) Show();
        if (WindowState == FormWindowState.Minimized) WindowState = FormWindowState.Normal;
        if (gameHwnd != IntPtr.Zero) {
            Screen scr = Screen.FromHandle(gameHwnd);
            Location = new Point(
                scr.WorkingArea.Left + Math.Max(0, (scr.WorkingArea.Width - Width) / 2),
                scr.WorkingArea.Top + Math.Max(0, (scr.WorkingArea.Height - Height) / 2));
        }
        ClipCursor(IntPtr.Zero);
        BringToFront();
        ForceForeground(Handle);
        Activate();
        update();
    }

    void HideToGame() {
        ValidateChildren();
        foreach (Control c in controls.Values) {
            var n = c as NumericUpDown;
            if (n != null) n.Value.GetHashCode();
        }
        if (botCapSaveTimer.Enabled || (dirtySettings && (session.Length > 0 || FindGameWindow() != IntPtr.Zero))) {
            botCapSaveTimer.Stop();
            if (!suppressAutoSave) {
                try { save(); } catch (Exception) { }
            }
        }
        IntPtr gameHwnd = FindGameWindow();
        if (gameHwnd != IntPtr.Zero) {
            // Transfer foreground while our process still owns focus (avoids needing any Alt key synthesis).
            SetForegroundWindow(gameHwnd);
            Hide();
            if (GetForegroundWindow() != gameHwnd) ForceForeground(gameHwnd);
        }
    }

    void ToggleOverlay() {
        IntPtr gameHwnd = FindGameWindow();
        if (Visible && WindowState != FormWindowState.Minimized &&
            (GetForegroundWindow() == Handle || gameHwnd != IntPtr.Zero)) {
            if (gameHwnd != IntPtr.Zero) {
                HideToGame();
                return;
            }
        }
        ShowOverlay();
    }

    protected override void OnHandleCreated(EventArgs e) {
        base.OnHandleCreated(e);
        RegisterHotKey(Handle, HOTKEY_F8, 0, 0x77);  // F8
        RegisterHotKey(Handle, HOTKEY_INS, 0, 0x2D); // Insert
    }

    protected override void OnHandleDestroyed(EventArgs e) {
        botCapSaveTimer.Stop();
        UnregisterHotKey(Handle, HOTKEY_F8);
        UnregisterHotKey(Handle, HOTKEY_INS);
        base.OnHandleDestroyed(e);
    }

    protected override void WndProc(ref Message m) {
        if (m.Msg == WM_HOTKEY && (m.WParam.ToInt32() == HOTKEY_F8 || m.WParam.ToInt32() == HOTKEY_INS)) {
            ToggleOverlay();
            return;
        }
        if (WM_PANEL_SHOW != 0 && m.Msg == (int)WM_PANEL_SHOW) {
            ShowOverlay();
            return;
        }
        base.WndProc(ref m);
    }

    protected override void OnFormClosing(FormClosingEventArgs e) {
        if (e.CloseReason == CloseReason.UserClosing && FindGameWindow() != IntPtr.Zero) {
            e.Cancel = true;
            HideToGame();
            return;
        }
        StopCloudHostRelay();
        base.OnFormClosing(e);
    }

    void bindTip(Control c, string tipKey) {
        tipBindings.Add(new KeyValuePair<Control, string>(c, tipKey));
    }

    Label helpBadge(Control p, int px, int py, string tipKey, bool darkBanner) {
        int sz = darkBanner ? 28 : 22;
        var q = new Label {
            Text = "?",
            Bounds = new Rectangle(px, py, sz, sz),
            TextAlign = ContentAlignment.MiddleCenter,
            Font = new Font("Microsoft YaHei UI", darkBanner ? 11f : 8.5f, FontStyle.Bold),
            BackColor = darkBanner ? Color.FromArgb(24, 134, 113) : accentLight,
            ForeColor = darkBanner ? Color.White : accent,
            BorderStyle = darkBanner ? BorderStyle.None : BorderStyle.FixedSingle,
            Cursor = Cursors.Help,
            UseMnemonic = false
        };
        p.Controls.Add(q);
        bindTip(q, tipKey);
        return q;
    }

    static Label mkLabel(Control p, string t, int px, int py, int w, int h, Color color, float size, bool bold) {
        var l = new Label {
            Text = t, Bounds = new Rectangle(px, py, w, h), ForeColor = color,
            TextAlign = ContentAlignment.MiddleLeft,
            Font = new Font("Microsoft YaHei UI", size, bold ? FontStyle.Bold : FontStyle.Regular),
            UseMnemonic = false
        };
        p.Controls.Add(l);
        return l;
    }

    Label locLabel(Control p, string key, int px, int py, int w, int h, Color color, float size, bool bold) {
        var l = mkLabel(p, T(key), px, py, w, h, color, size, bold);
        refreshers.Add(delegate { l.Text = T(key); });
        return l;
    }

    Button locButton(Control p, string key, int px, int py, int w, int h, bool primary, Action action) {
        var q = new Button {
            Text = T(key), Bounds = new Rectangle(px, py, w, h), FlatStyle = FlatStyle.Flat,
            BackColor = primary ? accent : Color.White, ForeColor = primary ? Color.White : ink,
            Font = new Font("Microsoft YaHei UI", 9.5f, primary ? FontStyle.Bold : FontStyle.Regular),
            Cursor = Cursors.Hand, UseMnemonic = false
        };
        q.FlatAppearance.BorderColor = primary ? accent : Color.FromArgb(186, 202, 198);
        q.Click += delegate { try { action(); } catch (Exception ex) { MessageBox.Show(ex.Message, T("bannerTitle")); } };
        p.Controls.Add(q);
        refreshers.Add(delegate { q.Text = T(key); });
        return q;
    }

    static ComboBox mkCombo(Control p, int px, int py, int w) {
        var c = new ComboBox {
            Bounds = new Rectangle(px, py, w, 28), DropDownStyle = ComboBoxStyle.DropDownList,
            IntegralHeight = false, DropDownHeight = 320,
            Font = new Font("Microsoft YaHei UI", 9.3f)
        };
        p.Controls.Add(c);
        return c;
    }

    ComboBox locCombo(Control p, string itemsKey, int px, int py, int w, int defIdx) {
        var c = mkCombo(p, px, py, w);
        c.Items.AddRange(TList(itemsKey));
        if (c.Items.Count > 0) c.SelectedIndex = Math.Max(0, Math.Min(defIdx, c.Items.Count - 1));
        refreshers.Add(delegate {
            int keep = c.SelectedIndex;
            c.BeginUpdate();
            c.Items.Clear();
            c.Items.AddRange(TList(itemsKey));
            if (c.Items.Count > 0) c.SelectedIndex = Math.Max(0, Math.Min(keep < 0 ? defIdx : keep, c.Items.Count - 1));
            c.EndUpdate();
        });
        return c;
    }

    static NumericUpDown mkNum(Control p, int px, int py, int w, int lo, int hi, int val, int inc) {
        var n = new NumericUpDown {
            Minimum = lo, Maximum = hi, Value = val, Increment = inc,
            Bounds = new Rectangle(px, py, w, 26), TextAlign = HorizontalAlignment.Right,
            Font = new Font("Microsoft YaHei UI", 9.5f)
        };
        p.Controls.Add(n);
        return n;
    }

    Panel card(Control p, int px, int py, int w, int h, string headerKey, string headerTipKey) {
        var box = new Panel { Bounds = new Rectangle(px, py, w, h), BackColor = Color.White };
        box.Paint += delegate(object s, PaintEventArgs e) {
            using (var pen = new Pen(cardBorder)) {
                e.Graphics.DrawRectangle(pen, 0, 0, box.Width - 1, box.Height - 1);
            }
        };
        var strip = new Panel { Bounds = new Rectangle(1, 1, w - 2, 36), BackColor = cardHeadBg };
        strip.Paint += delegate(object s, PaintEventArgs e) {
            using (var pen = new Pen(cardBorder)) {
                e.Graphics.DrawLine(pen, 0, strip.Height - 1, strip.Width, strip.Height - 1);
            }
        };
        box.Controls.Add(strip);
        locLabel(strip, headerKey, 14, 5, w - (headerTipKey != null ? 54 : 28), 26, accent, 10.5f, true);
        if (headerTipKey != null) helpBadge(strip, w - 34, 7, headerTipKey, false);
        p.Controls.Add(box);
        return box;
    }

    void numRow(Panel c, string key, string labelKey, string tipKey, int py, int lo, int hi, int val, int inc) {
        var lbl = locLabel(c, labelKey, 16, py, 250, 26, ink, 9.4f, false);
        var n = mkNum(c, 272, py, 94, lo, hi, val, inc);
        controls[key] = n;
        helpBadge(c, 376, py + 2, tipKey, false);
        bindTip(lbl, tipKey);
        bindTip(n, tipKey);
    }

    void togRow(Panel c, string key, string labelKey, string tipKey, int py, bool val) {
        var q = new CheckBox {
            Text = T(labelKey), Checked = val, Bounds = new Rectangle(16, py, 352, 26),
            ForeColor = ink, Font = new Font("Microsoft YaHei UI", 9.4f), UseMnemonic = false
        };
        c.Controls.Add(q);
        controls[key] = q;
        refreshers.Add(delegate { q.Text = T(labelKey); });
        helpBadge(c, 376, py + 2, tipKey, false);
        bindTip(q, tipKey);
    }

    void comboBlock(Panel c, string key, string labelKey, string tipKey, string itemsKey, int py, int defIdx) {
        var lbl = locLabel(c, labelKey, 16, py, 352, 24, ink, 9.4f, false);
        helpBadge(c, 376, py + 1, tipKey, false);
        var cb = locCombo(c, itemsKey, 16, py + 26, 382, defIdx);
        controls[key] = cb;
        bindTip(lbl, tipKey);
        bindTip(cb, tipKey);
    }

    TabPage addTab(string titleKey) {
        var p = new TabPage(T(titleKey)) { BackColor = paper, ForeColor = ink };
        tabs.TabPages.Add(p);
        refreshers.Add(delegate { p.Text = T(titleKey); });
        return p;
    }

    string ResolveGameIniPath() {
        if (!string.IsNullOrEmpty(gameIniPathOverride)) return gameIniPathOverride;
        try {
            if (folder.TrimEnd('\\', '/').EndsWith(@"Mods\HLLBotFix", StringComparison.OrdinalIgnoreCase)) {
                string localApp = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
                if (!string.IsNullOrEmpty(localApp)) {
                    return Path.Combine(localApp, @"HLL\Saved\Config\WindowsNoEditor\Game.ini");
                }
            }
            return Path.Combine(folder, "Game.ini");
        } catch (Exception) { }
        return "";
    }

    const string MoviePlayerSection = "/Script/MoviePlayer.MoviePlayerSettings";

    static bool IsManagedSkipMovieLine(string trimmed) {
        if (trimmed.StartsWith("bWaitForMoviesToComplete=", StringComparison.OrdinalIgnoreCase)) return true;
        if (trimmed.StartsWith("bMoviesAreSkippable=", StringComparison.OrdinalIgnoreCase)) return true;
        if (trimmed.StartsWith("!StartupMovies=", StringComparison.OrdinalIgnoreCase)) return true;
        if (trimmed.StartsWith("-StartupMovies=", StringComparison.OrdinalIgnoreCase)) {
            string val = trimmed.Substring("-StartupMovies=".Length).Trim();
            foreach (string m in StartupMovieNames) {
                if (string.Equals(val, m, StringComparison.OrdinalIgnoreCase)) return true;
            }
        }
        return false;
    }

    internal static bool ReadSkipIntroGameIni(string iniPath) {
        if (string.IsNullOrEmpty(iniPath) || !File.Exists(iniPath)) return false;
        string sec = "";
        bool sawClear = false;
        foreach (string raw in File.ReadAllLines(iniPath, new UTF8Encoding(false))) {
            string t = raw.Trim();
            if (t.Length == 0 || t[0] == ';' || t[0] == '#') continue;
            if (t[0] == '[' && t[t.Length - 1] == ']') {
                sec = t.Substring(1, t.Length - 2).Trim();
                continue;
            }
            if (!string.Equals(sec, MoviePlayerSection, StringComparison.OrdinalIgnoreCase)) continue;
            if (t.StartsWith("!StartupMovies=", StringComparison.OrdinalIgnoreCase)) sawClear = true;
        }
        return sawClear;
    }

    internal static void WriteSkipIntroGameIni(string iniPath, bool skipIntro) {
        if (string.IsNullOrEmpty(iniPath)) return;
        bool exists = File.Exists(iniPath);
        if (!skipIntro && !exists) return;
        var enc = new UTF8Encoding(false);
        string rawText = exists ? File.ReadAllText(iniPath, enc) : "";
        string nl = rawText.Contains("\r\n") ? "\r\n" : (rawText.Contains("\n") ? "\n" : "\r\n");
        string normalized = rawText.Replace("\r\n", "\n");
        if (normalized.EndsWith("\n")) normalized = normalized.Substring(0, normalized.Length - 1);
        var srcLines = normalized.Length == 0 ? new List<string>() : new List<string>(normalized.Split('\n'));

        var outLines = new List<string>();
        string curSec = "";
        int secHeaderOutIdx = -1;
        bool secHasOtherContent = false;
        var managedBlock = new List<string>();
        managedBlock.Add("bWaitForMoviesToComplete=False");
        managedBlock.Add("bMoviesAreSkippable=True");
        managedBlock.Add("!StartupMovies=ClearArray");
        foreach (string m in StartupMovieNames) managedBlock.Add("-StartupMovies=" + m);

        bool insertedBlock = false;
        Action flushMovieSection = delegate {
            if (secHeaderOutIdx < 0) return;
            if (skipIntro) {
                outLines.AddRange(managedBlock);
                insertedBlock = true;
            } else if (!secHasOtherContent) {
                // Remove empty MoviePlayerSettings header (and single preceding blank separator if any)
                outLines.RemoveRange(secHeaderOutIdx, outLines.Count - secHeaderOutIdx);
                while (outLines.Count > 0 && outLines[outLines.Count - 1].Trim().Length == 0) {
                    outLines.RemoveAt(outLines.Count - 1);
                }
            }
            secHeaderOutIdx = -1;
            secHasOtherContent = false;
        };

        for (int i = 0; i < srcLines.Count; i++) {
            string line = srcLines[i];
            string t = line.Trim();
            if (t.Length >= 2 && t[0] == '[' && t[t.Length - 1] == ']') {
                if (string.Equals(curSec, MoviePlayerSection, StringComparison.OrdinalIgnoreCase)) flushMovieSection();
                curSec = t.Substring(1, t.Length - 2).Trim();
                if (string.Equals(curSec, MoviePlayerSection, StringComparison.OrdinalIgnoreCase)) {
                    secHeaderOutIdx = outLines.Count;
                    secHasOtherContent = false;
                }
                outLines.Add(line);
                continue;
            }
            if (string.Equals(curSec, MoviePlayerSection, StringComparison.OrdinalIgnoreCase)) {
                if (t.Length > 0 && IsManagedSkipMovieLine(t)) continue;
                if (t.Length > 0) secHasOtherContent = true;
                outLines.Add(line);
            } else {
                outLines.Add(line);
            }
        }
        if (string.Equals(curSec, MoviePlayerSection, StringComparison.OrdinalIgnoreCase)) flushMovieSection();

        if (skipIntro && !insertedBlock) {
            if (outLines.Count > 0 && outLines[outLines.Count - 1].Trim().Length > 0) outLines.Add("");
            outLines.Add("[" + MoviePlayerSection + "]");
            outLines.AddRange(managedBlock);
        }

        string dir = Path.GetDirectoryName(iniPath);
        if (!string.IsNullOrEmpty(dir) && !Directory.Exists(dir)) Directory.CreateDirectory(dir);
        string output = outLines.Count == 0 ? "" : (string.Join(nl, outLines.ToArray()) + nl);
        string temp = iniPath + "." + Process.GetCurrentProcess().Id + ".tmp";
        File.WriteAllText(temp, output, enc);
        if (File.Exists(iniPath)) {
            try { File.Replace(temp, iniPath, null); } catch (IOException) {
                File.Copy(temp, iniPath, true);
                try { File.Delete(temp); } catch (Exception) { }
            }
        } else {
            File.Move(temp, iniPath);
        }
    }

    void TrySyncSkipIntroGameIni() {
        try {
            Control c;
            if (!controls.TryGetValue("SkipIntroMovies", out c)) return;
            string p = ResolveGameIniPath();
            if (!string.IsNullOrEmpty(p)) WriteSkipIntroGameIni(p, ((CheckBox)c).Checked);
        } catch (Exception) { }
    }

    QuickMapDef GetQuickMapDef(string mapKey) {
        foreach (var m in QuickMaps) {
            if (string.Equals(m.Key, mapKey, StringComparison.OrdinalIgnoreCase)) return m;
        }
        return QuickMaps[2]; // carentan fallback
    }

    string FactionDisplayName(int factionOption) {
        string[] items = TList("factionItems");
        if (factionOption >= 0 && factionOption < items.Length) return items[factionOption];
        return items.Length > 0 ? items[0] : "";
    }

    string FactionShortName(int factionOption) {
        string[] items = TList("factionShortItems");
        if (factionOption >= 0 && factionOption < items.Length) return items[factionOption];
        return FactionDisplayName(factionOption);
    }

    int EffectiveFactionOption(int teamSlot) {
        var md = GetQuickMapDef(quickMapKey);
        string ctrlKey = (teamSlot == 1) ? "FactionTeam1" : "FactionTeam2";
        int picked = 0;
        Control c;
        if (controls.TryGetValue(ctrlKey, out c) && c is ComboBox) {
            picked = ((ComboBox)c).SelectedIndex;
        }
        if (picked >= 1 && picked <= 6) return picked;
        return (teamSlot == 1) ? md.NativeTeam1 : md.NativeTeam2;
    }

    internal string ResolvedQuickLayerPath() {
        QuickLayerDef fallback = null;
        foreach (var l in QuickLayers) {
            if (!string.Equals(l.MapKey, quickMapKey, StringComparison.OrdinalIgnoreCase)) continue;
            if (fallback == null) fallback = l;
            if (!string.Equals(l.Mode, quickModeKey, StringComparison.OrdinalIgnoreCase)) continue;
            if (quickModeKey == "off" && l.Attacker != quickAttackerVal) continue;
            if (string.Equals(l.Weather, quickWeatherKey, StringComparison.OrdinalIgnoreCase)) return l.LevelPath;
        }
        foreach (var l in QuickLayers) {
            if (!string.Equals(l.MapKey, quickMapKey, StringComparison.OrdinalIgnoreCase)) continue;
            if (!string.Equals(l.Mode, quickModeKey, StringComparison.OrdinalIgnoreCase)) continue;
            if (quickModeKey == "off" && l.Attacker != quickAttackerVal) continue;
            return l.LevelPath;
        }
        return fallback != null ? fallback.LevelPath : "/Game/Maps/carentan_warfare";
    }

    void WriteQuickLaunchFile(bool enable) {
        string qpath = Path.Combine(folder, "quick_launch.txt");
        if (!enable) {
            try { if (File.Exists(qpath)) File.Delete(qpath); } catch (Exception) { }
            return;
        }
        string levelPath = ResolvedQuickLayerPath();
        if (string.IsNullOrEmpty(levelPath) || !levelPath.StartsWith("/Game/")) return;
        string temp = qpath + "." + Process.GetCurrentProcess().Id + ".tmp";
        File.WriteAllText(temp, levelPath + "\r\n", utf);
        if (File.Exists(qpath)) {
            try { File.Replace(temp, qpath, null); } catch (IOException) {
                File.Copy(temp, qpath, true);
                try { File.Delete(temp); } catch (Exception) { }
            }
        } else {
            File.Move(temp, qpath);
        }
    }

    void UpdateQuickPreviews() {
        if (quickLayerPreviewLbl == null || quickNativeFactionLbl == null || quickMatchupLbl == null) return;
        var md = GetQuickMapDef(quickMapKey);
        string layerPath = ResolvedQuickLayerPath();
        string modeDisp = T("qMode_" + quickModeKey);
        string wthDisp = T("qWth_" + quickWeatherKey);
        quickLayerPreviewLbl.Text = string.Format(T("quickLayerFmt"), layerPath, modeDisp, wthDisp);

        string nat1 = FactionShortName(md.NativeTeam1);
        string nat2 = FactionShortName(md.NativeTeam2);
        quickNativeFactionLbl.Text = string.Format(T("quickNativeFmt"), nat1, nat2);

        int eff1 = EffectiveFactionOption(1);
        int eff2 = EffectiveFactionOption(2);
        bool civil = (eff1 == eff2);
        quickMatchupLbl.Text = string.Format(T("quickMatchupFmt"), FactionShortName(eff1), FactionShortName(eff2))
            + (civil ? T("quickCivilTag") : "");
        if (civil) {
            quickMatchupLbl.ForeColor = Color.FromArgb(168, 72, 28);
            quickMatchupLbl.BackColor = Color.FromArgb(253, 239, 230);
        } else {
            quickMatchupLbl.ForeColor = accent;
            quickMatchupLbl.BackColor = accentLight;
        }
        if (zombieBannerLbl != null) {
            int zt = 0, zSpd = 125, zCap = 250, tbBase1 = 5, tbBase2 = 5, tbMax = 0, tbDiff = 1;
            bool tbOn = false;
            Control cz;
            if (controls.TryGetValue("TankBattleMode", out cz) && cz is CheckBox) tbOn = ((CheckBox)cz).Checked;
            if (controls.TryGetValue("TankBattleBaseTanksTeam1", out cz) && cz is NumericUpDown) {
                tbBase1 = (int)((NumericUpDown)cz).Value;
                cz.Enabled = tbOn;
            }
            if (controls.TryGetValue("TankBattleBaseTanksTeam2", out cz) && cz is NumericUpDown) {
                tbBase2 = (int)((NumericUpDown)cz).Value;
                cz.Enabled = tbOn;
            }
            if (controls.TryGetValue("TankBattleMaxTanks", out cz) && cz is NumericUpDown) {
                tbMax = (int)((NumericUpDown)cz).Value;
                cz.Enabled = tbOn;
            }
            if (controls.TryGetValue("TankBattleDifficulty", out cz) && cz is ComboBox) {
                tbDiff = Math.Max(0, Math.Min(2, ((ComboBox)cz).SelectedIndex));
            }
            foreach (string tbk in TbVehicleTypeKeys) {
                if (controls.TryGetValue(tbk, out cz) && cz is CheckBox) {
                    cz.Enabled = tbOn;
                }
            }
            if (tbTypesBar != null) {
                tbTypesBar.BackColor = tbOn ? Color.FromArgb(240, 248, 255) : Color.FromArgb(250, 251, 251);
                tbTypesBar.Invalidate();
            }
            if (controls.TryGetValue("ZombieTeam", out cz) && cz is ComboBox) zt = Math.Max(0, ((ComboBox)cz).SelectedIndex);
            if (tbOn) zt = 0;
            bool zOn = (!tbOn && (zt == 1 || zt == 2));
            if (zOn) lastZombieTeamChoice = zt;
            if (controls.TryGetValue("ZombieSpeedPct", out cz) && cz is NumericUpDown) {
                zSpd = (int)((NumericUpDown)cz).Value;
                cz.Enabled = zOn;
            }
            if (controls.TryGetValue("ZombieCapMult", out cz) && cz is NumericUpDown) {
                zCap = (int)((NumericUpDown)cz).Value;
                cz.Enabled = zOn;
            }

            // Synchronize equal 3-way mode switcher pills
            Color colNormAct = accent;
            Color colZombAct = Color.FromArgb(182, 42, 40);
            Color colTankAct = Color.FromArgb(24, 92, 154);
            Color colInactBg = Color.White;
            Color colInactBdr = Color.FromArgb(192, 206, 202);
            Action<Button, bool, Color> stylePill = delegate(Button b, bool active, Color actCol) {
                if (b == null) return;
                b.BackColor = active ? actCol : colInactBg;
                b.ForeColor = active ? Color.White : ink;
                b.Font = new Font("Microsoft YaHei UI", 8.6f, active ? FontStyle.Bold : FontStyle.Regular);
                b.FlatAppearance.BorderColor = active ? actCol : colInactBdr;
            };
            stylePill(btnModeNormal, !zOn && !tbOn, colNormAct);
            stylePill(btnModeZombie, zOn, colZombAct);
            stylePill(btnModeTankBattle, tbOn, colTankAct);

            // Synchronize strictly symmetrical twin sub-cards (Zombie Mod vs Tank Battle)
            zombieCardActiveVisual = zOn;
            tankBattleCardActiveVisual = tbOn;
            if (zombieSubCard != null) {
                zombieSubCard.BackColor = zOn ? Color.FromArgb(255, 245, 245) : Color.FromArgb(250, 251, 251);
                zombieSubCard.Invalidate();
            }
            if (zombieSubAccent != null) {
                zombieSubAccent.BackColor = zOn ? Color.FromArgb(198, 48, 44) : Color.FromArgb(218, 184, 184);
            }
            if (lblZombieStateBadge != null) {
                lblZombieStateBadge.Text = T(zOn ? "modeStateOn" : "modeStateOff");
                lblZombieStateBadge.BackColor = zOn ? Color.FromArgb(192, 44, 40) : Color.FromArgb(232, 236, 235);
                lblZombieStateBadge.ForeColor = zOn ? Color.White : muted;
            }
            if (tankBattleSubCard != null) {
                tankBattleSubCard.BackColor = tbOn ? Color.FromArgb(240, 248, 255) : Color.FromArgb(250, 251, 251);
                tankBattleSubCard.Invalidate();
            }
            if (tankBattleSubAccent != null) {
                tankBattleSubAccent.BackColor = tbOn ? Color.FromArgb(26, 104, 174) : Color.FromArgb(182, 204, 224);
            }
            if (lblTbStateBadge != null) {
                lblTbStateBadge.Text = T(tbOn ? "modeStateOn" : "modeStateOff");
                lblTbStateBadge.BackColor = tbOn ? Color.FromArgb(24, 96, 162) : Color.FromArgb(232, 236, 235);
                lblTbStateBadge.ForeColor = tbOn ? Color.White : muted;
            }

            if (tbOn) {
                string maxStr = (tbMax <= 0) ? T("tbMaxInfText") : tbMax.ToString(CultureInfo.InvariantCulture);
                string[] dShort = TList("tbDiffShortItems");
                string diffStr = (tbDiff >= 0 && tbDiff < dShort.Length) ? dShort[tbDiff] : "Normal";
                zombieBannerLbl.Text = string.Format(T("tankBattleActiveFmt"), tbBase1, tbBase2, maxStr, diffStr);
                zombieBannerLbl.ForeColor = Color.FromArgb(20, 78, 128);
                zombieBannerLbl.BackColor = Color.FromArgb(230, 243, 255);
            } else if (zOn) {
                string zFac = FactionShortName(zt == 1 ? eff1 : eff2);
                string hFac = FactionShortName(zt == 1 ? eff2 : eff1);
                zombieBannerLbl.Text = string.Format(T("zombieActiveFmt"), zFac, hFac, zSpd, zCap);
                zombieBannerLbl.ForeColor = Color.FromArgb(165, 32, 32);
                zombieBannerLbl.BackColor = Color.FromArgb(254, 235, 235);
            } else {
                zombieBannerLbl.Text = T("zombieOffHint");
                zombieBannerLbl.ForeColor = muted;
                zombieBannerLbl.BackColor = cardHeadBg;
            }
        }
    }

    void RebuildQuickAttackerDropdown() {
        if (cbQuickAttacker == null) return;
        bool prevSync = syncingQuick;
        syncingQuick = true;
        try {
            cbQuickAttacker.BeginUpdate();
            cbQuickAttacker.Items.Clear();
            if (quickModeKey == "off") {
                cbQuickAttacker.Enabled = true;
                string f1 = FactionDisplayName(EffectiveFactionOption(1));
                string f2 = FactionDisplayName(EffectiveFactionOption(2));
                cbQuickAttacker.Items.Add(string.Format(T("quickAtk1Fmt"), f1));
                cbQuickAttacker.Items.Add(string.Format(T("quickAtk2Fmt"), f2));
                cbQuickAttacker.SelectedIndex = (quickAttackerVal == 2) ? 1 : 0;
            } else {
                cbQuickAttacker.Enabled = false;
                cbQuickAttacker.Items.Add(T("quickNonOff"));
                cbQuickAttacker.SelectedIndex = 0;
            }
            cbQuickAttacker.EndUpdate();
        } finally {
            syncingQuick = prevSync;
        }
    }

    void RebuildQuickDropdowns() {
        if (cbQuickMap == null || cbQuickMode == null || cbQuickWeather == null) return;
        bool prevSync = syncingQuick;
        syncingQuick = true;
        try {
            // 1. Maps
            int mapIdx = 2; // carentan default
            cbQuickMap.BeginUpdate();
            cbQuickMap.Items.Clear();
            for (int i = 0; i < QuickMaps.Length; i++) {
                cbQuickMap.Items.Add(T("qMap_" + QuickMaps[i].Key));
                if (string.Equals(QuickMaps[i].Key, quickMapKey, StringComparison.OrdinalIgnoreCase)) mapIdx = i;
            }
            quickMapKey = QuickMaps[mapIdx].Key;
            cbQuickMap.SelectedIndex = mapIdx;
            cbQuickMap.EndUpdate();

            // 2. Modes available on selected map (ordered war -> off -> skir -> conq)
            quickModeKeys.Clear();
            string[] modeOrder = new[] { "war", "off", "skir", "conq" };
            foreach (string mk in modeOrder) {
                foreach (var l in QuickLayers) {
                    if (l.MapKey == quickMapKey && l.Mode == mk) { quickModeKeys.Add(mk); break; }
                }
            }
            int modeIdx = quickModeKeys.IndexOf(quickModeKey);
            if (modeIdx < 0) modeIdx = 0;
            quickModeKey = quickModeKeys[modeIdx];
            cbQuickMode.BeginUpdate();
            cbQuickMode.Items.Clear();
            foreach (string mk in quickModeKeys) cbQuickMode.Items.Add(T("qMode_" + mk));
            cbQuickMode.SelectedIndex = modeIdx;
            cbQuickMode.EndUpdate();

            // 3. Attacker (Offensive only)
            if (quickAttackerVal != 1 && quickAttackerVal != 2) quickAttackerVal = 1;
            RebuildQuickAttackerDropdown();

            // 4. Weather variants available on selected Map + Mode (+ Attacker)
            quickWeatherKeys.Clear();
            foreach (var l in QuickLayers) {
                if (l.MapKey != quickMapKey || l.Mode != quickModeKey) continue;
                if (quickModeKey == "off" && l.Attacker != quickAttackerVal) continue;
                if (!quickWeatherKeys.Contains(l.Weather)) quickWeatherKeys.Add(l.Weather);
            }
            int wthIdx = quickWeatherKeys.IndexOf(quickWeatherKey);
            if (wthIdx < 0) wthIdx = 0;
            quickWeatherKey = quickWeatherKeys[wthIdx];
            cbQuickWeather.BeginUpdate();
            cbQuickWeather.Items.Clear();
            foreach (string wk in quickWeatherKeys) cbQuickWeather.Items.Add(T("qWth_" + wk));
            cbQuickWeather.SelectedIndex = wthIdx;
            cbQuickWeather.EndUpdate();

            UpdateQuickPreviews();
        } finally {
            syncingQuick = prevSync;
        }
    }

    void LaunchQuickMatch() {
        update();
        if (session.Length > 0) {
            save();
            TrySyncSkipIntroGameIni();
            WriteQuickLaunchFile(false);
            send("travel|" + ResolvedQuickLayerPath());
            return;
        }
        if (IsGameRunning()) {
            save();
            TrySyncSkipIntroGameIni();
            WriteQuickLaunchFile(true);
            TopMost = true;
            lastFeedbackMode = "quickTravel";
            feedback.Text = T("fbQuickTravel");
            return;
        }
        string gameRoot, launcher;
        string err = ValidateLaunchEnvironment(out gameRoot, out launcher);
        if (err.Length > 0) {
            lastFeedbackMode = err;
            feedback.Text = T(err == "noGameRoot" ? "fbNoGameRoot" : "fbNoLauncher");
            MessageBox.Show(this, T(err == "noGameRoot" ? "msgNoGameRoot" : "msgNoLauncher"), T("bannerTitle"), MessageBoxButtons.OK, MessageBoxIcon.Warning);
            return;
        }
        save();
        TrySyncSkipIntroGameIni();
        WriteQuickLaunchFile(true);
        TopMost = true;
        EnsureHllUserSettingsGuard();
        Process.Start(new ProcessStartInfo(launcher) { WorkingDirectory = gameRoot, UseShellExecute = true });
        lastFeedbackMode = "launching";
        feedback.Text = T("fbLaunching");
    }

    void buildQuickTab() {
        var p = addTab("tabQuick");
        var left = card(p, 12, 10, 386, 464, "hdrQuickMap", null);

        Action triggerQuickSave = delegate {
            if (!suppressAutoSave && !syncingPerf && !syncingQuick && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        var chkQuickEn = new CheckBox {
            Text = T("lblQuickLaunchEn"), Checked = true, Bounds = new Rectangle(14, 42, 332, 23),
            ForeColor = ink, Font = new Font("Microsoft YaHei UI", 8.6f, FontStyle.Bold), UseMnemonic = false
        };
        left.Controls.Add(chkQuickEn);
        controls["QuickLaunchEnabled"] = chkQuickEn;
        refreshers.Add(delegate { chkQuickEn.Text = T("lblQuickLaunchEn"); });
        helpBadge(left, 350, 42, "tipQuickLaunchEn", false);
        bindTip(chkQuickEn, "tipQuickLaunchEn");
        chkQuickEn.CheckedChanged += delegate { triggerQuickSave(); };

        var chkSkipIntro = new CheckBox {
            Text = T("lblSkipIntroMovies"), Checked = true, Bounds = new Rectangle(14, 68, 332, 23),
            ForeColor = ink, Font = new Font("Microsoft YaHei UI", 8.6f), UseMnemonic = false
        };
        left.Controls.Add(chkSkipIntro);
        controls["SkipIntroMovies"] = chkSkipIntro;
        refreshers.Add(delegate { chkSkipIntro.Text = T("lblSkipIntroMovies"); });
        helpBadge(left, 350, 68, "tipSkipIntroMovies", false);
        bindTip(chkSkipIntro, "tipSkipIntroMovies");
        chkSkipIntro.CheckedChanged += delegate {
            if (!suppressAutoSave && !syncingPerf && !syncingQuick) {
                TrySyncSkipIntroGameIni();
                triggerQuickSave();
            }
        };

        var qSep1 = new Panel { Bounds = new Rectangle(14, 96, 358, 1), BackColor = cardBorder };
        left.Controls.Add(qSep1);

        var lblMap = locLabel(left, "lblQuickMap", 14, 103, 330, 19, ink, 8.9f, false);
        helpBadge(left, 350, 102, "tipQuickMap", false);
        cbQuickMap = mkCombo(left, 14, 125, 358);
        cbQuickMap.Font = new Font("Microsoft YaHei UI", 8.9f);
        bindTip(lblMap, "tipQuickMap");
        bindTip(cbQuickMap, "tipQuickMap");

        var lblMode = locLabel(left, "lblQuickMode", 14, 156, 330, 19, ink, 8.9f, false);
        helpBadge(left, 350, 155, "tipQuickMode", false);
        cbQuickMode = mkCombo(left, 14, 178, 358);
        cbQuickMode.Font = new Font("Microsoft YaHei UI", 8.9f);
        bindTip(lblMode, "tipQuickMode");
        bindTip(cbQuickMode, "tipQuickMode");

        var lblAtk = locLabel(left, "lblQuickAttacker", 14, 209, 330, 19, ink, 8.9f, false);
        helpBadge(left, 350, 208, "tipQuickAttacker", false);
        cbQuickAttacker = mkCombo(left, 14, 231, 358);
        cbQuickAttacker.Font = new Font("Microsoft YaHei UI", 8.9f);
        bindTip(lblAtk, "tipQuickAttacker");
        bindTip(cbQuickAttacker, "tipQuickAttacker");

        var lblWth = locLabel(left, "lblQuickWeather", 14, 262, 330, 19, ink, 8.9f, false);
        helpBadge(left, 350, 261, "tipQuickWeather", false);
        cbQuickWeather = mkCombo(left, 14, 284, 358);
        cbQuickWeather.Font = new Font("Microsoft YaHei UI", 8.9f);
        bindTip(lblWth, "tipQuickWeather");
        bindTip(cbQuickWeather, "tipQuickWeather");

        quickLayerPreviewLbl = new Label {
            Bounds = new Rectangle(14, 319, 358, 48),
            BackColor = cardHeadBg, ForeColor = muted,
            BorderStyle = BorderStyle.FixedSingle,
            Padding = new Padding(6, 4, 6, 4),
            TextAlign = ContentAlignment.MiddleLeft,
            Font = new Font("Microsoft YaHei UI", 8.0f),
            UseMnemonic = false
        };
        left.Controls.Add(quickLayerPreviewLbl);

        btnQuickLaunch = locButton(left, "btnQuickLaunch", 14, 378, 330, 42, true, LaunchQuickMatch);
        btnQuickLaunch.Font = new Font("Microsoft YaHei UI", 9.8f, FontStyle.Bold);
        helpBadge(left, 350, 388, "tipQuickLaunch", false);
        bindTip(btnQuickLaunch, "tipQuickLaunch");

        var qHint = locLabel(left, "quickLaunchHint", 14, 426, 358, 30, muted, 8.0f, false);
        qHint.TextAlign = ContentAlignment.MiddleLeft;

        // Right Top Card: Custom Faction Matchup (compact 2-column faction pickers + 1-row presets)
        var rightFac = card(p, 410, 10, 474, 174, "hdrQuickFactions", null);

        quickNativeFactionLbl = new Label {
            Bounds = new Rectangle(14, 41, 446, 20),
            BackColor = cardHeadBg, ForeColor = ink,
            BorderStyle = BorderStyle.FixedSingle,
            TextAlign = ContentAlignment.MiddleCenter,
            Font = new Font("Microsoft YaHei UI", 8.2f, FontStyle.Bold),
            UseMnemonic = false
        };
        rightFac.Controls.Add(quickNativeFactionLbl);

        Action<string, string, string, int> factionCol = delegate(string key, string lKey, string tKey, int px) {
            var lbl = locLabel(rightFac, lKey, px, 66, 192, 18, ink, 8.2f, false);
            helpBadge(rightFac, px + 196, 64, tKey, false);
            var cb = locCombo(rightFac, "factionItems", px, 88, 218, 0);
            cb.Font = new Font("Microsoft YaHei UI", 8.3f);
            controls[key] = cb;
            bindTip(lbl, tKey);
            bindTip(cb, tKey);
        };
        factionCol("FactionTeam1", "lblFactionTeam1", "tipFactionTeam1", 14);
        factionCol("FactionTeam2", "lblFactionTeam2", "tipFactionTeam2", 242);

        Action<int, int> applyFactionPreset = delegate(int f1, int f2) {
            syncingQuick = true;
            try {
                ((ComboBox)controls["FactionTeam1"]).SelectedIndex = Math.Max(0, Math.Min(6, f1));
                ((ComboBox)controls["FactionTeam2"]).SelectedIndex = Math.Max(0, Math.Min(6, f2));
                RebuildQuickAttackerDropdown();
                UpdateQuickPreviews();
            } finally {
                syncingQuick = false;
            }
            if (!suppressAutoSave && !syncingPerf) {
                if (session.Length > 0) {
                    try { save(); } catch (Exception) { }
                } else {
                    dirtySettings = true;
                }
            }
        };

        btnFacReset = locButton(rightFac, "btnFacReset", 14, 117, 107, 23, false, delegate { applyFactionPreset(0, 0); });
        btnFacReset.Font = new Font("Microsoft YaHei UI", 8.1f);
        btnFacSwap = locButton(rightFac, "btnFacSwap", 127, 117, 107, 23, false, delegate {
            int cur1 = EffectiveFactionOption(1);
            int cur2 = EffectiveFactionOption(2);
            applyFactionPreset(cur2, cur1);
        });
        btnFacSwap.Font = new Font("Microsoft YaHei UI", 8.1f);
        btnFacUsRus = locButton(rightFac, "btnFacUsRus", 240, 117, 107, 23, false, delegate { applyFactionPreset(2, 3); });
        btnFacUsRus.Font = new Font("Microsoft YaHei UI", 8.1f);
        btnFacUkRus = locButton(rightFac, "btnFacUkRus", 353, 117, 107, 23, false, delegate { applyFactionPreset(4, 3); });
        btnFacUkRus.Font = new Font("Microsoft YaHei UI", 8.1f);

        quickMatchupLbl = new Label {
            Bounds = new Rectangle(14, 144, 446, 22),
            BackColor = accentLight, ForeColor = accent,
            BorderStyle = BorderStyle.FixedSingle,
            TextAlign = ContentAlignment.MiddleCenter,
            Font = new Font("Microsoft YaHei UI", 8.3f, FontStyle.Bold),
            UseMnemonic = false
        };
        rightFac.Controls.Add(quickMatchupLbl);

        // Right Bottom Card: Dedicated Special Gameplay Modes (474x282) — Equal 3-Way Switcher + Strictly Identical Twin Sub-Cards
        var rightModes = card(p, 410, 192, 474, 282, "hdrSpecialModes", null);

        // Hidden synced TankBattleMode CheckBox (keeps solo.ini compatibility & mutual exclusivity rock-solid)
        chkTankBattleHidden = new CheckBox { Checked = false };
        controls["TankBattleMode"] = chkTankBattleHidden;

        // Row 1: 3 Strictly Equal Mode Switcher Pills (144x25 each, 7px gap)
        btnModeNormal = new Button {
            Text = T("modeBtnNormal"), Bounds = new Rectangle(14, 40, 144, 25), FlatStyle = FlatStyle.Flat,
            BackColor = accent, ForeColor = Color.White, Font = new Font("Microsoft YaHei UI", 8.5f, FontStyle.Bold),
            Cursor = Cursors.Hand, UseMnemonic = false
        };
        btnModeNormal.FlatAppearance.BorderColor = accent;
        rightModes.Controls.Add(btnModeNormal);
        refreshers.Add(delegate { btnModeNormal.Text = T("modeBtnNormal"); });

        btnModeZombie = new Button {
            Text = T("modeBtnZombie"), Bounds = new Rectangle(165, 40, 144, 25), FlatStyle = FlatStyle.Flat,
            BackColor = Color.White, ForeColor = ink, Font = new Font("Microsoft YaHei UI", 8.5f),
            Cursor = Cursors.Hand, UseMnemonic = false
        };
        btnModeZombie.FlatAppearance.BorderColor = Color.FromArgb(192, 206, 202);
        rightModes.Controls.Add(btnModeZombie);
        refreshers.Add(delegate { btnModeZombie.Text = T("modeBtnZombie"); });
        bindTip(btnModeZombie, "tipZombieTeam");

        btnModeTankBattle = new Button {
            Text = T("modeBtnTankBattle"), Bounds = new Rectangle(316, 40, 144, 25), FlatStyle = FlatStyle.Flat,
            BackColor = Color.White, ForeColor = ink, Font = new Font("Microsoft YaHei UI", 8.5f),
            Cursor = Cursors.Hand, UseMnemonic = false
        };
        btnModeTankBattle.FlatAppearance.BorderColor = Color.FromArgb(192, 206, 202);
        rightModes.Controls.Add(btnModeTankBattle);
        refreshers.Add(delegate { btnModeTankBattle.Text = T("modeBtnTankBattle"); });
        bindTip(btnModeTankBattle, "tipTankBattleMode");

        // Row 2: Two Strictly Identical Twin Sub-Cards (218x134 each) side-by-side
        // --- Left Twin Sub-Card: Zombie Mod ---
        zombieSubCard = new Panel {
            Bounds = new Rectangle(14, 69, 218, 134),
            BackColor = Color.FromArgb(250, 251, 251),
            Cursor = Cursors.Hand
        };
        zombieSubCard.Paint += delegate(object s, PaintEventArgs e) {
            Color bc = zombieCardActiveVisual ? Color.FromArgb(198, 48, 44) : Color.FromArgb(210, 220, 218);
            int bw = zombieCardActiveVisual ? 2 : 1;
            using (var pen = new Pen(bc, bw)) {
                e.Graphics.DrawRectangle(pen, bw / 2, bw / 2, zombieSubCard.Width - bw, zombieSubCard.Height - bw);
            }
        };
        rightModes.Controls.Add(zombieSubCard);

        zombieSubAccent = new Panel { Bounds = new Rectangle(1, 1, 216, 4), BackColor = Color.FromArgb(218, 184, 184) };
        zombieSubCard.Controls.Add(zombieSubAccent);

        var lblZCardTitle = locLabel(zombieSubCard, "cardZombieTitle", 10, 7, 114, 20, Color.FromArgb(158, 34, 34), 8.9f, true);
        lblZCardTitle.Cursor = Cursors.Hand;
        lblZombieStateBadge = new Label {
            Text = T("modeStateOff"), Bounds = new Rectangle(126, 8, 56, 18),
            BackColor = Color.FromArgb(232, 236, 235), ForeColor = muted,
            TextAlign = ContentAlignment.MiddleCenter,
            Font = new Font("Microsoft YaHei UI", 7.3f, FontStyle.Bold),
            Cursor = Cursors.Hand, UseMnemonic = false
        };
        zombieSubCard.Controls.Add(lblZombieStateBadge);
        helpBadge(zombieSubCard, 188, 7, "tipZombieTeam", false);
        bindTip(lblZCardTitle, "tipZombieTeam");
        bindTip(lblZombieStateBadge, "tipZombieTeam");

        var zDiv = new Panel { Bounds = new Rectangle(10, 31, 198, 1), BackColor = Color.FromArgb(228, 232, 231) };
        zombieSubCard.Controls.Add(zDiv);

        var cbZombie = locCombo(zombieSubCard, "zombieTeamItems", 10, 35, 198, 0);
        cbZombie.Font = new Font("Microsoft YaHei UI", 8.0f);
        controls["ZombieTeam"] = cbZombie;
        bindTip(cbZombie, "tipZombieTeam");

        var lblZSpd = locLabel(zombieSubCard, "lblZombieSpeed", 10, 62, 126, 19, ink, 8.2f, false);
        var numZSpd = new NumericUpDown {
            Minimum = 80, Maximum = 200, Value = 125, Increment = 5,
            Bounds = new Rectangle(140, 60, 68, 22), TextAlign = HorizontalAlignment.Right,
            Font = new Font("Microsoft YaHei UI", 8.3f)
        };
        zombieSubCard.Controls.Add(numZSpd);
        controls["ZombieSpeedPct"] = numZSpd;
        bindTip(lblZSpd, "tipZombieSpeed");
        bindTip(numZSpd, "tipZombieSpeed");

        var lblZCap = locLabel(zombieSubCard, "lblZombieCap", 10, 88, 126, 19, ink, 8.2f, false);
        var numZCap = new NumericUpDown {
            Minimum = 100, Maximum = 500, Value = 250, Increment = 25,
            Bounds = new Rectangle(140, 86, 68, 22), TextAlign = HorizontalAlignment.Right,
            Font = new Font("Microsoft YaHei UI", 8.3f)
        };
        zombieSubCard.Controls.Add(numZCap);
        controls["ZombieCapMult"] = numZCap;
        bindTip(lblZCap, "tipZombieCap");
        bindTip(numZCap, "tipZombieCap");

        var lblZTag = locLabel(zombieSubCard, "zombieTagShort", 10, 113, 198, 16, muted, 7.3f, false);
        lblZTag.Cursor = Cursors.Hand;
        bindTip(lblZTag, "tipZombieTeam");

        // --- Right Twin Sub-Card: Tank Battle (100% identical dimensions & visual symmetry to Zombie Mod) ---
        tankBattleSubCard = new Panel {
            Bounds = new Rectangle(242, 69, 218, 134),
            BackColor = Color.FromArgb(250, 251, 251),
            Cursor = Cursors.Hand
        };
        tankBattleSubCard.Paint += delegate(object s, PaintEventArgs e) {
            Color bc = tankBattleCardActiveVisual ? Color.FromArgb(26, 104, 174) : Color.FromArgb(210, 220, 218);
            int bw = tankBattleCardActiveVisual ? 2 : 1;
            using (var pen = new Pen(bc, bw)) {
                e.Graphics.DrawRectangle(pen, bw / 2, bw / 2, tankBattleSubCard.Width - bw, tankBattleSubCard.Height - bw);
            }
        };
        rightModes.Controls.Add(tankBattleSubCard);

        tankBattleSubAccent = new Panel { Bounds = new Rectangle(1, 1, 216, 4), BackColor = Color.FromArgb(182, 204, 224) };
        tankBattleSubCard.Controls.Add(tankBattleSubAccent);

        var lblTbCardTitle = locLabel(tankBattleSubCard, "cardTankBattleTitle", 10, 7, 114, 20, Color.FromArgb(20, 78, 128), 8.9f, true);
        lblTbCardTitle.Cursor = Cursors.Hand;
        lblTbStateBadge = new Label {
            Text = T("modeStateOff"), Bounds = new Rectangle(126, 8, 56, 18),
            BackColor = Color.FromArgb(232, 236, 235), ForeColor = muted,
            TextAlign = ContentAlignment.MiddleCenter,
            Font = new Font("Microsoft YaHei UI", 7.3f, FontStyle.Bold),
            Cursor = Cursors.Hand, UseMnemonic = false
        };
        tankBattleSubCard.Controls.Add(lblTbStateBadge);
        helpBadge(tankBattleSubCard, 188, 7, "tipTankBattleMode", false);
        bindTip(lblTbCardTitle, "tipTankBattleMode");
        bindTip(lblTbStateBadge, "tipTankBattleMode");

        var tbDiv = new Panel { Bounds = new Rectangle(10, 31, 198, 1), BackColor = Color.FromArgb(228, 232, 231) };
        tankBattleSubCard.Controls.Add(tbDiv);

        var cbTbDiff = locCombo(tankBattleSubCard, "tbDiffItems", 10, 35, 198, 1);
        cbTbDiff.Font = new Font("Microsoft YaHei UI", 8.0f);
        controls["TankBattleDifficulty"] = cbTbDiff;
        bindTip(cbTbDiff, "tipTbDifficulty");

        var lblTbT1 = locLabel(tankBattleSubCard, "lblTbT1", 10, 62, 34, 19, ink, 8.2f, false);
        var numTbBaseT1 = new NumericUpDown {
            Minimum = 1, Maximum = 999, Value = 5, Increment = 1,
            Bounds = new Rectangle(45, 60, 58, 22), TextAlign = HorizontalAlignment.Right,
            Font = new Font("Microsoft YaHei UI", 8.2f)
        };
        tankBattleSubCard.Controls.Add(numTbBaseT1);
        controls["TankBattleBaseTanksTeam1"] = numTbBaseT1;
        bindTip(lblTbT1, "tipTbBaseTanks");
        bindTip(numTbBaseT1, "tipTbBaseTanks");

        var lblTbT2 = locLabel(tankBattleSubCard, "lblTbT2", 110, 62, 34, 19, ink, 8.2f, false);
        var numTbBaseT2 = new NumericUpDown {
            Minimum = 1, Maximum = 999, Value = 5, Increment = 1,
            Bounds = new Rectangle(146, 60, 62, 22), TextAlign = HorizontalAlignment.Right,
            Font = new Font("Microsoft YaHei UI", 8.2f)
        };
        tankBattleSubCard.Controls.Add(numTbBaseT2);
        controls["TankBattleBaseTanksTeam2"] = numTbBaseT2;
        bindTip(lblTbT2, "tipTbBaseTanks");
        bindTip(numTbBaseT2, "tipTbBaseTanks");

        var lblTbMax = locLabel(tankBattleSubCard, "lblTbMaxTanks", 10, 88, 126, 19, ink, 8.2f, false);
        var numTbMax = new NumericUpDown {
            Minimum = 0, Maximum = 999, Value = 0, Increment = 1,
            Bounds = new Rectangle(140, 86, 68, 22), TextAlign = HorizontalAlignment.Right,
            Font = new Font("Microsoft YaHei UI", 8.3f)
        };
        tankBattleSubCard.Controls.Add(numTbMax);
        controls["TankBattleMaxTanks"] = numTbMax;
        bindTip(lblTbMax, "tipTbMaxTanks");
        bindTip(numTbMax, "tipTbMaxTanks");

        var lblTbTag = locLabel(tankBattleSubCard, "tankBattleTagShort", 10, 113, 198, 16, muted, 7.3f, false);
        lblTbTag.Cursor = Cursors.Hand;
        bindTip(lblTbTag, "tipTankBattleMode");

        // Row 3: Tank Battle Allowed Vehicle Classes Bar (5 Checkboxes, >= 1 required)
        tbTypesBar = new Panel {
            Bounds = new Rectangle(14, 206, 422, 25),
            BackColor = Color.FromArgb(250, 251, 251)
        };
        tbTypesBar.Paint += delegate(object s, PaintEventArgs e) {
            Color bc = tankBattleCardActiveVisual ? Color.FromArgb(90, 152, 208) : Color.FromArgb(214, 222, 220);
            using (var pen = new Pen(bc, 1)) {
                e.Graphics.DrawRectangle(pen, 0, 0, tbTypesBar.Width - 1, tbTypesBar.Height - 1);
            }
        };
        rightModes.Controls.Add(tbTypesBar);

        var lblTbTypes = locLabel(tbTypesBar, "lblTbTypes", 5, 3, 44, 19, Color.FromArgb(20, 78, 128), 7.8f, true);
        bindTip(lblTbTypes, "tipTbTypes");

        string[] tbTypeLabels = new[] { "lblTbTypeSpg", "lblTbTypeRecon", "lblTbTypeLight", "lblTbTypeMedium", "lblTbTypeHeavy" };
        int[] tbTypeXs = new[] { 50, 129, 202, 271, 344 };
        int[] tbTypeWs = new[] { 78,  72,  68,  72,  74 };
        for (int ti = 0; ti < TbVehicleTypeKeys.Length; ti++) {
            string tKey = TbVehicleTypeKeys[ti];
            string lKey = tbTypeLabels[ti];
            var chkType = new CheckBox {
                Text = T(lKey), Checked = true,
                Bounds = new Rectangle(tbTypeXs[ti], 2, tbTypeWs[ti], 21),
                ForeColor = ink, Font = new Font("Microsoft YaHei UI", 7.8f),
                UseMnemonic = false
            };
            tbTypesBar.Controls.Add(chkType);
            controls[tKey] = chkType;
            refreshers.Add(delegate { chkType.Text = T(lKey); });
            bindTip(chkType, "tipTbTypes");
            chkType.CheckedChanged += delegate {
                if (syncingQuick) return;
                if (!chkType.Checked) {
                    int checkedCnt = 0;
                    foreach (string k2 in TbVehicleTypeKeys) {
                        Control c2;
                        if (controls.TryGetValue(k2, out c2) && c2 is CheckBox && ((CheckBox)c2).Checked) checkedCnt++;
                    }
                    if (checkedCnt <= 0) {
                        syncingQuick = true;
                        try { chkType.Checked = true; } finally { syncingQuick = false; }
                        if (feedback != null) feedback.Text = T("fbTbNeedOneType");
                        return;
                    }
                }
                UpdateQuickPreviews();
                triggerQuickSave();
            };
        }
        helpBadge(rightModes, 438, 207, "tipTbTypes", false);

        // Row 4: Shared Vehicle Repair Toggle + Help Badge
        var chkFastRepair = new CheckBox {
            Text = T("lblFastVehicleRepair"), Checked = false, Bounds = new Rectangle(14, 234, 418, 20),
            ForeColor = ink, Font = new Font("Microsoft YaHei UI", 8.3f), UseMnemonic = false
        };
        rightModes.Controls.Add(chkFastRepair);
        controls["FastVehicleRepair"] = chkFastRepair;
        refreshers.Add(delegate { chkFastRepair.Text = T("lblFastVehicleRepair"); });
        helpBadge(rightModes, 438, 233, "tipFastVehicleRepair", false);
        bindTip(chkFastRepair, "tipFastVehicleRepair");

        // Row 5: Live Active Mode Status Banner
        zombieBannerLbl = new Label {
            Bounds = new Rectangle(14, 257, 446, 20),
            BackColor = cardHeadBg, ForeColor = muted,
            BorderStyle = BorderStyle.FixedSingle,
            TextAlign = ContentAlignment.MiddleCenter,
            Font = new Font("Microsoft YaHei UI", 7.8f, FontStyle.Bold),
            UseMnemonic = false
        };
        rightModes.Controls.Add(zombieBannerLbl);
        bindTip(zombieBannerLbl, "tipTankBattleMode");

        // Mode Activation Helpers (100% mutually exclusive between Normal / Zombie / Tank Battle)
        Action activateNormalMode = delegate {
            syncingQuick = true;
            try {
                chkTankBattleHidden.Checked = false;
                cbZombie.SelectedIndex = 0;
            } finally { syncingQuick = false; }
            UpdateQuickPreviews();
            triggerQuickSave();
        };
        Action activateZombieMode = delegate {
            syncingQuick = true;
            try {
                chkTankBattleHidden.Checked = false;
                if (cbZombie.SelectedIndex <= 0) {
                    cbZombie.SelectedIndex = (lastZombieTeamChoice == 2) ? 2 : 1;
                }
            } finally { syncingQuick = false; }
            UpdateQuickPreviews();
            triggerQuickSave();
        };
        Action activateTankBattleMode = delegate {
            syncingQuick = true;
            try {
                cbZombie.SelectedIndex = 0;
                chkTankBattleHidden.Checked = true;
                chkFastRepair.Checked = true;
            } finally { syncingQuick = false; }
            UpdateQuickPreviews();
            triggerQuickSave();
        };

        btnModeNormal.Click += delegate { activateNormalMode(); };
        btnModeZombie.Click += delegate { activateZombieMode(); };
        btnModeTankBattle.Click += delegate { activateTankBattleMode(); };

        // Clicking either twin card surface / title / badge / tagline activates that mode
        EventHandler onZombieCardClick = delegate { activateZombieMode(); };
        zombieSubCard.Click += onZombieCardClick;
        zombieSubAccent.Click += onZombieCardClick;
        lblZCardTitle.Click += onZombieCardClick;
        lblZombieStateBadge.Click += onZombieCardClick;
        lblZTag.Click += onZombieCardClick;

        EventHandler onTankCardClick = delegate { activateTankBattleMode(); };
        tankBattleSubCard.Click += onTankCardClick;
        tankBattleSubAccent.Click += onTankCardClick;
        lblTbCardTitle.Click += onTankCardClick;
        lblTbStateBadge.Click += onTankCardClick;
        lblTbTag.Click += onTankCardClick;
        tbTypesBar.Click += onTankCardClick;
        lblTbTypes.Click += onTankCardClick;

        cbZombie.SelectedIndexChanged += delegate {
            if (syncingQuick) return;
            if (cbZombie.SelectedIndex > 0 && chkTankBattleHidden.Checked) {
                syncingQuick = true;
                try { chkTankBattleHidden.Checked = false; } finally { syncingQuick = false; }
            }
            UpdateQuickPreviews();
            triggerQuickSave();
        };
        chkTankBattleHidden.CheckedChanged += delegate {
            if (syncingQuick) return;
            if (chkTankBattleHidden.Checked) {
                syncingQuick = true;
                try {
                    if (cbZombie.SelectedIndex != 0) cbZombie.SelectedIndex = 0;
                    chkFastRepair.Checked = true;
                } finally { syncingQuick = false; }
            }
            UpdateQuickPreviews();
            triggerQuickSave();
        };
        cbTbDiff.SelectedIndexChanged += delegate {
            if (syncingQuick) return;
            UpdateQuickPreviews();
            triggerQuickSave();
        };
        numTbBaseT1.ValueChanged += delegate {
            if (syncingQuick) return;
            UpdateQuickPreviews();
            triggerQuickSave();
        };
        numTbBaseT2.ValueChanged += delegate {
            if (syncingQuick) return;
            UpdateQuickPreviews();
            triggerQuickSave();
        };
        numTbMax.ValueChanged += delegate {
            if (syncingQuick) return;
            UpdateQuickPreviews();
            triggerQuickSave();
        };
        chkFastRepair.CheckedChanged += delegate {
            if (syncingQuick) return;
            triggerQuickSave();
        };
        numZSpd.ValueChanged += delegate {
            if (syncingQuick) return;
            UpdateQuickPreviews();
            triggerQuickSave();
        };
        numZCap.ValueChanged += delegate {
            if (syncingQuick) return;
            UpdateQuickPreviews();
            triggerQuickSave();
        };

        // Wire cascaded dropdown events
        cbQuickMap.SelectedIndexChanged += delegate {
            if (syncingQuick) return;
            int idx = cbQuickMap.SelectedIndex;
            if (idx >= 0 && idx < QuickMaps.Length) {
                quickMapKey = QuickMaps[idx].Key;
                RebuildQuickDropdowns();
                triggerQuickSave();
            }
        };
        cbQuickMode.SelectedIndexChanged += delegate {
            if (syncingQuick) return;
            int idx = cbQuickMode.SelectedIndex;
            if (idx >= 0 && idx < quickModeKeys.Count) {
                quickModeKey = quickModeKeys[idx];
                RebuildQuickDropdowns();
                triggerQuickSave();
            }
        };
        cbQuickAttacker.SelectedIndexChanged += delegate {
            if (syncingQuick || quickModeKey != "off") return;
            quickAttackerVal = (cbQuickAttacker.SelectedIndex == 1) ? 2 : 1;
            RebuildQuickDropdowns();
            triggerQuickSave();
        };
        cbQuickWeather.SelectedIndexChanged += delegate {
            if (syncingQuick) return;
            int idx = cbQuickWeather.SelectedIndex;
            if (idx >= 0 && idx < quickWeatherKeys.Count) {
                quickWeatherKey = quickWeatherKeys[idx];
                UpdateQuickPreviews();
                triggerQuickSave();
            }
        };
        foreach (string fk in new[] { "FactionTeam1", "FactionTeam2" }) {
            ((ComboBox)controls[fk]).SelectedIndexChanged += delegate {
                if (syncingQuick) return;
                RebuildQuickAttackerDropdown();
                UpdateQuickPreviews();
                triggerQuickSave();
            };
        }

        refreshers.Add(delegate { RebuildQuickDropdowns(); });
        RebuildQuickDropdowns();
    }

    void buildMatchTab() {
        var p = addTab("tabMatch");
        var left = card(p, 16, 14, 424, 452, "hdrInfantry", null);
        Action<string, string, string, int, int, int, int, int> matchNum = delegate(string key, string lKey, string tKey, int py, int lo, int hi, int val, int inc) {
            var lbl = locLabel(left, lKey, 16, py, 250, 24, ink, 9.2f, false);
            var n = new NumericUpDown {
                Minimum = lo, Maximum = hi, Value = val, Increment = inc,
                Bounds = new Rectangle(272, py, 94, 24), TextAlign = HorizontalAlignment.Right,
                Font = new Font("Microsoft YaHei UI", 9.2f)
            };
            left.Controls.Add(n);
            controls[key] = n;
            helpBadge(left, 376, py + 1, tKey, false);
            bindTip(lbl, tKey);
            bindTip(n, tKey);
        };
        matchNum("Friendly", "lblFriendly", "tipFriendly", 40, 0, 9999, 25, 1);
        matchNum("Enemy", "lblEnemy", "tipEnemy", 66, 0, 9999, 25, 1);
        var nFriendly = (NumericUpDown)controls["Friendly"];
        var nEnemy = (NumericUpDown)controls["Enemy"];
        botTotalLbl = mkLabel(left, "", 16, 91, 386, 34, muted, 8.4f, false);
        botTotalLbl.TextAlign = ContentAlignment.TopLeft;
        bindTip(botTotalLbl, "tipFriendly");
        Action updateBotTotal = delegate {
            int total = (int)nFriendly.Value + (int)nEnemy.Value;
            botTotalLbl.Text = string.Format(T("botTotalFmt"), total);
            botTotalLbl.ForeColor = total > 120 ? Color.FromArgb(168, 72, 28) : muted;
        };
        botCapSaveTimer.Tick += delegate {
            botCapSaveTimer.Stop();
            if (!suppressAutoSave && session.Length > 0) {
                try { save(); } catch (Exception) { }
            }
        };
        Action scheduleBotCapSave = delegate {
            if (!suppressAutoSave && !syncingPerf) {
                dirtySettings = true;
                if (session.Length > 0) {
                    botCapSaveTimer.Stop();
                    botCapSaveTimer.Start();
                }
            }
        };
        scheduleBotCapSaveFn = scheduleBotCapSave;
        nFriendly.ValueChanged += delegate {
            if (syncingBotCap) return;
            updateBotTotal();
            scheduleBotCapSave();
        };
        nEnemy.ValueChanged += delegate {
            if (syncingBotCap) return;
            updateBotTotal();
            scheduleBotCapSave();
        };
        refreshers.Add(updateBotTotal);
        updateBotTotal();

        var diffLbl = locLabel(left, "lblDifficulty", 16, 127, 352, 20, ink, 9.2f, false);
        helpBadge(left, 376, 126, "tipDifficulty", false);
        var diffBar = new TrackBar {
            Minimum = 40, Maximum = 300, Value = 140, TickFrequency = 20, SmallChange = 10, LargeChange = 20,
            AutoSize = false, Bounds = new Rectangle(12, 149, 276, 24), BackColor = Color.White
        };
        var diffNum = mkNum(left, 294, 149, 104, 40, 300, 140, 10);
        diffNum.Font = new Font("Microsoft YaHei UI", 9.2f);
        var diffTierLbl = new Label {
            Bounds = new Rectangle(16, 175, 382, 21),
            TextAlign = ContentAlignment.MiddleCenter,
            Font = new Font("Microsoft YaHei UI", 8.4f, FontStyle.Bold),
            BorderStyle = BorderStyle.FixedSingle,
            UseMnemonic = false
        };
        left.Controls.Add(diffBar);
        left.Controls.Add(diffTierLbl);
        controls["Difficulty"] = diffNum;
        bindTip(diffLbl, "tipDifficulty");
        bindTip(diffBar, "tipDifficulty");
        bindTip(diffNum, "tipDifficulty");
        bindTip(diffTierLbl, "tipDifficulty");
        Action updateDiffTier = delegate {
            int v = (int)diffNum.Value;
            if (v <= 100) {
                diffTierLbl.Text = T("diffTier0");
                diffTierLbl.ForeColor = muted;
                diffTierLbl.BackColor = cardHeadBg;
            } else if (v <= 160) {
                diffTierLbl.Text = T("diffTier1");
                diffTierLbl.ForeColor = accent;
                diffTierLbl.BackColor = accentLight;
            } else if (v <= 220) {
                diffTierLbl.Text = T("diffTier2");
                diffTierLbl.ForeColor = Color.FromArgb(24, 90, 158);
                diffTierLbl.BackColor = Color.FromArgb(232, 241, 252);
            } else if (v <= 260) {
                diffTierLbl.Text = T("diffTier3");
                diffTierLbl.ForeColor = Color.FromArgb(168, 72, 28);
                diffTierLbl.BackColor = Color.FromArgb(253, 239, 230);
            } else {
                diffTierLbl.Text = T("diffTier4");
                diffTierLbl.ForeColor = Color.FromArgb(168, 24, 24);
                diffTierLbl.BackColor = Color.FromArgb(254, 232, 232);
            }
        };
        diffBar.Scroll += delegate {
            int snapped = ((diffBar.Value + 5) / 10) * 10;
            snapped = Math.Max(40, Math.Min(300, snapped));
            if (diffBar.Value != snapped) diffBar.Value = snapped;
        };
        diffBar.ValueChanged += delegate {
            if ((int)diffNum.Value != diffBar.Value) diffNum.Value = diffBar.Value;
            updateDiffTier();
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };
        diffNum.ValueChanged += delegate {
            int v = (int)diffNum.Value;
            if (diffBar.Value != v) diffBar.Value = v;
            updateDiffTier();
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };
        refreshers.Add(updateDiffTier);
        updateDiffTier();

        var fireRateLbl = locLabel(left, "lblBotFireRate", 16, 200, 352, 20, ink, 9.2f, false);
        helpBadge(left, 376, 199, "tipBotFireRate", false);
        fireRateBar = new TrackBar {
            Minimum = 25, Maximum = 300, Value = 100, TickFrequency = 25, SmallChange = 25, LargeChange = 25,
            AutoSize = false, Bounds = new Rectangle(12, 222, 276, 24), BackColor = Color.White
        };
        var fireRateNum = mkNum(left, 294, 222, 104, 25, 300, 100, 25);
        fireRateNum.Font = new Font("Microsoft YaHei UI", 9.2f);
        left.Controls.Add(fireRateBar);
        controls["BotFireRate"] = fireRateNum;
        bindTip(fireRateLbl, "tipBotFireRate");
        bindTip(fireRateBar, "tipBotFireRate");
        bindTip(fireRateNum, "tipBotFireRate");
        fireRateBar.Scroll += delegate {
            int snapped = ((fireRateBar.Value + 12) / 25) * 25;
            snapped = Math.Max(25, Math.Min(300, snapped));
            if (fireRateBar.Value != snapped) fireRateBar.Value = snapped;
        };
        fireRateBar.ValueChanged += delegate {
            if ((int)fireRateNum.Value != fireRateBar.Value) fireRateNum.Value = fireRateBar.Value;
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };
        fireRateNum.ValueChanged += delegate {
            int v = (int)fireRateNum.Value;
            if (fireRateBar.Value != v) fireRateBar.Value = v;
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        var burstLbl = locLabel(left, "lblAutoBurst", 16, 250, 152, 23, ink, 9.0f, false);
        var burstCb = locCombo(left, "autoBurstItems", 170, 249, 200, 4);
        burstCb.Font = new Font("Microsoft YaHei UI", 8.8f);
        burstCb.DropDownWidth = 246;
        controls["AutoBurstInterval"] = burstCb;
        helpBadge(left, 376, 250, "tipAutoBurst", false);
        bindTip(burstLbl, "tipAutoBurst");
        bindTip(burstCb, "tipAutoBurst");
        burstCb.SelectedIndexChanged += delegate {
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        matchNum("BotHealth", "lblBotHealth", "tipBotHealth", 277, 10, 500, 100, 10);
        ((NumericUpDown)controls["BotHealth"]).ValueChanged += delegate {
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        Action<string, string, string, string, int, int> matchComboBlock = delegate(string key, string lKey, string tKey, string iKey, int py, int defIdx) {
            var lbl = locLabel(left, lKey, 16, py + 1, 352, 20, ink, 9.1f, false);
            helpBadge(left, 376, py, tKey, false);
            var cb = locCombo(left, iKey, 16, py + 23, 382, defIdx);
            cb.Font = new Font("Microsoft YaHei UI", 9.1f);
            controls[key] = cb;
            bindTip(lbl, tKey);
            bindTip(cb, tKey);
        };
        matchComboBlock("BotAmmo", "lblBotAmmo", "tipBotAmmo", "botAmmoItems", 303, 1);
        matchComboBlock("AtAmmo", "lblAtAmmo", "tipAtAmmo", "atAmmoItems", 354, 1);
        foreach (string ak in new[] { "BotAmmo", "AtAmmo" }) {
            ((ComboBox)controls[ak]).SelectedIndexChanged += delegate {
                if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
            };
        }

        var chkForbidAt = new CheckBox {
            Text = T("lblForbidAiAt"), Checked = false, Bounds = new Rectangle(16, 408, 352, 24),
            ForeColor = ink, Font = new Font("Microsoft YaHei UI", 9.0f), UseMnemonic = false
        };
        left.Controls.Add(chkForbidAt);
        controls["ForbidAiAtWeapons"] = chkForbidAt;
        refreshers.Add(delegate { chkForbidAt.Text = T("lblForbidAiAt"); });
        helpBadge(left, 376, 409, "tipForbidAiAt", false);
        bindTip(chkForbidAt, "tipForbidAiAt");
        Action syncAtAmmoEnabled = delegate {
            Control atCtrl;
            if (controls.TryGetValue("AtAmmo", out atCtrl)) {
                atCtrl.Enabled = !chkForbidAt.Checked;
            }
        };
        syncAtAmmoEnabledFn = syncAtAmmoEnabled;
        syncAtAmmoEnabled();
        chkForbidAt.CheckedChanged += delegate {
            syncAtAmmoEnabled();
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        var right = card(p, 456, 14, 424, 452, "hdrTimers", null);
        Action<string, string, string, int, int, int, int, int> timerNum = delegate(string key, string lKey, string tKey, int py, int lo, int hi, int val, int inc) {
            var lbl = locLabel(right, lKey, 16, py, 250, 22, ink, 9.0f, false);
            var n = new NumericUpDown {
                Minimum = lo, Maximum = hi, Value = val, Increment = inc,
                Bounds = new Rectangle(272, py, 94, 23), TextAlign = HorizontalAlignment.Right,
                Font = new Font("Microsoft YaHei UI", 9.0f)
            };
            right.Controls.Add(n);
            controls[key] = n;
            helpBadge(right, 376, py, tKey, false);
            bindTip(lbl, tKey);
            bindTip(n, tKey);
        };
        Action<string, string, string, int, bool> timerTog = delegate(string key, string lKey, string tKey, int py, bool val) {
            var q = new CheckBox {
                Text = T(lKey), Checked = val, Bounds = new Rectangle(16, py, 352, 22),
                ForeColor = ink, Font = new Font("Microsoft YaHei UI", 8.9f), UseMnemonic = false
            };
            right.Controls.Add(q);
            controls[key] = q;
            refreshers.Add(delegate { q.Text = T(lKey); });
            helpBadge(right, 376, py, tKey, false);
            bindTip(q, tKey);
        };

        timerNum("Warfare", "lblWarfare", "tipWarfare", 38, 0, 360, 0, 5);
        timerNum("Offensive", "lblOffensive", "tipOffensive", 61, 0, 180, 0, 5);
        timerNum("Skirmish", "lblSkirmish", "tipSkirmish", 84, 0, 180, 0, 5);
        timerNum("Capture", "lblCapture", "tipCapture", 107, 0, 900, 0, 5);
        timerNum("BotRespawn", "lblBotRespawn", "tipBotRespawn", 130, 1, 60, 5, 1);
        foreach (string tk in new[] { "Warfare", "Offensive", "Skirmish", "Capture", "BotRespawn" }) {
            ((NumericUpDown)controls[tk]).ValueChanged += delegate {
                if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
            };
        }

        var grSep = new Panel { Bounds = new Rectangle(16, 156, 382, 1), BackColor = cardBorder };
        right.Controls.Add(grSep);

        timerTog("OffFlankGR", "lblOffFlankGR", "tipOffFlankGR", 160, true);
        timerNum("OffFlankGRSec", "lblOffFlankGRSec", "tipOffFlankGRSec", 183, 30, 900, 300, 15);
        Action syncOffFlankGrSecEnabled = delegate {
            Control secCtrl;
            if (controls.TryGetValue("OffFlankGRSec", out secCtrl)) {
                secCtrl.Enabled = ((CheckBox)controls["OffFlankGR"]).Checked;
            }
        };
        syncOffFlankGrSecEnabledFn = syncOffFlankGrSecEnabled;
        syncOffFlankGrSecEnabled();
        ((CheckBox)controls["OffFlankGR"]).CheckedChanged += delegate {
            syncOffFlankGrSecEnabled();
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };
        ((NumericUpDown)controls["OffFlankGRSec"]).ValueChanged += delegate {
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        timerTog("DefSpGrRespawn", "lblDefSpGrRespawn", "tipDefSpGrRespawn", 208, true);
        timerNum("DefSpGrRespawnSec", "lblDefSpGrRespawnSec", "tipDefSpGrRespawnSec", 231, 30, 900, 120, 15);
        Action syncDefSpGrSecEnabled = delegate {
            Control secCtrl;
            if (controls.TryGetValue("DefSpGrRespawnSec", out secCtrl)) {
                secCtrl.Enabled = ((CheckBox)controls["DefSpGrRespawn"]).Checked;
            }
        };
        syncDefSpGrSecEnabledFn = syncDefSpGrSecEnabled;
        syncDefSpGrSecEnabled();
        ((CheckBox)controls["DefSpGrRespawn"]).CheckedChanged += delegate {
            syncDefSpGrSecEnabled();
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };
        ((NumericUpDown)controls["DefSpGrRespawnSec"]).ValueChanged += delegate {
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        timerNum("DefRearGrDist", "lblDefRearGrDist", "tipDefRearGrDist", 256, 30, 300, 100, 10);
        ((NumericUpDown)controls["DefRearGrDist"]).ValueChanged += delegate {
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        timerTog("AllowBombTankDestroyGR", "lblAllowBombTankDestroyGR", "tipAllowBombTankDestroyGR", 281, true);
        ((CheckBox)controls["AllowBombTankDestroyGR"]).CheckedChanged += delegate {
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        var timerNoteSep = new Panel { Bounds = new Rectangle(16, 306, 382, 1), BackColor = cardBorder };
        right.Controls.Add(timerNoteSep);

        var stLbl = locLabel(right, "lblBattlePresets", 16, 312, 96, 24, ink, 8.6f, true);
        var stCb = locCombo(right, "battlePresetItems", 114, 311, 174, 0);
        stCb.Font = new Font("Microsoft YaHei UI", 8.4f);
        stCb.DropDownWidth = 310;
        var stBtn = locButton(right, "btnApplyStyle", 292, 310, 78, 25, false, delegate {
            int idx = stCb.SelectedIndex;
            if (idx >= 0) ApplyBattleStylePreset(idx);
        });
        stBtn.Font = new Font("Microsoft YaHei UI", 8.2f);
        helpBadge(right, 376, 312, "tipBattlePresets", false);
        bindTip(stLbl, "tipBattlePresets");
        bindTip(stCb, "tipBattlePresets");
        bindTip(stBtn, "tipBattlePresets");

        var noteLbl = locLabel(right, "timerHint", 16, 342, 392, 104, muted, 8.0f, false);
        noteLbl.TextAlign = ContentAlignment.TopLeft;
    }

    internal void ApplyBattleStylePreset(int styleId) {
        // 0=Balanced, 1=Combined Arms, 2=Trench Assault, 3=Grand Frontline
        int friendly = 25, enemy = 25, diff = 140, fireRate = 100, respawn = 12;
        int maxTeam = 2, maxGlobal = 4, flankSec = 240;
        bool tanks = true, spg = true, ignoreArmor = false, armBal = true;
        if (styleId == 1) {
            friendly = 40; enemy = 40; diff = 160; fireRate = 100; respawn = 12;
            maxTeam = 3; maxGlobal = 6; flankSec = 180; ignoreArmor = false; armBal = true;
        } else if (styleId == 2) {
            friendly = 50; enemy = 60; diff = 200; fireRate = 125; respawn = 10;
            maxTeam = 2; maxGlobal = 4; flankSec = 150; ignoreArmor = true; armBal = true;
        } else if (styleId == 3) {
            friendly = 70; enemy = 100; diff = 240; fireRate = 100; respawn = 12;
            maxTeam = 3; maxGlobal = 6; flankSec = 180; ignoreArmor = true; armBal = true;
        }
        bool prevSupp = suppressAutoSave;
        suppressAutoSave = true;
        try {
            Action<string, int> setNum = delegate(string k, int v) {
                Control c;
                if (controls.TryGetValue(k, out c) && c is NumericUpDown) {
                    var n = (NumericUpDown)c;
                    n.Value = Math.Max(n.Minimum, Math.Min(n.Maximum, v));
                }
            };
            Action<string, bool> setChk = delegate(string k, bool v) {
                Control c;
                if (controls.TryGetValue(k, out c) && c is CheckBox) {
                    ((CheckBox)c).Checked = v;
                }
            };
            setNum("Friendly", friendly);
            setNum("Enemy", enemy);
            setNum("Difficulty", diff);
            setNum("BotFireRate", fireRate);
            setNum("BotRespawn", respawn);
            setChk("TanksEnabled", tanks);
            setChk("SpgEnabled", spg);
            setChk("TankIgnoreArmor", ignoreArmor);
            setChk("ArmorBalance", armBal);
            setNum("MaxTanksPerTeam", maxTeam);
            setNum("MaxTanksGlobal", maxGlobal);
            setChk("OffFlankGR", true);
            setNum("OffFlankGRSec", flankSec);
        } finally {
            suppressAutoSave = prevSupp;
        }
        dirtySettings = true;
        if (scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
    }

    void buildArmorTab() {
        var p = addTab("tabArmor");
        var left = card(p, 16, 14, 424, 452, "hdrArmor", null);
        Action triggerArmorLiveSave = delegate {
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };
        Action triggerArmorImmediateSave = delegate {
            if (suppressAutoSave || syncingPerf) return;
            dirtySettings = true;
            if (session.Length > 0) {
                try { save(); } catch (Exception) {
                    if (scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
                }
            }
        };
        Action<string, string, string, int, bool, bool> armorTog = delegate(string key, string lKey, string tKey, int py, bool val, bool immediate) {
            var q = new CheckBox {
                Text = T(lKey), Checked = val, Bounds = new Rectangle(16, py, 352, 23),
                ForeColor = ink, Font = new Font("Microsoft YaHei UI", 9.0f), UseMnemonic = false
            };
            left.Controls.Add(q);
            controls[key] = q;
            refreshers.Add(delegate { q.Text = T(lKey); });
            q.CheckedChanged += delegate {
                if (immediate) triggerArmorImmediateSave();
                else triggerArmorLiveSave();
            };
            helpBadge(left, 376, py, tKey, false);
            bindTip(q, tKey);
        };
        Action<string, string, string, int, int, int, int, int> armorNum = delegate(string key, string lKey, string tKey, int py, int lo, int hi, int val, int inc) {
            var lbl = locLabel(left, lKey, 16, py, 250, 23, ink, 9.0f, false);
            var n = new NumericUpDown {
                Minimum = lo, Maximum = hi, Value = val, Increment = inc,
                Bounds = new Rectangle(272, py, 94, 24), TextAlign = HorizontalAlignment.Right,
                Font = new Font("Microsoft YaHei UI", 9.0f)
            };
            left.Controls.Add(n);
            controls[key] = n;
            n.ValueChanged += delegate { triggerArmorLiveSave(); };
            helpBadge(left, 376, py + 1, tKey, false);
            bindTip(lbl, tKey);
            bindTip(n, tKey);
        };
        Action<string, string, string, string, int, int> armorCombo = delegate(string key, string lKey, string tKey, string iKey, int py, int defIdx) {
            var lbl = locLabel(left, lKey, 16, py + 1, 114, 23, ink, 9.0f, false);
            var cb = locCombo(left, iKey, 132, py, 234, defIdx);
            cb.Font = new Font("Microsoft YaHei UI", 8.9f);
            cb.DropDownWidth = 260;
            controls[key] = cb;
            cb.SelectedIndexChanged += delegate { triggerArmorLiveSave(); };
            helpBadge(left, 376, py + 1, tKey, false);
            bindTip(lbl, tKey);
            bindTip(cb, tKey);
        };

        armorTog("TanksEnabled",    "lblTanksEnabled",    "tipTanksEnabled",    40, true,  false);
        armorTog("SpgEnabled",      "lblSpgEnabled",      "tipSpgEnabled",      65, true,  false);
        armorTog("TankIgnoreArmor", "lblTankIgnoreArmor", "tipTankIgnoreArmor", 90, false, false);
        armorCombo("TankTier",      "lblTankTier",        "tipTankTier", "tankTierItems", 116, 0);
        armorNum("Armor",           "lblArmor",           "tipArmor",           144, 0, 6, 1, 1);
        armorNum("MaxTanksPerTeam", "lblMaxTanksPerTeam", "tipMaxTanksPerTeam", 170, 0, 10, 2, 1);
        armorNum("MaxTanksGlobal",  "lblMaxTanksGlobal",  "tipMaxTanksGlobal",  196, 0, 16, 4, 1);
        armorNum("TankRespawnSec",  "lblTankRespawnSec",  "tipTankRespawnSec",  222, 15, 600, 120, 15);
        armorNum("TankRange",       "lblTankRange",       "tipTankRange",       248, 30, 800, 300, 10);
        armorNum("TankSpawnDist",   "lblTankSpawnDist",   "tipTankSpawnDist",   274, 150, 600, 360, 20);
        armorTog("ArmorBalance",    "lblArmorBalance",    "tipArmorBalance",    300, true,  true);
        armorNum("BalanceScore",    "lblBalanceScore",    "tipBalanceScore",    325, 3, 12, 6, 1);
        armorTog("FastSeat",        "lblFastSeat",        "tipFastSeat",        352, true,  false);

        var armorSep = new Panel { Bounds = new Rectangle(16, 384, 382, 1), BackColor = cardBorder };
        left.Controls.Add(armorSep);
        btnClearTanks = locButton(left, "btnClearTanks", 16, 394, 350, 36, false, delegate {
            send("clear_tanks");
        });
        btnClearTanks.BackColor = Color.FromArgb(253, 240, 238);
        btnClearTanks.ForeColor = Color.FromArgb(165, 42, 34);
        btnClearTanks.FlatAppearance.BorderColor = Color.FromArgb(218, 150, 144);
        btnClearTanks.Font = new Font("Microsoft YaHei UI", 9.3f, FontStyle.Bold);
        helpBadge(left, 376, 401, "tipClearTanks", false);
        bindTip(btnClearTanks, "tipClearTanks");

        var right = card(p, 456, 14, 424, 452, "hdrAiCmd", null);
        togRow(right, "AICommander", "lblAICommander", "tipAICommander", 44, true);
        togRow(right, "AiCmdAllowBomb", "lblAllowBomb", "tipAllowBomb", 76, true);
        togRow(right, "AiCmdAllowPrecision", "lblAllowPrecision", "tipAllowPrecision", 108, true);
        togRow(right, "AiCmdAllowStrafe", "lblAllowStrafe", "tipAllowStrafe", 140, true);
        togRow(right, "AiCmdAllowArty", "lblAllowArty", "tipAllowArty", 172, true);
        numRow(right, "AiCmdBombCd", "lblBombCd", "tipBombCd", 210, 0, 1200, 0, 30);
        numRow(right, "AiCmdPrecisionCd", "lblPrecisionCd", "tipPrecisionCd", 246, 0, 1200, 0, 30);
        numRow(right, "AiCmdStrafeCd", "lblStrafeCd", "tipStrafeCd", 282, 0, 1200, 0, 30);
        numRow(right, "AiCmdArtyCd", "lblArtyCd", "tipArtyCd", 318, 0, 1200, 0, 30);
        numRow(right, "AiCmdFreq", "lblCmdFreq", "tipCmdFreq", 354, 25, 300, 100, 25);
        var cmdSep = new Panel { Bounds = new Rectangle(16, 388, 382, 1), BackColor = cardBorder };
        right.Controls.Add(cmdSep);
        numRow(right, "CmdMaxStrikes", "lblCmdMaxStrikes", "tipCmdMaxStrikes", 400, 1, 50, 5, 1);

        foreach (string ck in new[] { "AICommander", "AiCmdAllowBomb", "AiCmdAllowPrecision", "AiCmdAllowStrafe", "AiCmdAllowArty" }) {
            ((CheckBox)controls[ck]).CheckedChanged += delegate { triggerArmorLiveSave(); };
        }
        foreach (string nk in new[] { "AiCmdBombCd", "AiCmdPrecisionCd", "AiCmdStrafeCd", "AiCmdArtyCd", "AiCmdFreq", "CmdMaxStrikes" }) {
            ((NumericUpDown)controls[nk]).ValueChanged += delegate { triggerArmorLiveSave(); };
        }
    }

    void buildPlayerTab() {
        var p = addTab("tabPlayer");
        var left = card(p, 16, 14, 424, 452, "hdrPlayer", null);
        Action<string, string, string, int, bool, bool> playerTog = delegate(string key, string lKey, string tKey, int py, bool val, bool liveSave) {
            var q = new CheckBox {
                Text = T(lKey), Checked = val, Bounds = new Rectangle(16, py, 352, 22),
                ForeColor = ink, Font = new Font("Microsoft YaHei UI", 9.0f), UseMnemonic = false
            };
            left.Controls.Add(q);
            controls[key] = q;
            refreshers.Add(delegate { q.Text = T(lKey); });
            if (liveSave) {
                q.CheckedChanged += delegate {
                    if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
                };
            }
            helpBadge(left, 376, py, tKey, false);
            bindTip(q, tKey);
        };
        Action<string, string, string, string, int, int, bool> playerCombo = delegate(string key, string lKey, string tKey, string iKey, int py, int defIdx, bool liveSave) {
            var lbl = locLabel(left, lKey, 16, py + 1, 352, 20, ink, 9.1f, false);
            helpBadge(left, 376, py, tKey, false);
            var cb = locCombo(left, iKey, 16, py + 23, 382, defIdx);
            cb.Font = new Font("Microsoft YaHei UI", 9.1f);
            controls[key] = cb;
            if (liveSave) {
                cb.SelectedIndexChanged += delegate {
                    if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
                };
            }
            bindTip(lbl, tKey);
            bindTip(cb, tKey);
        };

        playerTog("God", "lblGod", "tipGod", 40, false, false);
        playerTog("PlayerTankGod", "lblPlayerTankGod", "tipPlayerTankGod", 65, false, true);
        playerTog("HitSound", "lblHitSound", "tipHitSound", 90, true, false);

        var spdLbl = locLabel(left, "lblSpeed", 16, 116, 352, 20, ink, 9.1f, false);
        helpBadge(left, 376, 115, "tipSpeed", false);
        var spdBar = new TrackBar {
            Minimum = 50, Maximum = 300, Value = 100, TickFrequency = 25, SmallChange = 10, LargeChange = 25,
            AutoSize = false, Bounds = new Rectangle(12, 138, 276, 24), BackColor = Color.White
        };
        var spdNum = mkNum(left, 294, 138, 104, 50, 300, 100, 10);
        spdNum.Font = new Font("Microsoft YaHei UI", 9.1f);
        spdBar.ValueChanged += delegate { if ((int)spdNum.Value != spdBar.Value) spdNum.Value = spdBar.Value; };
        spdNum.ValueChanged += delegate { int v = (int)spdNum.Value; if (spdBar.Value != v) spdBar.Value = v; };
        left.Controls.Add(spdBar);
        controls["PlayerSpeed"] = spdNum;
        bindTip(spdLbl, "tipSpeed");
        bindTip(spdBar, "tipSpeed");
        bindTip(spdNum, "tipSpeed");

        playerCombo("Ammo", "lblAmmo", "tipAmmo", "ammoItems", 166, 1, false);
        playerCombo("TankAmmo", "lblTankAmmo", "tipTankAmmo", "tankAmmoItems", 218, 0, true);
        playerTog("FreeRoles", "lblFreeRoles", "tipFreeRoles", 272, true, false);
        playerTog("FreeTeamSwitch", "lblFreeTeamSwitch", "tipFreeTeamSwitch", 297, true, true);
        playerTog("InstantFreeBuild", "lblInstantFreeBuild", "tipInstantFreeBuild", 322, true, true);
        playerTog("FreeSatchelPlace", "lblFreeSatchelPlace", "tipFreeSatchelPlace", 347, true, true);
        playerTog("Commander", "lblCommander", "tipCommander", 372, true, false);
        playerTog("KeepOP", "lblKeepOP", "tipKeepOP", 397, true, false);

        var right = card(p, 456, 14, 424, 452, "hdrMap", null);
        togRow(right, "MapEnemyInfantry", "lblMapInf", "tipMapInf", 48, true);
        togRow(right, "MapEnemyVehicles", "lblMapVeh", "tipMapVeh", 82, true);
        togRow(right, "MapEnemySpawns", "lblMapSpawns", "tipMapSpawns", 116, true);
        string[] mapEnemyKeys = new[] { "MapEnemyInfantry", "MapEnemyVehicles", "MapEnemySpawns" };
        foreach (string mk in mapEnemyKeys) {
            ((CheckBox)controls[mk]).CheckedChanged += delegate {
                if (!suppressAutoSave && !syncingPerf && !syncingMapIntel && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
            };
        }
        Action<bool> setAllEnemyIntel = delegate(bool on) {
            syncingMapIntel = true;
            try {
                foreach (string mk in mapEnemyKeys) ((CheckBox)controls[mk]).Checked = on;
            } finally {
                syncingMapIntel = false;
            }
            if (!suppressAutoSave) save();
        };
        btnMapAllOn = locButton(right, "btnMapAllOn", 16, 154, 185, 32, true, delegate { setAllEnemyIntel(true); });
        btnMapAllOn.Font = new Font("Microsoft YaHei UI", 9.1f, FontStyle.Bold);
        bindTip(btnMapAllOn, "tipMapQuickAll");
        btnMapAllOff = locButton(right, "btnMapAllOff", 213, 154, 185, 32, false, delegate { setAllEnemyIntel(false); });
        btnMapAllOff.Font = new Font("Microsoft YaHei UI", 9.1f, FontStyle.Regular);
        bindTip(btnMapAllOff, "tipMapQuickAll");
        var mapSep = new Panel { Bounds = new Rectangle(16, 191, 382, 1), BackColor = cardBorder };
        right.Controls.Add(mapSep);
        var mapLbl = locLabel(right, "mapHint", 16, 196, 392, 74, muted, 8.2f, false);
        mapLbl.TextAlign = ContentAlignment.TopLeft;

        var obsSep = new Panel { Bounds = new Rectangle(16, 272, 382, 1), BackColor = cardBorder };
        right.Controls.Add(obsSep);
        var obsHdr = locLabel(right, "hdrObsCam", 16, 277, 356, 22, ink, 9.3f, true);
        helpBadge(right, 376, 277, "tipObsCam", false);
        bindTip(obsHdr, "tipObsCam");
        btnObsCam = locButton(right, "btnObsCam", 16, 302, 382, 35, true, delegate {
            try { File.WriteAllText(Path.Combine(folder, "obs_toggle.flag"), "1", new UTF8Encoding(false)); } catch { }
            if (IsGameRunning()) HideToGame();
        });
        btnObsCam.BackColor = Color.FromArgb(30, 86, 138);
        btnObsCam.FlatAppearance.BorderColor = Color.FromArgb(24, 70, 114);
        btnObsCam.Font = new Font("Microsoft YaHei UI", 9.2f, FontStyle.Bold);
        bindTip(btnObsCam, "tipObsCam");
        var obsLbl = locLabel(right, "obsHint", 16, 342, 392, 105, muted, 8.1f, false);
        obsLbl.TextAlign = ContentAlignment.TopLeft;
    }

    string SelectedVehicleKey() {
        int ix = model.SelectedIndex;
        return (ix >= 0 && ix < filteredKeys.Count) ? filteredKeys[ix] : "";
    }

    void filter() {
        string prevKey = SelectedVehicleKey();
        model.BeginUpdate();
        model.Items.Clear();
        filteredKeys.Clear();
        string[] types = { "", "tank", "scout", "transport", "supply", "halftrack", "other" };
        int ci = category.SelectedIndex >= 0 && category.SelectedIndex < types.Length ? category.SelectedIndex : 0;
        string key = types[ci];
        int restoreIdx = 0;
        foreach (var m in models) {
            if (key != "" && key != m[1] && !(key == "other" && Array.IndexOf(types, m[1]) < 0)) continue;
            if (m[0] == prevKey) restoreIdx = filteredKeys.Count;
            filteredKeys.Add(m[0]);
            model.Items.Add(FriendlyVehicleTitle(m[0], m[1], m[2]));
        }
        model.EndUpdate();
        if (model.Items.Count > 0) model.SelectedIndex = restoreIdx;
        else { crewMode.SelectedIndex = 0; crewMode.Enabled = false; }
    }

    void buildSpawnTab() {
        var p = addTab("tabSpawn");
        string vpath = Path.Combine(folder, "vehicles.tsv");
        if (File.Exists(vpath)) {
            foreach (var raw in File.ReadAllLines(vpath)) {
                var m = raw.Split('\t');
                if (m.Length == 3) models.Add(m);
            }
        }
        var top = card(p, 16, 14, 864, 290, "hdrSpawnVeh", "tipSpawnCard");
        locLabel(top, "lblCat", 16, 48, 170, 22, ink, 9.2f, false);
        locLabel(top, "lblModel", 198, 48, 470, 22, ink, 9.2f, false);
        locLabel(top, "lblSide", 680, 48, 168, 22, ink, 9.2f, false);
        category = locCombo(top, "catItems", 16, 74, 170, 0);
        model = mkCombo(top, 198, 74, 470);
        side = locCombo(top, "sideItems", 680, 74, 168, 0);

        locLabel(top, "lblLocMode", 16, 114, 240, 22, ink, 9.2f, false);
        mkLabel(top, "X", 272, 114, 130, 22, ink, 9.2f, false);
        mkLabel(top, "Y", 416, 114, 130, 22, ink, 9.2f, false);
        mkLabel(top, "Z", 560, 114, 130, 22, ink, 9.2f, false);
        locLabel(top, "lblYaw", 704, 114, 144, 22, ink, 9.2f, false);

        mode = locCombo(top, "spawnModeItems", 16, 140, 244, 0);
        x = mkNum(top, 272, 140, 132, -300000, 300000, 0, 100);
        y = mkNum(top, 416, 140, 132, -300000, 300000, 0, 100);
        z = mkNum(top, 560, 140, 132, -120000, 120000, 0, 50);
        angle = mkNum(top, 704, 140, 144, -360, 360, 0, 15);
        x.Enabled = y.Enabled = z.Enabled = angle.Enabled = false;
        mode.SelectedIndexChanged += delegate {
            x.Enabled = y.Enabled = z.Enabled = angle.Enabled = (mode.SelectedIndex == 4);
        };

        position = mkLabel(top, T("posPrefix") + "—", 16, 176, 620, 24, muted, 9.0f, false);
        locLabel(top, "lblCrew", 16, 208, 116, 26, ink, 9.3f, false);
        crewMode = locCombo(top, "crewModeItems", 136, 208, 514, 1);
        crewMode.SelectedIndexChanged += delegate {
            if (crewMode.Enabled && crewMode.SelectedIndex >= 0) lastTankCrewMode = crewMode.SelectedIndex;
        };
        model.SelectedIndexChanged += delegate {
            string vk = SelectedVehicleKey();
            bool isTank = models.Exists(m => m[0] == vk && (m[1] == "tank" || m[1] == "scout"));
            crewMode.Enabled = isTank;
            crewMode.SelectedIndex = isTank ? lastTankCrewMode : 0;
        };
        category.SelectedIndexChanged += delegate { filter(); };
        filter();
        refreshers.Add(delegate { filter(); });

        spawn = locButton(top, "btnSpawn", 666, 202, 182, 38, true, delegate {
            string vk = SelectedVehicleKey();
            if (vk.Length == 0) return;
            int cm = crewMode.Enabled ? crewMode.SelectedIndex : 0;
            send(String.Join("|", new string[] {
                "spawn", vk, side.SelectedIndex.ToString(),
                new[] { "front", "aim", "hq", "reargr", "xyz" }[mode.SelectedIndex],
                x.Value.ToString(), y.Value.ToString(), z.Value.ToString(),
                cm.ToString(), angle.Value.ToString()
            }));
        });
        var sTip = locLabel(top, "spawnTip", 16, 244, 832, 40, muted, 8.6f, false);
        sTip.TextAlign = ContentAlignment.TopLeft;

        var bot = card(p, 16, 314, 864, 152, "hdrRoles", "tipRoleCard");
        role = locCombo(bot, "roleItems", 16, 54, 290, 0);
        choose = locButton(bot, "btnRole", 320, 48, 210, 38, false, delegate {
            if (role.SelectedIndex >= 0 && role.SelectedIndex < roleKeys.Length) send("role|" + roleKeys[role.SelectedIndex]);
        });
        op = locButton(bot, "btnOP", 616, 48, 232, 38, false, delegate { send("post|here"); });
        var rTip = locLabel(bot, "roleTip", 16, 98, 832, 46, muted, 8.9f, false);
        rTip.TextAlign = ContentAlignment.TopLeft;
    }

    void buildUniformTab() {
        var p = addTab("tabUniform");
        var top = card(p, 16, 10, 864, 98, "hdrUniformMode", "tipUniformCard");
        var mLbl = locLabel(top, "lblUniformMode", 16, 44, 118, 26, ink, 9.2f, false);
        var mCb = locCombo(top, "uniformModeItems", 138, 43, 238, 0);
        controls["UniformMode"] = mCb;
        bindTip(mLbl, "tipUniformCard");
        bindTip(mCb, "tipUniformCard");

        var hLbl = locLabel(top, "lblBotHeadMode", 394, 44, 104, 26, ink, 9.2f, false);
        var hCb = locCombo(top, "headModeItems", 502, 43, 192, 0);
        controls["BotHeadMode"] = hCb;

        var left = card(p, 16, 116, 424, 352, "hdrUniformAxis", null);
        comboBlock(left, "GerUniform", "lblGerUniform", "tipUniformPick", "gerUniformItems", 46, 0);
        comboBlock(left, "GerHelmet",  "lblGerHelmet",  "tipHelmetPick",  "gerHelmetItems",  112, 0);
        comboBlock(left, "DakHelmet",  "lblDakHelmet",  "tipHelmetPick",  "dakHelmetItems",  178, 0);
        var axisNote = locLabel(left, "uniformAxisNote", 16, 246, 388, 94, muted, 8.7f, false);
        axisNote.TextAlign = ContentAlignment.TopLeft;

        var right = card(p, 456, 116, 424, 352, "hdrUniformAllies", null);
        comboBlock(right, "UsUniform",  "lblUsUniform",  "tipUniformPick", "usUniformItems",  46, 0);
        comboBlock(right, "UsHelmet",   "lblUsHelmet",   "tipHelmetPick",  "usHelmetItems",   112, 0);
        comboBlock(right, "RusUniform", "lblRusUniform", "tipUniformPick", "rusUniformItems", 178, 0);
        comboBlock(right, "RusHelmet",  "lblRusHelmet",  "tipHelmetPick",  "rusHelmetItems",  244, 0);
        var gbLbl = locLabel(right, "lblGbHelmet", 16, 300, 186, 20, ink, 8.8f, false);
        var gbCb = locCombo(right, "gbHelmetItems", 16, 320, 186, 0);
        controls["GbHelmet"] = gbCb;
        bindTip(gbLbl, "tipHelmetPick");
        bindTip(gbCb, "tipHelmetPick");
        var gbdLbl = locLabel(right, "lblGbDesertHelmet", 212, 300, 186, 20, ink, 8.8f, false);
        var gbdCb = locCombo(right, "gbDesertHelmetItems", 212, 320, 186, 0);
        controls["GbDesertHelmet"] = gbdCb;
        bindTip(gbdLbl, "tipHelmetPick");
        bindTip(gbdCb, "tipHelmetPick");

        string[] pickKeys = { "GerUniform", "GerHelmet", "DakHelmet", "UsUniform", "UsHelmet", "RusUniform", "RusHelmet", "GbHelmet", "GbDesertHelmet" };
        Action syncModeEnabled = delegate {
            bool unified = (mCb.SelectedIndex == 0);
            foreach (string k in pickKeys) controls[k].Enabled = unified;
        };
        mCb.SelectedIndexChanged += delegate { syncModeEnabled(); };
        refreshers.Add(syncModeEnabled);
        syncModeEnabled();

        locButton(top, "btnResetUniform", 710, 40, 138, 32, false, delegate {
            mCb.SelectedIndex = 0;
            hCb.SelectedIndex = 0;
            foreach (string k in pickKeys) ((ComboBox)controls[k]).SelectedIndex = 0;
            syncModeEnabled();
            if (session.Length > 0) save();
        });
        var liveHint = locLabel(top, "uniformLiveHint", 16, 74, 832, 18, muted, 8.3f, false);
        liveHint.TextAlign = ContentAlignment.MiddleLeft;
    }

    static readonly string[] Ue4ssDebugSectionKeys = new[] {
        "ConsoleEnabled",
        "GuiConsoleEnabled",
        "GuiConsoleVisible"
    };

    // Toggleable engine-wide hooks in [Hooks] of UE4SS-settings.ini (verified with @perf-lua).
    // HookEngineTick, HookLoadMap, HookLocalPlayerExec, HookProcessConsoleExec are NEVER disabled.
    static readonly string[] Ue4ssHookSectionKeys = new[] {
        "HookAActorTick",
        "HookBeginPlay",
        "HookEndPlay",
        "HookGameViewportClientTick",
        "HookCallFunctionByNameWithArguments",
        "HookInitGameState",
        "HookUStructLink",
        "HookUObjectProcessEvent",
        "HookProcessInternal",
        "HookProcessLocalScriptFunction"
    };

    string ResolveUe4ssIniPath() {
        if (!string.IsNullOrEmpty(ue4ssIniPathOverride)) return ue4ssIniPathOverride;
        try {
            string local = Path.Combine(folder, "UE4SS-settings.ini");
            if (File.Exists(local)) return local;
            string up2 = Path.GetFullPath(Path.Combine(folder, @"..\..\UE4SS-settings.ini"));
            if (File.Exists(up2)) return up2;
            if (folder.TrimEnd('\\', '/').EndsWith(@"Mods\HLLBotFix", StringComparison.OrdinalIgnoreCase)) {
                string fromRoot = Path.Combine(root, @"HLL\Binaries\Win64\ue4ss\UE4SS-settings.ini");
                if (File.Exists(fromRoot)) return fromRoot;
            }
        } catch (Exception) { }
        return "";
    }

    static bool IsManagedUe4ssKey(string section, string key) {
        if (string.Equals(section, "Debug", StringComparison.OrdinalIgnoreCase)) {
            foreach (string k in Ue4ssDebugSectionKeys) {
                if (string.Equals(k, key, StringComparison.OrdinalIgnoreCase)) return true;
            }
        } else if (string.Equals(section, "Hooks", StringComparison.OrdinalIgnoreCase)) {
            foreach (string k in Ue4ssHookSectionKeys) {
                if (string.Equals(k, key, StringComparison.OrdinalIgnoreCase)) return true;
            }
        }
        return false;
    }

    internal static bool ReadUe4ssDebugMode(string iniPath) {
        if (string.IsNullOrEmpty(iniPath) || !File.Exists(iniPath)) return false;
        string currentSection = "";
        foreach (string raw in File.ReadAllLines(iniPath, new UTF8Encoding(false))) {
            string trimmed = raw.Trim();
            if (trimmed.Length == 0 || trimmed[0] == ';' || trimmed[0] == '#') continue;
            if (trimmed[0] == '[' && trimmed[trimmed.Length - 1] == ']') {
                currentSection = trimmed.Substring(1, trimmed.Length - 2).Trim();
                continue;
            }
            if (!string.Equals(currentSection, "Debug", StringComparison.OrdinalIgnoreCase)) continue;
            int eq = trimmed.IndexOf('=');
            if (eq <= 0) continue;
            string key = trimmed.Substring(0, eq).Trim();
            bool isDebugConsoleKey = false;
            foreach (string dk in Ue4ssDebugSectionKeys) {
                if (string.Equals(dk, key, StringComparison.OrdinalIgnoreCase)) { isDebugConsoleKey = true; break; }
            }
            if (!isDebugConsoleKey) continue;
            string val = trimmed.Substring(eq + 1);
            int cIdx = val.IndexOfAny(new[] { ';', '#' });
            if (cIdx >= 0) val = val.Substring(0, cIdx);
            val = val.Trim();
            if (val == "1" || string.Equals(val, "true", StringComparison.OrdinalIgnoreCase)) return true;
        }
        return false;
    }

    internal static void WriteUe4ssDebugMode(string iniPath, bool enableDebug) {
        if (string.IsNullOrEmpty(iniPath)) return;
        var enc = new UTF8Encoding(false);
        string rawText = File.Exists(iniPath) ? File.ReadAllText(iniPath, enc) : "";
        string nl = rawText.Contains("\r\n") ? "\r\n" : (rawText.Contains("\n") ? "\n" : "\r\n");
        bool trailingNl = rawText.Length > 0 && rawText.EndsWith("\n");
        string normalized = rawText.Replace("\r\n", "\n");
        if (trailingNl && normalized.Length > 0) normalized = normalized.Substring(0, normalized.Length - 1);
        var lines = normalized.Length == 0 ? new List<string>() : new List<string>(normalized.Split('\n'));

        string newVal = enableDebug ? "1" : "0";
        var foundDebug = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var foundHooks = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        string currentSection = "";
        int lastDebugLine = -1;
        int lastHooksLine = -1;

        for (int i = 0; i < lines.Count; i++) {
            string line = lines[i];
            string trimmed = line.Trim();
            if (trimmed.Length == 0) continue;
            if (trimmed[0] == '[' && trimmed[trimmed.Length - 1] == ']') {
                currentSection = trimmed.Substring(1, trimmed.Length - 2).Trim();
                if (string.Equals(currentSection, "Debug", StringComparison.OrdinalIgnoreCase)) lastDebugLine = i;
                else if (string.Equals(currentSection, "Hooks", StringComparison.OrdinalIgnoreCase)) lastHooksLine = i;
                continue;
            }
            if (string.Equals(currentSection, "Debug", StringComparison.OrdinalIgnoreCase)) lastDebugLine = i;
            else if (string.Equals(currentSection, "Hooks", StringComparison.OrdinalIgnoreCase)) lastHooksLine = i;

            if (trimmed[0] == ';' || trimmed[0] == '#') continue;
            int eq = line.IndexOf('=');
            if (eq <= 0) continue;
            string key = line.Substring(0, eq).Trim();
            if (!IsManagedUe4ssKey(currentSection, key)) continue;

            if (string.Equals(currentSection, "Debug", StringComparison.OrdinalIgnoreCase)) foundDebug.Add(key);
            else if (string.Equals(currentSection, "Hooks", StringComparison.OrdinalIgnoreCase)) foundHooks.Add(key);

            string rawVal = line.Substring(eq + 1);
            int lead = 0;
            while (lead < rawVal.Length && (rawVal[lead] == ' ' || rawVal[lead] == '\t')) lead++;
            string leadingWs = rawVal.Substring(0, lead);
            string rest = rawVal.Substring(lead);
            string trailingComment = "";
            int cIdx = rest.IndexOfAny(new[] { ';', '#' });
            if (cIdx >= 0) {
                int wsStart = cIdx;
                while (wsStart > 0 && (rest[wsStart - 1] == ' ' || rest[wsStart - 1] == '\t')) wsStart--;
                trailingComment = rest.Substring(wsStart);
            }
            lines[i] = line.Substring(0, eq + 1) + (leadingWs.Length > 0 ? leadingWs : " ") + newVal + trailingComment;
        }

        // Insert any missing keys cleanly into their respective sections (insert bottom-most section first so indices stay valid).
        var missingDebug = new List<string>();
        foreach (string k in Ue4ssDebugSectionKeys) if (!foundDebug.Contains(k)) missingDebug.Add(k + " = " + newVal);
        var missingHooks = new List<string>();
        foreach (string k in Ue4ssHookSectionKeys) if (!foundHooks.Contains(k)) missingHooks.Add(k + " = " + newVal);

        Action<string, List<string>, int> insertMissing = delegate(string secName, List<string> missing, int lastIdx) {
            if (missing.Count == 0) return;
            if (lastIdx >= 0) {
                lines.InsertRange(lastIdx + 1, missing);
            } else {
                if (lines.Count > 0 && lines[lines.Count - 1].Length > 0) lines.Add("");
                lines.Add("[" + secName + "]");
                lines.AddRange(missing);
            }
        };

        if (lastHooksLine > lastDebugLine) {
            insertMissing("Hooks", missingHooks, lastHooksLine);
            insertMissing("Debug", missingDebug, lastDebugLine);
        } else {
            insertMissing("Debug", missingDebug, lastDebugLine);
            insertMissing("Hooks", missingHooks, lastHooksLine);
        }

        string output = string.Join(nl, lines.ToArray()) + (trailingNl ? nl : "");
        string temp = iniPath + "." + Process.GetCurrentProcess().Id + ".tmp";
        File.WriteAllText(temp, output, enc);
        if (File.Exists(iniPath)) File.Replace(temp, iniPath, null);
        else File.Move(temp, iniPath);
    }

    void loadUe4ssDebugState() {
        if (chkUe4ssDebug == null) return;
        loadingUe4ss = true;
        try {
            string ue4ssPath = ResolveUe4ssIniPath();
            bool exists = !string.IsNullOrEmpty(ue4ssPath) && File.Exists(ue4ssPath);
            chkUe4ssDebug.Enabled = exists;
            chkUe4ssDebug.Checked = exists && ReadUe4ssDebugMode(ue4ssPath);
        } catch (Exception) {
            chkUe4ssDebug.Checked = false;
        } finally {
            loadingUe4ss = false;
        }
    }

    void buildPerfTab() {
        var p = addTab("tabPerf");
        var top = card(p, 16, 6, 864, 94, "hdrPerfPreset", "tipPerfPreset");
        var pLbl = locLabel(top, "lblPerfProfile", 16, 43, 94, 24, ink, 9.2f, false);
        var pCb = locCombo(top, "perfProfileItems", 112, 41, 266, 2);
        pCb.DropDownWidth = 310;
        controls["PerfProfile"] = pCb;
        bindTip(pLbl, "tipPerfPreset");
        bindTip(pCb, "tipPerfPreset");

        var left = card(p, 16, 106, 424, 374, "hdrPerfBot", null);
        Action<Panel, string, string, string, string, int, int> perfRow = delegate(Panel c, string key, string lKey, string tKey, string iKey, int py, int defIdx) {
            var lb = locLabel(c, lKey, 14, py + 1, 118, 24, ink, 9.0f, false);
            var cb = locCombo(c, iKey, 134, py, 250, defIdx);
            cb.Font = new Font("Microsoft YaHei UI", 8.9f);
            cb.DropDownWidth = 310;
            controls[key] = cb;
            helpBadge(c, 392, py + 2, tKey, false);
            bindTip(lb, tKey);
            bindTip(cb, tKey);
        };
        Action<Panel, string, string, string, int, bool> perfCheck = delegate(Panel c, string key, string lKey, string tKey, int py, bool defVal) {
            var q = new CheckBox {
                Text = T(lKey), Checked = defVal, Bounds = new Rectangle(14, py, 372, 24),
                ForeColor = ink, Font = new Font("Microsoft YaHei UI", 8.6f), UseMnemonic = false
            };
            c.Controls.Add(q);
            controls[key] = q;
            refreshers.Add(delegate { q.Text = T(lKey); });
            helpBadge(c, 392, py + 1, tKey, false);
            bindTip(q, tKey);
        };

        perfRow(left, "PerfAnimRate",  "lblPerfAnimRate",  "tipPerfAnimRate",  "perfAnimItems",      42, 2);
        perfRow(left, "PerfBotShadow", "lblPerfBotShadow", "tipPerfBotShadow", "perfBotShadowItems", 78, 2);
        perfRow(left, "PerfBotLod",    "lblPerfBotLod",    "tipPerfBotLod",    "perfBotLodItems",    114, 0);
        perfRow(left, "PerfAiThink",   "lblPerfAiThink",   "tipPerfAiThink",   "perfAiThinkItems",   150, 2);
        perfRow(left, "PerfCorpse",    "lblPerfCorpse",    "tipPerfCorpse",    "perfCorpseItems",    186, 1);

        perfCheck(left, "PerfOffscreenCull", "lblPerfOffscreenCull", "tipPerfOffscreenCull", 220, true);
        perfCheck(left, "PerfAutoGov",       "lblPerfAutoGov",       "tipPerfAutoGov",       248, false);
        perfCheck(left, "PerfMapIconCull",   "lblPerfMapIconCull",   "tipPerfMapIconCull",   276, true);
        perfCheck(left, "PerfFarMarkerCull", "lblPerfFarMarkerCull", "tipPerfFarMarkerCull", 304, false);

        var botNote = locLabel(left, "perfBotNote", 14, 333, 396, 36, muted, 8.1f, false);
        botNote.TextAlign = ContentAlignment.TopLeft;

        var right = card(p, 456, 106, 424, 374, "hdrPerfWorld", null);
        perfRow(right, "PerfGrass",          "lblPerfGrass",          "tipPerfGrass",          "perfGrassItems",          42, 2);
        perfRow(right, "PerfFoliage",        "lblPerfFoliage",        "tipPerfFoliage",        "perfFoliageItems",        78, 1);
        perfRow(right, "PerfWorldShadow",    "lblPerfWorldShadow",    "tipPerfWorldShadow",    "perfWorldShadowItems",    114, 1);
        perfRow(right, "PerfPostFx",         "lblPerfPostFx",         "tipPerfPostFx",         "perfPostFxItems",         150, 1);
        perfRow(right, "PerfSceneParticles", "lblPerfSceneParticles", "tipPerfSceneParticles", "perfSceneParticlesItems", 186, 1);

        // Render Resolution Scale (r.ScreenPercentage: 50%..100%, step 5%, default 100%)
        var spLbl = locLabel(right, "lblPerfScreenPct", 14, 219, 190, 22, ink, 9.0f, false);
        screenPctValLbl = mkLabel(right, T("screenPctNative"), 208, 219, 178, 22, accent, 9.0f, true);
        screenPctValLbl.TextAlign = ContentAlignment.MiddleRight;
        helpBadge(right, 392, 219, "tipPerfScreenPct", false);

        screenPctBar = new TrackBar {
            Minimum = 50, Maximum = 100, Value = 100, TickFrequency = 5, SmallChange = 5, LargeChange = 10,
            AutoSize = false, Bounds = new Rectangle(12, 243, 300, 24), BackColor = Color.White
        };
        right.Controls.Add(screenPctBar);
        var screenPctNum = new NumericUpDown {
            Minimum = 50, Maximum = 100, Value = 100, Increment = 5,
            Bounds = new Rectangle(318, 243, 96, 24), TextAlign = HorizontalAlignment.Right,
            Font = new Font("Microsoft YaHei UI", 9.0f)
        };
        right.Controls.Add(screenPctNum);
        controls["PerfScreenPct"] = screenPctNum;
        bindTip(spLbl, "tipPerfScreenPct");
        bindTip(screenPctValLbl, "tipPerfScreenPct");
        bindTip(screenPctBar, "tipPerfScreenPct");
        bindTip(screenPctNum, "tipPerfScreenPct");

        Action updateScreenPctLabel = delegate {
            int v = (int)screenPctNum.Value;
            if (v >= 100) {
                screenPctValLbl.Text = T("screenPctNative");
                screenPctValLbl.ForeColor = accent;
            } else {
                screenPctValLbl.Text = v.ToString(CultureInfo.InvariantCulture) + "%";
                screenPctValLbl.ForeColor = Color.FromArgb(24, 90, 158);
            }
        };
        screenPctBar.Scroll += delegate {
            int snapped = ((screenPctBar.Value + 2) / 5) * 5;
            snapped = Math.Max(50, Math.Min(100, snapped));
            if (screenPctBar.Value != snapped) screenPctBar.Value = snapped;
        };
        screenPctBar.ValueChanged += delegate {
            if ((int)screenPctNum.Value != screenPctBar.Value) screenPctNum.Value = screenPctBar.Value;
            updateScreenPctLabel();
        };
        screenPctNum.ValueChanged += delegate {
            int v = (int)screenPctNum.Value;
            if (screenPctBar.Value != v) screenPctBar.Value = v;
            updateScreenPctLabel();
        };
        refreshers.Add(updateScreenPctLabel);
        updateScreenPctLabel();

        // Divider + UE4SS Developer Debug Mode toggle (reads/writes UE4SS-settings.ini directly)
        var sep = new Panel { Bounds = new Rectangle(14, 273, 396, 1), BackColor = cardBorder };
        right.Controls.Add(sep);

        chkUe4ssDebug = new CheckBox {
            Text = T("lblUe4ssDebug"), Checked = false, Bounds = new Rectangle(14, 279, 372, 24),
            ForeColor = ink, Font = new Font("Microsoft YaHei UI", 8.6f, FontStyle.Bold), UseMnemonic = false
        };
        right.Controls.Add(chkUe4ssDebug);
        refreshers.Add(delegate { chkUe4ssDebug.Text = T("lblUe4ssDebug"); });
        helpBadge(right, 392, 280, "tipUe4ssDebug", false);
        bindTip(chkUe4ssDebug, "tipUe4ssDebug");

        ue4ssDebugHintLbl = locLabel(right, "ue4ssDebugHint", 32, 304, 382, 18, Color.FromArgb(148, 72, 32), 8.1f, false);
        bindTip(ue4ssDebugHintLbl, "tipUe4ssDebug");

        chkUe4ssDebug.CheckedChanged += delegate {
            if (loadingUe4ss || suppressAutoSave) return;
            string ue4ssPath = ResolveUe4ssIniPath();
            if (string.IsNullOrEmpty(ue4ssPath)) return;
            try {
                WriteUe4ssDebugMode(ue4ssPath, chkUe4ssDebug.Checked);
                lastFeedbackMode = chkUe4ssDebug.Checked ? "ue4ssOn" : "ue4ssOff";
                feedback.Text = T(chkUe4ssDebug.Checked ? "fbUe4ssOn" : "fbUe4ssOff");
            } catch (Exception ex) {
                MessageBox.Show(ex.Message, T("bannerTitle"));
            }
        };

        var worldNote = locLabel(right, "perfWorldNote", 14, 326, 396, 44, muted, 8.0f, false);
        worldNote.TextAlign = ContentAlignment.TopLeft;

        // Preset matrix:
        // { anim, offCull, botShadow, botLod, aiThink, corpse, autoGov, grass, foliage, worldShadow, postFx, sceneParticles, mapIconCull, farMarkerCull, screenPct }
        int[][] presets = new int[][] {
            new int[] { 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0,  0, 0, 100 }, // 0: Vanilla
            new int[] { 1, 1, 1, 0, 1, 0, 0,  1, 0, 0, 1, 0,  1, 0, 100 }, // 1: Light
            new int[] { 2, 1, 2, 0, 2, 1, 0,  2, 1, 1, 1, 1,  1, 0, 100 }, // 2: Balanced (Rec)
            new int[] { 3, 1, 3, 1, 3, 2, 1,  3, 2, 2, 2, 2,  1, 0, 100 }, // 3: Performance
            new int[] { 4, 1, 4, 2, 3, 2, 1,  4, 2, 2, 2, 2,  1, 0, 100 }, // 4: Strong
            new int[] { 5, 1, 4, 3, 4, 3, 1,  4, 2, 3, 3, 3,  1, 1,  85 }, // 5: Extreme (85% scale + >80m far marker cull)
        };
        string[] subKeys = {
            "PerfAnimRate", "PerfOffscreenCull", "PerfBotShadow", "PerfBotLod",
            "PerfAiThink", "PerfCorpse", "PerfAutoGov",
            "PerfGrass", "PerfFoliage", "PerfWorldShadow", "PerfPostFx", "PerfSceneParticles",
            "PerfMapIconCull", "PerfFarMarkerCull", "PerfScreenPct"
        };

        Action<int, int[]> applyValues = delegate(int profIdx, int[] vals) {
            syncingPerf = true;
            try {
                pCb.SelectedIndex = Math.Max(0, Math.Min(profIdx, pCb.Items.Count - 1));
                for (int i = 0; i < subKeys.Length && i < vals.Length; i++) {
                    Control c = controls[subKeys[i]];
                    if (c is CheckBox) ((CheckBox)c).Checked = (vals[i] != 0);
                    else if (c is ComboBox) {
                        var cb = (ComboBox)c;
                        cb.SelectedIndex = Math.Max(0, Math.Min(vals[i], cb.Items.Count - 1));
                    } else if (c is NumericUpDown) {
                        var n = (NumericUpDown)c;
                        n.Value = Math.Max(n.Minimum, Math.Min(n.Maximum, vals[i]));
                    }
                }
                updateScreenPctLabel();
            } finally {
                syncingPerf = false;
            }
            if (!suppressAutoSave && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        pCb.SelectedIndexChanged += delegate {
            if (syncingPerf || suppressAutoSave) return;
            int idx = pCb.SelectedIndex;
            if (idx >= 0 && idx < presets.Length) {
                applyValues(idx, presets[idx]);
            } else if (scheduleBotCapSaveFn != null) {
                scheduleBotCapSaveFn();
            }
        };

        Action onSubChanged = delegate {
            if (syncingPerf || suppressAutoSave) return;
            syncingPerf = true;
            try {
                if (pCb.Items.Count > 6) pCb.SelectedIndex = 6; // Auto-switch to Custom
            } finally {
                syncingPerf = false;
            }
            if (scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        foreach (string sk in subKeys) {
            Control c = controls[sk];
            if (c is ComboBox) ((ComboBox)c).SelectedIndexChanged += delegate { onSubChanged(); };
            else if (c is CheckBox) ((CheckBox)c).CheckedChanged += delegate { onSubChanged(); };
            else if (c is NumericUpDown) ((NumericUpDown)c).ValueChanged += delegate { onSubChanged(); };
        }

        locButton(top, "btnPerfVanilla", 388, 40, 114, 28, false, delegate { applyValues(0, presets[0]); });
        locButton(top, "btnPerfRec",     510, 40, 134, 28, true,  delegate { applyValues(2, presets[2]); });
        locButton(top, "btnPerfSmooth",  652, 40, 196, 28, false, delegate {
            // Visible 60Hz Smooth (off-screen/distant movement & AI still throttled) + Low GFX + 100% Native Scale
            applyValues(6, new int[] { 0, 1, 4, 1, 2, 2, 0,  4, 2, 3, 2, 2,  1, 0, 100 });
        });

        var liveHint = locLabel(top, "perfHint", 16, 72, 832, 18, muted, 8.2f, false);
        liveHint.TextAlign = ContentAlignment.MiddleLeft;
    }

    void buildScoreTab() {
        var p = addTab("tabScore");
        scoreTab = p;
        summary = mkLabel(p, T("scoreWait"), 18, 12, 824, 32, accent, 10.5f, true);
        helpBadge(p, 856, 16, "tipScoreCard", false);

        grid.Bounds = new Rectangle(18, 50, 862, 368);
        grid.BackgroundColor = Color.White;
        grid.BorderStyle = BorderStyle.FixedSingle;
        grid.ReadOnly = true;
        grid.RowHeadersVisible = false;
        grid.AllowUserToAddRows = grid.AllowUserToDeleteRows = grid.AllowUserToResizeRows = false;
        grid.SelectionMode = DataGridViewSelectionMode.FullRowSelect;
        grid.MultiSelect = false;
        grid.GridColor = Color.FromArgb(224, 231, 228);
        grid.CellBorderStyle = DataGridViewCellBorderStyle.SingleHorizontal;
        grid.EnableHeadersVisualStyles = false;
        grid.ColumnHeadersDefaultCellStyle.BackColor = ink;
        grid.ColumnHeadersDefaultCellStyle.ForeColor = Color.White;
        grid.ColumnHeadersHeight = 32;
        grid.RowTemplate.Height = 28;
        grid.AlternatingRowsDefaultCellStyle.BackColor = paper;
        grid.DefaultCellStyle.SelectionBackColor = accent;
        grid.DefaultCellStyle.SelectionForeColor = Color.White;

        string[] cols = TList("scoreCols");
        int[] widths = new[] { 130, 340, 120, 120, 148 };
        for (int j = 0; j < cols.Length; j++) {
            int k = grid.Columns.Add("c" + j, cols[j]);
            grid.Columns[k].Width = widths[j];
            if (j >= 2) grid.Columns[k].ValueType = typeof(int);
        }
        refreshers.Add(delegate {
            string[] hdrs = TList("scoreCols");
            for (int j = 0; j < hdrs.Length && j < grid.Columns.Count; j++) grid.Columns[j].HeaderText = hdrs[j];
            previousScore = "";
        });
        p.Controls.Add(grid);
        guns = mkLabel(p, T("scoreGunsDefault"), 18, 426, 862, 32, muted, 9.2f, false);
    }

    void applyLanguage() {
        syncingPerf = true;
        try {
            Text = T("winTitle");
            bannerTitle.Text = T("bannerTitle");
            hotkeyHint.Text = T("hotkeyHint");
            backToGame.Text = T("backToGame");
            if (checkUpdBtn != null) {
                checkUpdBtn.Text = (langIdx <= 1 ? "检查更新 v" : "Update v") + CloudHubClient.AppVersion;
            }
            foreach (var fn in refreshers) fn();
            foreach (var pair in tipBindings) tip.SetToolTip(pair.Key, T(pair.Value));
            refreshDynamicTexts();
        } finally {
            syncingPerf = false;
        }
    }

    void refreshDynamicTexts() {
        if (lastStatusParts != null && lastStatusParts.Length == 12) {
            state.Text = string.Format(T("stLiveFmt"), lastStatusParts[3], lastStatusParts[4], lastStatusParts[5], lastStatusParts[6]);
            state.ForeColor = stateNormalColor;
            position.Text = T("posPrefix") + lastStatusParts[8];
            summary.Text = string.Format(T("scoreSummaryFmt"), lastStatusParts[4], lastStatusParts[5], lastStatusParts[6], lastStatusParts[7]);
            guns.Text = string.Format(T("scoreGunsFmt"), lastStatusParts[9], lastStatusParts[10], lastStatusParts[11]);
        } else {
            bool gameRunning = IsGameRunning() || FindGameWindow() != IntPtr.Zero;
            UpdateStandbyBannerState(gameRunning);
            position.Text = T("posPrefix") + "—";
            summary.Text = T("scoreWait");
            guns.Text = T("scoreGunsDefault");
        }
        if (lastFeedbackMode == "saved") feedback.Text = string.Format(T("fbSaved"), lastSavedTime);
        else if (lastFeedbackMode == "needMatch") feedback.Text = T("fbNeedMatch");
        else if (lastFeedbackMode == "cmdSent") feedback.Text = T("fbCmdSent");
        else if (lastFeedbackMode == "running") feedback.Text = T("fbRunning");
        else if (lastFeedbackMode == "launching") feedback.Text = T("fbLaunching");
        else if (lastFeedbackMode == "quickTravel") feedback.Text = T("fbQuickTravel");
        else if (lastFeedbackMode == "noGameRoot") feedback.Text = T("fbNoGameRoot");
        else if (lastFeedbackMode == "noLauncher") feedback.Text = T("fbNoLauncher");
        else if (lastFeedbackMode == "ue4ssOn") feedback.Text = T("fbUe4ssOn");
        else if (lastFeedbackMode == "ue4ssOff") feedback.Text = T("fbUe4ssOff");
        else if (lastFeedbackMode == "cmdReply") feedback.Text = translate(lastCmdRaw);
        else feedback.Text = T("fbDefault");
    }

    void loadSettings() {
        loadUe4ssDebugState();
        string iniPath = Path.Combine(folder, "solo.ini");
        if (!File.Exists(iniPath)) {
            // Guard: if solo.ini had all 5 Tank Battle vehicle classes set to 0, restore all 5 checked
            int tbTypeCheckedCount = 0;
            foreach (string tbk in TbVehicleTypeKeys) {
                Control tc;
                if (controls.TryGetValue(tbk, out tc) && tc is CheckBox && ((CheckBox)tc).Checked) tbTypeCheckedCount++;
            }
            if (tbTypeCheckedCount == 0) {
                foreach (string tbk in TbVehicleTypeKeys) {
                    Control tc;
                    if (controls.TryGetValue(tbk, out tc) && tc is CheckBox) ((CheckBox)tc).Checked = true;
                }
            }
            if (syncOffFlankGrSecEnabledFn != null) syncOffFlankGrSecEnabledFn();
            if (syncDefSpGrSecEnabledFn != null) syncDefSpGrSecEnabledFn();
            if (syncAtAmmoEnabledFn != null) syncAtAmmoEnabledFn();
            RebuildQuickDropdowns();
            applyLanguage();
            return;
        }
        suppressAutoSave = true;
        syncingPerf = true;
        syncingQuick = true;
        try {
            int legacyTbBase = -1;
            bool hasTbT1 = false, hasTbT2 = false;
            foreach (string raw in File.ReadAllLines(iniPath)) {
                string s = raw.Trim();
                int eq = s.IndexOf('=');
                if (eq <= 0) continue;
                string k = s.Substring(0, eq).Trim();
                string v = s.Substring(eq + 1).Trim();
                if (k == "Lang") {
                    int ix = Array.IndexOf(langCodes, v);
                    if (ix >= 0) langIdx = ix;
                    continue;
                }
                if (k == "QuickMap") { quickMapKey = v.ToLowerInvariant(); continue; }
                if (k == "QuickMode") { quickModeKey = v.ToLowerInvariant(); continue; }
                if (k == "QuickWeather") { quickWeatherKey = v.ToLowerInvariant(); continue; }
                if (k == "QuickAttacker") {
                    int atk;
                    if (int.TryParse(v, out atk)) quickAttackerVal = (atk == 2) ? 2 : 1;
                    continue;
                }
                if (k == "LanEnabled") { lanEnabled = (v == "1"); continue; }
                if (k == "LanPort") { int lp; if (int.TryParse(v, out lp)) lanPort = Math.Max(1024, Math.Min(65535, lp)); continue; }
                if (k == "LanMaxPlayers") { int lm; if (int.TryParse(v, out lm)) lanMaxPlayers = Math.Max(2, Math.Min(64, lm)); continue; }
                if (k == "LanForceSameTeam") { lanForceSameTeam = (v != "0"); continue; }
                if (k == "LanHumanTeam") { int lt; if (int.TryParse(v, out lt)) lanHumanTeam = (lt == 1) ? 1 : 2; continue; }
                if (k == "LanHumanReplacesBot") { lanHumanReplacesBot = (v != "0"); continue; }
                if (k == "LanUseCloudRelay") { lanUseCloudRelay = (v != "0"); continue; }
                if (k == "PvEServerMode") { pveServerMode = (v == "1"); continue; }
                if (k == "LanPassword") { lanPassword = v; continue; }
                if (k == "LanJoinAddress") { lanJoinAddress = v; continue; }
                if (k == "LanPlayerName") { lanPlayerName = v; continue; }
                if (k == "LanRoomName") { lanRoomName = v; continue; }
                if (k == "HubServer") { hubServerAddress = CloudHubClient.NormalizeHubAddress(v); continue; }
                if (k == "IgnoredUpdateVersion") { ignoredUpdateVersion = v.Trim(); continue; }
                if (k == "TankBattleBaseTanks") {
                    int lv;
                    if (int.TryParse(v, out lv) && lv >= 1 && lv <= 999) legacyTbBase = lv;
                    continue;
                }
                if (k == "TankBattleBaseTanksTeam1") hasTbT1 = true;
                if (k == "TankBattleBaseTanksTeam2") hasTbT2 = true;
                int value;
                Control c;
                if (!controls.TryGetValue(k, out c) || !int.TryParse(v, out value)) continue;
                if (c is CheckBox) ((CheckBox)c).Checked = (value == 1);
                else if (c is ComboBox) {
                    var cb = (ComboBox)c;
                    cb.SelectedIndex = Math.Max(0, Math.Min(value, Math.Max(0, cb.Items.Count - 1)));
                } else {
                    var n = (NumericUpDown)c;
                    n.Value = Math.Max(n.Minimum, Math.Min(n.Maximum, value));
                }
            }
            // Legacy compatibility: if solo.ini only had TankBattleBaseTanks (without Team1/Team2), mirror it to both!
            if (legacyTbBase >= 1) {
                Control c1, c2;
                if (!hasTbT1 && controls.TryGetValue("TankBattleBaseTanksTeam1", out c1) && c1 is NumericUpDown) {
                    var n1 = (NumericUpDown)c1;
                    n1.Value = Math.Max(n1.Minimum, Math.Min(n1.Maximum, legacyTbBase));
                }
                if (!hasTbT2 && controls.TryGetValue("TankBattleBaseTanksTeam2", out c2) && c2 is NumericUpDown) {
                    var n2 = (NumericUpDown)c2;
                    n2.Value = Math.Max(n2.Minimum, Math.Min(n2.Maximum, legacyTbBase));
                }
            }
            // Guard: if solo.ini had all 5 Tank Battle vehicle classes set to 0, restore all 5 checked
            int tbTypeCheckedCount = 0;
            foreach (string tbk in TbVehicleTypeKeys) {
                Control tc;
                if (controls.TryGetValue(tbk, out tc) && tc is CheckBox && ((CheckBox)tc).Checked) tbTypeCheckedCount++;
            }
            if (tbTypeCheckedCount == 0) {
                foreach (string tbk in TbVehicleTypeKeys) {
                    Control tc;
                    if (controls.TryGetValue(tbk, out tc) && tc is CheckBox) ((CheckBox)tc).Checked = true;
                }
            }
            if (syncOffFlankGrSecEnabledFn != null) syncOffFlankGrSecEnabledFn();
            if (syncDefSpGrSecEnabledFn != null) syncDefSpGrSecEnabledFn();
            if (syncAtAmmoEnabledFn != null) syncAtAmmoEnabledFn();
            RebuildQuickDropdowns();
            suppressLangSave = true;
            langBox.SelectedIndex = langIdx;
            suppressLangSave = false;
            applyLanguage();
        } finally {
            syncingQuick = false;
            syncingPerf = false;
            suppressAutoSave = false;
            dirtySettings = false;
        }
    }

    void save() {
        botCapSaveTimer.Stop();
        var data = new StringBuilder("[Solo]\r\n");
        data.AppendLine("Lang=" + langCodes[langIdx]);
        data.AppendLine("QuickMap=" + quickMapKey);
        data.AppendLine("QuickMode=" + quickModeKey);
        data.AppendLine("QuickAttacker=" + quickAttackerVal);
        data.AppendLine("QuickWeather=" + quickWeatherKey);
        foreach (var item in controls) {
            var c = item.Value;
            int v = c is CheckBox ? (((CheckBox)c).Checked ? 1 : 0)
                  : c is ComboBox ? ((ComboBox)c).SelectedIndex
                  : (int)((NumericUpDown)c).Value;
            data.AppendLine(item.Key + "=" + v);
        }
        // Also emit legacy TankBattleBaseTanks for backward compatibility with older scripts/configs
        {
            Control ct1, ct2;
            int t1v = (controls.TryGetValue("TankBattleBaseTanksTeam1", out ct1) && ct1 is NumericUpDown) ? (int)((NumericUpDown)ct1).Value : 5;
            int t2v = (controls.TryGetValue("TankBattleBaseTanksTeam2", out ct2) && ct2 is NumericUpDown) ? (int)((NumericUpDown)ct2).Value : 5;
            data.AppendLine("TankBattleBaseTanks=" + Math.Max(1, (t1v + t2v) / 2));
        }
        data.AppendLine("LanEnabled=" + (lanEnabled ? 1 : 0));
        data.AppendLine("LanPort=" + lanPort);
        data.AppendLine("LanMaxPlayers=" + lanMaxPlayers);
        data.AppendLine("LanForceSameTeam=" + (lanForceSameTeam ? 1 : 0));
        data.AppendLine("LanHumanTeam=" + lanHumanTeam);
        data.AppendLine("LanHumanReplacesBot=" + (lanHumanReplacesBot ? 1 : 0));
        data.AppendLine("LanUseCloudRelay=" + (lanUseCloudRelay ? 1 : 0));
        data.AppendLine("PvEServerMode=" + (pveServerMode ? 1 : 0));
        data.AppendLine("LanPassword=" + (lanPassword ?? ""));
        data.AppendLine("LanJoinAddress=" + (lanJoinAddress ?? ""));
        data.AppendLine("LanPlayerName=" + (lanPlayerName ?? ""));
        data.AppendLine("LanRoomName=" + (lanRoomName ?? ""));
        data.AppendLine("HubServer=" + CloudHubClient.NormalizeHubAddress(hubServerAddress));
        if (!string.IsNullOrEmpty(ignoredUpdateVersion)) data.AppendLine("IgnoredUpdateVersion=" + ignoredUpdateVersion);
        if (!Directory.Exists(folder)) {
            if (string.IsNullOrEmpty(DetectGamePlatform(ResolveGameRoot()))) {
                lastFeedbackMode = "noGameRoot";
                feedback.Text = T("fbNoGameRoot");
                return;
            }
            Directory.CreateDirectory(folder);
        }
        string file = Path.Combine(folder, "solo.ini");
        string temp = file + "." + Process.GetCurrentProcess().Id + ".tmp";
        string content = data.ToString();
        Exception lastErr = null;
        for (int attempt = 0; attempt < 5; attempt++) {
            try {
                File.WriteAllText(temp, content, utf);
                if (File.Exists(file)) {
                    try {
                        File.Replace(temp, file, null);
                    } catch (IOException) {
                        File.Copy(temp, file, true);
                        try { File.Delete(temp); } catch (Exception) { }
                    }
                } else {
                    File.Move(temp, file);
                }
                lastErr = null;
                break;
            } catch (IOException ex) {
                lastErr = ex;
                Thread.Sleep(25);
            } catch (UnauthorizedAccessException ex) {
                lastErr = ex;
                Thread.Sleep(25);
            }
        }
        if (lastErr != null) throw lastErr;
        dirtySettings = false;
        lastSavedTime = DateTime.Now.ToString("HH:mm:ss");
        lastFeedbackMode = "saved";
        feedback.Text = string.Format(T("fbSaved"), lastSavedTime);
    }

    void send(string s) {
        update();
        if (session.Length == 0) {
            lastFeedbackMode = "needMatch";
            feedback.Text = T("fbNeedMatch");
            return;
        }
        string seq = DateTime.UtcNow.Ticks.ToString(CultureInfo.InvariantCulture);
        File.AppendAllText(Path.Combine(folder, "commands.txt"), session + "|" + seq + "|" + s + "\r\n", utf);
        pending = seq;
        lastFeedbackMode = "cmdSent";
        feedback.Text = T("fbCmdSent");
    }

    string translate(string msg) {
        var a = msg.Split(' ');
        string extra = a.Length > 1 ? ("  " + msg.Substring(a[0].Length).Trim()) : "";
        switch (a[0]) {
            case "OK": return T("cmdOK") + extra;
            case "NO_CLASS": return T("cmdNoClass") + extra;
            case "BLOCKED": return T("cmdBlocked");
            case "NO_POINT": return T("cmdNoPoint");
            case "NO_MOTOR": return T("cmdNoMotor");
            case "JOIN": return T("cmdJoin");
            case "ROLE": return T("cmdRole") + extra;
            case "ROLE_QUEUED": return T("cmdRoleQ") + extra;
            case "ROLE_FAIL": return T("cmdRoleFail");
            case "POST": return T("cmdPost");
            case "GARRISON": return T("cmdGarr");
            case "CLEARED":
            case "CLEAR_TANKS":
            case "TANKS_CLEARED":
                return T("cmdCleared") + extra;
            case "TRAVEL":
            case "TRAVELING":
                return T("cmdTravel") + extra;
            case "BAD_MAP":
            case "TRAVEL_FAIL":
                return T("cmdTravelFail") + extra;
            default: return msg;
        }
    }

    string read(string path) {
        using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
        using (var r = new StreamReader(f, utf)) return r.ReadToEnd();
    }

    void UpdateLanBtnBadge() {
        if (lanBtn == null) return;
        if (activeCloudRelay != null && activeCloudRelay.IsRunning) {
            bool zh = (langIdx <= 1);
            lanBtn.Text = (zh ? "● 托管中 :" : "● Hosting :") + activeCloudRelay.RelayPort.ToString(CultureInfo.InvariantCulture);
            lanBtn.BackColor = Color.FromArgb(35, 118, 78);
            lanBtn.ForeColor = Color.White;
            lanBtn.FlatAppearance.BorderColor = lanBtn.BackColor;
        } else {
            lanBtn.Text = T("btnLan");
            lanBtn.BackColor = Color.White;
            lanBtn.ForeColor = ink;
            lanBtn.FlatAppearance.BorderColor = Color.FromArgb(170, 178, 174);
        }
    }

    void update() {
        bool hasWindow = FindGameWindow() != IntPtr.Zero;
        bool gameRunning = hasWindow || IsGameRunning();
        backToGame.Visible = hasWindow;
        if (checkUpdBtn != null) checkUpdBtn.Visible = !hasWindow;
        UpdateLanBtnBadge();
        try {
            string file = Path.Combine(folder, "status.txt");
            if (!File.Exists(file) || (DateTime.UtcNow - File.GetLastWriteTimeUtc(file)).TotalSeconds > 6) {
                lastStatusParts = null;
                UpdateStandbyBannerState(gameRunning);
                session = "";
                return;
            }
            string[] a = read(file).Trim().Split('|');
            if (a.Length != 12) return;
            lastStatusParts = a;
            if (session != a[0]) { session = a[0]; last = a[1]; pending = ""; previousScore = ""; }
            state.Text = string.Format(T("stLiveFmt"), a[3], a[4], a[5], a[6]);
            state.ForeColor = stateNormalColor;
            position.Text = T("posPrefix") + a[8];
            if (a[1] != last || a[1] == pending) {
                lastCmdRaw = a[2];
                lastFeedbackMode = "cmdReply";
                feedback.Text = translate(a[2]);
                last = a[1];
                pending = "";
            }
            summary.Text = string.Format(T("scoreSummaryFmt"), a[4], a[5], a[6], a[7]);
            guns.Text = string.Format(T("scoreGunsFmt"), a[9], a[10], a[11]);
            if (tabs.SelectedTab != scoreTab) return;
            string scoreFile = Path.Combine(folder, "score.tsv");
            if (!File.Exists(scoreFile)) return;
            string rows = read(scoreFile);
            if (rows.Length == 0 || rows == previousScore) return;
            int scroll = grid.FirstDisplayedScrollingRowIndex;
            var sort = grid.SortedColumn;
            var desc = grid.SortOrder != SortOrder.Ascending;
            grid.Rows.Clear();
            foreach (string s in rows.Split('\n')) {
                var p = s.Trim().Split('\t');
                int k, d, v;
                if (p.Length != 5 || !int.TryParse(p[2], out k) || !int.TryParse(p[3], out d) || !int.TryParse(p[4], out v)) continue;
                int row = grid.Rows.Add(
                    p[0] == "0" ? T("scoreSideFriendly") : T("scoreSideEnemy"),
                    p[1] == "PLAYER" ? T("scorePlayer") : p[1], k, d, v);
                grid.Rows[row].DefaultCellStyle.ForeColor = p[0] == "0" ? accent : Color.FromArgb(155, 62, 37);
            }
            if (sort != null) grid.Sort(sort, desc ? System.ComponentModel.ListSortDirection.Descending : System.ComponentModel.ListSortDirection.Ascending);
            else grid.Sort(grid.Columns[4], System.ComponentModel.ListSortDirection.Descending);
            if (scroll > 0 && scroll < grid.Rows.Count) grid.FirstDisplayedScrollingRowIndex = scroll;
            grid.ClearSelection();
            previousScore = rows;
        } catch (IOException) {
        } catch (UnauthorizedAccessException) {
            session = "";
            lastStatusParts = null;
            state.Text = T("stReadErr");
            state.ForeColor = stateWarnColor;
        } finally {
            spawn.Enabled = choose.Enabled = op.Enabled = (session.Length > 0);
            if (btnClearTanks != null) btnClearTanks.Enabled = (session.Length > 0);
            if (btnObsCam != null) btnObsCam.Enabled = IsGameRunning();
        }
    }

    static List<string> EnumerateLocalIPv4Addresses() {
        var list = new List<string>();
        try {
            foreach (NetworkInterface ni in NetworkInterface.GetAllNetworkInterfaces()) {
                if (ni.OperationalStatus != OperationalStatus.Up) continue;
                if (ni.NetworkInterfaceType == NetworkInterfaceType.Loopback) continue;
                var props = ni.GetIPProperties();
                if (props == null) continue;
                foreach (UnicastIPAddressInformation ua in props.UnicastAddresses) {
                    if (ua.Address.AddressFamily != AddressFamily.InterNetwork) continue;
                    string ip = ua.Address.ToString();
                    if (ip.StartsWith("127.") || ip.StartsWith("169.254.")) continue;
                    string n = ni.Name ?? "";
                    string tag = (n.IndexOf("ZeroTier", StringComparison.OrdinalIgnoreCase) >= 0 ||
                                  n.IndexOf("Tailscale", StringComparison.OrdinalIgnoreCase) >= 0 ||
                                  n.IndexOf("Radmin", StringComparison.OrdinalIgnoreCase) >= 0 ||
                                  n.IndexOf("WireGuard", StringComparison.OrdinalIgnoreCase) >= 0)
                        ? (" [" + n + "]") : (" (" + n + ")");
                    list.Add(ip + tag);
                }
            }
        } catch (Exception) { }
        if (list.Count == 0) list.Add("127.0.0.1 (Loopback)");
        return list;
    }

    static string ExtractRawIp(string labeled) {
        if (string.IsNullOrEmpty(labeled)) return "127.0.0.1";
        int sp = labeled.IndexOf(' ');
        return sp > 0 ? labeled.Substring(0, sp).Trim() : labeled.Trim();
    }

    static string QuoteCliArg(string s) {
        if (string.IsNullOrEmpty(s)) return "";
        return s.IndexOf(' ') >= 0 ? ("\"" + s.Replace("\"", "") + "\"") : s;
    }

    string DefaultRoomDisplayName() {
        string hostNick = !string.IsNullOrEmpty(lanPlayerName) ? lanPlayerName : Environment.MachineName;
        if (string.IsNullOrEmpty(hostNick)) hostNick = "Host";
        return hostNick + (langIdx <= 1 ? " 的 PvE 房间" : "'s PvE Room");
    }

    static string ShortFactionCode(int facOpt) {
        switch (facOpt) {
            case 1: return "GER";
            case 2: return "US";
            case 3: return "RU";
            case 4: return "GB";
            case 5: return "DAK";
            case 6: return "B8A";
            default: return "";
        }
    }

    string FriendlyMapCodeLabel(string mapCode) {
        string m = (mapCode ?? "").Trim();
        int slash = m.LastIndexOf('/');
        if (slash >= 0) m = m.Substring(slash + 1);
        string low = m.ToLowerInvariant();
        if (low.Length == 0) return "";
        string mapZh = m;
        if (low.Contains("carentan")) mapZh = "卡朗唐";
        else if (low.Contains("kursk")) mapZh = "库尔斯克";
        else if (low.Contains("phl") || low.Contains("purple")) mapZh = "紫心小道";
        else if (low.Contains("foy")) mapZh = "富瓦";
        else if (low.Contains("omaha")) mapZh = "奥马哈海滩";
        else if (low.Contains("utah")) mapZh = "犹他海滩";
        else if (low.Contains("sta_") || low.Contains("stalingrad")) mapZh = "斯大林格勒";
        else if (low.Contains("stmere") || low.Contains("sme")) mapZh = "圣梅尔埃格利斯";
        else if (low.Contains("smdm") || low.Contains("marie")) mapZh = "圣玛丽迪蒙";
        else if (low.Contains("hurtgen")) mapZh = "许特根森林";
        else if (low.Contains("hill400")) mapZh = "400高地";
        else if (low.Contains("kharkov")) mapZh = "哈尔科夫";
        else if (low.Contains("remagen")) mapZh = "雷马根";
        else if (low.Contains("driel")) mapZh = "德里尔";
        else if (low.Contains("elalamein") || low.Contains("ela_")) mapZh = "阿拉曼";
        else if (low.Contains("mortain")) mapZh = "莫尔坦";
        else if (low.Contains("elsenborn")) mapZh = "埃尔森博恩";
        else if (low.Contains("tobruk")) mapZh = "托布鲁克";
        else if (low.Contains("smolensk")) mapZh = "斯摩棱斯克";
        string modeZh = low.Contains("offensive") ? "进攻" : (low.Contains("skirmish") || low.Contains("_skm")) ? "遭遇战" : "冲突";
        return (langIdx <= 1 && mapZh != m) ? (mapZh + " · " + modeZh) : m;
    }

    HubHostMeta BuildLiveHubHostMeta() {
        string layer = ResolvedQuickLayerPath();
        int slash = layer.LastIndexOf('/');
        string defMap = slash >= 0 ? layer.Substring(slash + 1) : layer;

        int fBots = 30, eBots = 30, f1 = 0, f2 = 0;
        Control c;
        if (controls.TryGetValue("Friendly", out c) && c is NumericUpDown) fBots = (int)((NumericUpDown)c).Value;
        if (controls.TryGetValue("Enemy", out c) && c is NumericUpDown) eBots = (int)((NumericUpDown)c).Value;
        if (controls.TryGetValue("FactionTeam1", out c) && c is ComboBox) f1 = Math.Max(0, ((ComboBox)c).SelectedIndex);
        if (controls.TryGetValue("FactionTeam2", out c) && c is ComboBox) f2 = Math.Max(0, ((ComboBox)c).SelectedIndex);

        var meta = new HubHostMeta {
            Name = !string.IsNullOrEmpty(lanRoomName) ? lanRoomName : DefaultRoomDisplayName(),
            HostName = !string.IsNullOrEmpty(lanPlayerName) ? lanPlayerName : Environment.MachineName,
            MapCode = defMap,
            MapLabel = FriendlyMapCodeLabel(defMap),
            Pve = lanForceSameTeam,
            Humans = 1,
            MaxHumans = lanMaxPlayers,
            Bots = fBots + eBots,
            HasPassword = !string.IsNullOrEmpty(lanPassword),
            InMatch = false
        };

        // Read live match state from lan_status.txt written by main.lua while in battlefield
        try {
            string lf = Path.Combine(folder, "lan_status.txt");
            if (IsGameRunning() && File.Exists(lf) && (DateTime.UtcNow - File.GetLastWriteTimeUtc(lf)).TotalSeconds <= 10.0) {
                string txt = read(lf);
                foreach (string raw in txt.Split('\n')) {
                    string ln = raw.Trim();
                    int eq = ln.IndexOf('=');
                    if (eq <= 0) continue;
                    string k = ln.Substring(0, eq).Trim();
                    string v = ln.Substring(eq + 1).Trim();
                    int iv;
                    if (k == "inMatch") meta.InMatch = (v == "1");
                    else if (k == "map" && v.Length > 0) { meta.MapCode = v; meta.MapLabel = FriendlyMapCodeLabel(v); }
                    else if (k == "humans" && int.TryParse(v, out iv)) meta.Humans = Math.Max(1, iv);
                    else if (k == "maxHumans" && int.TryParse(v, out iv)) meta.MaxHumans = Math.Max(2, iv);
                    else if (k == "bots" && int.TryParse(v, out iv)) meta.Bots = Math.Max(0, iv);
                    else if (k == "f1" && int.TryParse(v, out iv)) f1 = iv;
                    else if (k == "f2" && int.TryParse(v, out iv)) f2 = iv;
                    else if (k == "pve") meta.Pve = (v != "0");
                }
            }
        } catch (Exception) { }

        string s1 = ShortFactionCode(f1), s2 = ShortFactionCode(f2);
        if (s1.Length > 0 || s2.Length > 0) {
            meta.Factions = (s1.Length > 0 ? s1 : "Map") + " vs " + (s2.Length > 0 ? s2 : "Map");
        } else {
            meta.Factions = meta.Pve ? "PvE" : "PvP";
        }
        return meta;
    }

    bool StartCloudHostRelay(out string error) {
        StopCloudHostRelay();
        var relay = new CloudHostRelay(hubServerAddress, lanPort, BuildLiveHubHostMeta);
        if (!relay.Start(out error)) {
            relay.Dispose();
            return false;
        }
        activeCloudRelay = relay;
        UpdateLanBtnBadge();
        return true;
    }

    void StopCloudHostRelay() {
        var r = activeCloudRelay;
        activeCloudRelay = null;
        if (r != null) {
            try { r.Stop(); } catch (Exception) { }
            try { r.Dispose(); } catch (Exception) { }
        }
        try { UpdateLanBtnBadge(); } catch (Exception) { }
    }

    void CheckForUpdatesAsync(bool manual) {
        if (updateCheckBusy) return;
        updateCheckBusy = true;
        string targetHub = CloudHubClient.NormalizeHubAddress(hubServerAddress);
        bool zh = (langIdx <= 1);
        ThreadPool.QueueUserWorkItem(delegate {
            string err;
            HubVersionInfo info = CloudHubClient.FetchLatestVersion(targetHub, out err);
            try {
                if (IsDisposed || !IsHandleCreated) { updateCheckBusy = false; return; }
                BeginInvoke((MethodInvoker)delegate {
                    updateCheckBusy = false;
                    if (IsDisposed) return;
                    if (info == null) {
                        if (manual) {
                            MessageBox.Show(this,
                                (zh ? "无法连接更新服务器 (" + targetHub + ")：\n" + err : "Could not reach update server (" + targetHub + "):\n" + err),
                                zh ? "检查更新" : "Check for Updates", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                        }
                        return;
                    }
                    if (!info.HasUpdateConfig || string.IsNullOrEmpty(info.Version) || CloudHubClient.CompareVersions(info.Version, CloudHubClient.AppVersion) <= 0) {
                        if (manual) {
                            MessageBox.Show(this,
                                zh ? ("当前已是最新版本 v" + CloudHubClient.AppVersion + "！") : ("You are already on the latest version (v" + CloudHubClient.AppVersion + ")."),
                                zh ? "检查更新" : "Check for Updates", MessageBoxButtons.OK, MessageBoxIcon.Information);
                        }
                        return;
                    }
                    if (!manual && !info.ForceUpdate && string.Equals(info.Version, ignoredUpdateVersion, StringComparison.OrdinalIgnoreCase)) {
                        return;
                    }
                    ShowUpdateDialog(info);
                });
            } catch (Exception) {
                updateCheckBusy = false;
            }
        });
    }

    static string FormatByteSize(long bytes) {
        if (bytes >= 1024L * 1024L * 1024L) return (bytes / (1024.0 * 1024.0 * 1024.0)).ToString("0.00", CultureInfo.InvariantCulture) + " GB";
        if (bytes >= 1024L * 1024L) return (bytes / (1024.0 * 1024.0)).ToString("0.0", CultureInfo.InvariantCulture) + " MB";
        if (bytes >= 1024L) return (bytes / 1024.0).ToString("0.0", CultureInfo.InvariantCulture) + " KB";
        return bytes.ToString(CultureInfo.InvariantCulture) + " B";
    }

    void ShowUpdateDialog(HubVersionInfo info) {
        bool zh = (langIdx <= 1);
        bool canDirectZip = CloudHubClient.IsDirectZipUrl(info.DownloadUrl);
        string gameRoot = ResolveGameRoot();
        bool hasRoot = !string.IsNullOrEmpty(gameRoot) && Directory.Exists(gameRoot);
        bool autoInstall = canDirectZip && hasRoot;

        using (var dlg = new Form {
            Text = zh ? "发现新版本" : "Update Available",
            StartPosition = FormStartPosition.CenterParent,
            FormBorderStyle = FormBorderStyle.FixedDialog,
            MaximizeBox = false,
            MinimizeBox = false,
            BackColor = paper,
            Font = new Font("Microsoft YaHei UI", 9.0f),
            ClientSize = new Size(540, 402),
            TopMost = TopMost
        }) {
            Panel hdr = new Panel { Bounds = new Rectangle(0, 0, 540, 58), BackColor = ink };
            dlg.Controls.Add(hdr);
            string heading = !string.IsNullOrEmpty(info.Title) ? info.Title : (zh ? ("发现新版本 v" + info.Version) : ("New Version v" + info.Version));
            mkLabel(hdr, heading, 18, 7, 504, 24, Color.White, 11.5f, true);
            string sub = string.Format(
                zh ? "当前版本: v{0}   →   最新版本: v{1}{2}{3}" : "Current: v{0}   ->   Latest: v{1}{2}{3}",
                CloudHubClient.AppVersion,
                info.Version,
                string.IsNullOrEmpty(info.ReleaseDate) ? "" : ("   (" + info.ReleaseDate + ")"),
                info.FileSize > 0 ? ("   [" + FormatByteSize(info.FileSize) + "]") : "");
            mkLabel(hdr, sub, 18, 33, 504, 18, Color.FromArgb(165, 210, 195), 8.5f, false);

            mkLabel(dlg, zh ? "更新内容：" : "What's New:", 18, 68, 220, 20, ink, 9.2f, true);
            string normNotes = (info.Notes ?? "").Replace("\r\n", "\n").Replace("\n", "\r\n");
            if (string.IsNullOrEmpty(normNotes.Trim())) {
                normNotes = zh ? "本次包含常规稳定性与体验优化，建议更新。" : "Bug fixes and stability improvements.";
            }
            var txtNotes = new TextBox {
                Bounds = new Rectangle(18, 92, 504, 186),
                Multiline = true,
                ReadOnly = true,
                TabStop = false,
                ScrollBars = ScrollBars.Vertical,
                BackColor = Color.White,
                ForeColor = ink,
                Font = new Font("Microsoft YaHei UI", 9.0f),
                Text = normNotes
            };
            dlg.Controls.Add(txtNotes);

            var lblFeedbackGroup = new Label {
                Bounds = new Rectangle(18, 284, 504, 20),
                Font = new Font("Microsoft YaHei UI", 8.8f, FontStyle.Bold),
                ForeColor = accent,
                Cursor = Cursors.Hand,
                Text = zh ? "加群1127988475反馈问题（点击复制群号）" : "Feedback / QQ Group: 1127988475 (Click to copy)"
            };
            lblFeedbackGroup.Click += delegate {
                try { Clipboard.SetText("1127988475"); } catch (Exception) { }
                lblFeedbackGroup.Text = zh ? "加群1127988475反馈问题（已复制群号！）" : "Feedback / QQ Group: 1127988475 (Copied!)";
            };
            dlg.Controls.Add(lblFeedbackGroup);

            var lblProg = new Label {
                Bounds = new Rectangle(18, 308, 504, 18),
                Font = new Font("Microsoft YaHei UI", 8.4f),
                ForeColor = muted,
                Text = ""
            };
            dlg.Controls.Add(lblProg);

            var prog = new ProgressBar {
                Bounds = new Rectangle(18, 328, 504, 14),
                Minimum = 0,
                Maximum = 100,
                Value = 0,
                Visible = false
            };
            dlg.Controls.Add(prog);

            var btnUpdate = new Button {
                Text = zh ? "立即更新" : "Update Now",
                Bounds = new Rectangle(18, 352, 132, 34),
                FlatStyle = FlatStyle.Flat,
                BackColor = Color.FromArgb(35, 118, 78),
                ForeColor = Color.White,
                Font = new Font("Microsoft YaHei UI", 9.2f, FontStyle.Bold),
                Cursor = Cursors.Hand
            };
            btnUpdate.FlatAppearance.BorderColor = btnUpdate.BackColor;
            dlg.Controls.Add(btnUpdate);

            var btnBrowser = new Button {
                Text = zh ? "浏览器下载" : "Open Link",
                Bounds = new Rectangle(160, 352, 108, 34),
                FlatStyle = FlatStyle.Flat,
                BackColor = Color.White,
                ForeColor = ink,
                Cursor = Cursors.Hand,
                Visible = !string.IsNullOrEmpty(info.DownloadUrl)
            };
            btnBrowser.FlatAppearance.BorderColor = Color.FromArgb(170, 178, 174);
            dlg.Controls.Add(btnBrowser);

            var btnIgnore = new Button {
                Text = zh ? "忽略此版本" : "Ignore Version",
                Bounds = new Rectangle(296, 352, 110, 34),
                FlatStyle = FlatStyle.Flat,
                BackColor = Color.White,
                ForeColor = muted,
                Cursor = Cursors.Hand,
                Visible = !info.ForceUpdate
            };
            btnIgnore.FlatAppearance.BorderColor = Color.FromArgb(178, 184, 180);
            dlg.Controls.Add(btnIgnore);

            var btnLater = new Button {
                Text = zh ? "稍后再说" : "Later",
                Bounds = new Rectangle(414, 352, 108, 34),
                FlatStyle = FlatStyle.Flat,
                BackColor = Color.White,
                ForeColor = ink,
                Cursor = Cursors.Hand
            };
            btnLater.FlatAppearance.BorderColor = Color.FromArgb(170, 178, 174);
            dlg.Controls.Add(btnLater);

            bool downloading = false;
            bool cancelRequested = false;

            btnBrowser.Click += delegate {
                if (!string.IsNullOrEmpty(info.DownloadUrl)) {
                    try { Process.Start(new ProcessStartInfo(info.DownloadUrl) { UseShellExecute = true }); } catch (Exception) { }
                }
            };

            btnIgnore.Click += delegate {
                ignoredUpdateVersion = info.Version;
                try { save(); } catch (Exception) { }
                dlg.Close();
            };

            btnLater.Click += delegate {
                if (downloading) {
                    cancelRequested = true;
                    lblProg.Text = zh ? "正在取消下载..." : "Cancelling...";
                    return;
                }
                dlg.Close();
            };

            dlg.FormClosing += delegate(object s, FormClosingEventArgs e) {
                if (downloading && !cancelRequested) {
                    cancelRequested = true;
                }
            };

            btnUpdate.Click += delegate {
                if (downloading) return;
                if (string.IsNullOrEmpty(info.DownloadUrl)) {
                    MessageBox.Show(dlg, zh ? "服务器未配置下载地址，请手动前往发布页下载。" : "No download URL configured on server.", dlg.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return;
                }
                if (!autoInstall) {
                    try { Process.Start(new ProcessStartInfo(info.DownloadUrl) { UseShellExecute = true }); } catch (Exception) { }
                    dlg.Close();
                    return;
                }
                if (IsGameRunning()) {
                    MessageBox.Show(dlg,
                        zh ? "检测到游戏正在运行，请先关闭游戏再点击「立即更新」，以免核心 DLL 被占用无法覆盖。" : "Please close Hell Let Loose first so mod files are not locked during update.",
                        dlg.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return;
                }

                downloading = true;
                cancelRequested = false;
                btnUpdate.Enabled = false;
                btnIgnore.Enabled = false;
                btnLater.Text = zh ? "取消" : "Cancel";
                prog.Visible = true;
                prog.Value = 0;
                lblProg.ForeColor = accent;
                lblProg.Text = zh ? "正在连接服务器下载更新包..." : "Connecting to download update...";

                string dlUrl = info.DownloadUrl;
                long expectedSize = info.FileSize;
                string expectedSha = (info.Sha256 ?? "").Trim().ToLowerInvariant();
                string exePath = Application.ExecutablePath;
                int myPid = Process.GetCurrentProcess().Id;

                ThreadPool.QueueUserWorkItem(delegate {
                    string tempZip = Path.Combine(Path.GetTempPath(), "hll_solo_update_" + myPid + ".zip");
                    try {
                        try { ServicePointManager.SecurityProtocol |= (SecurityProtocolType)3072; } catch (Exception) { }
                        var req = (HttpWebRequest)WebRequest.Create(dlUrl);
                        req.Method = "GET";
                        if (dlUrl.StartsWith("http://", StringComparison.OrdinalIgnoreCase)) req.Proxy = null;
                        req.Timeout = 15000;
                        req.ReadWriteTimeout = 30000;
                        using (var resp = (HttpWebResponse)req.GetResponse())
                        using (Stream rs = resp.GetResponseStream())
                        using (var fs = new FileStream(tempZip, FileMode.Create, FileAccess.Write, FileShare.None))
                        using (var sha = SHA256.Create()) {
                            long total = resp.ContentLength > 0 ? resp.ContentLength : expectedSize;
                            byte[] buf = new byte[65536];
                            long done = 0;
                            long lastTick = 0;
                            int n;
                            while ((n = rs.Read(buf, 0, buf.Length)) > 0) {
                                if (cancelRequested) throw new OperationCanceledException();
                                fs.Write(buf, 0, n);
                                sha.TransformBlock(buf, 0, n, null, 0);
                                done += n;
                                long now = Environment.TickCount;
                                if (now - lastTick >= 120 || done == total) {
                                    lastTick = now;
                                    int pct = (total > 0) ? Math.Max(0, Math.Min(100, (int)((done * 100L) / total))) : 0;
                                    long snapDone = done;
                                    long snapTotal = total;
                                    if (!dlg.IsDisposed && dlg.IsHandleCreated) {
                                        try {
                                            dlg.BeginInvoke((MethodInvoker)delegate {
                                                if (dlg.IsDisposed) return;
                                                prog.Style = (snapTotal > 0) ? ProgressBarStyle.Blocks : ProgressBarStyle.Marquee;
                                                if (snapTotal > 0) prog.Value = pct;
                                                lblProg.Text = snapTotal > 0
                                                    ? string.Format(zh ? "正在下载更新包... {0} / {1} ({2}%)" : "Downloading... {0} / {1} ({2}%)", FormatByteSize(snapDone), FormatByteSize(snapTotal), pct)
                                                    : string.Format(zh ? "正在下载更新包... {0}" : "Downloading... {0}", FormatByteSize(snapDone));
                                            });
                                        } catch (Exception) { }
                                    }
                                }
                            }
                            sha.TransformFinalBlock(new byte[0], 0, 0);
                            if (expectedSha.Length == 64) {
                                var hex = new StringBuilder(64);
                                byte[] hash = sha.Hash;
                                for (int i = 0; i < hash.Length; i++) hex.Append(hash[i].ToString("x2", CultureInfo.InvariantCulture));
                                if (!string.Equals(hex.ToString(), expectedSha, StringComparison.OrdinalIgnoreCase)) {
                                    throw new InvalidOperationException(zh ? "更新包 SHA-256 校验失败，文件可能已损坏。" : "Update ZIP SHA-256 verification failed.");
                                }
                            }
                        }

                        // Write resilient PowerShell self-updater script so locked EXE/DLLs update cleanly after exit
                        string psPath = Path.Combine(Path.GetTempPath(), "hll_solo_apply_" + myPid + ".ps1");
                        string stageDir = Path.Combine(Path.GetTempPath(), "hll_solo_stage_" + myPid);
                        string psBody =
                            "$ErrorActionPreference = 'Stop'\r\n" +
                            "$pidToWait = " + myPid + "\r\n" +
                            "$zipPath = '" + tempZip.Replace("'", "''") + "'\r\n" +
                            "$stage = '" + stageDir.Replace("'", "''") + "'\r\n" +
                            "$dest = '" + gameRoot.Replace("'", "''") + "'\r\n" +
                            "$relaunch = '" + exePath.Replace("'", "''") + "'\r\n" +
                            "for ($i = 0; $i -lt 40; $i++) { if (-not (Get-Process -Id $pidToWait -ErrorAction SilentlyContinue)) { break }; Start-Sleep -Milliseconds 250 }\r\n" +
                            "Start-Sleep -Milliseconds 400\r\n" +
                            "if (Test-Path $stage) { Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue }\r\n" +
                            "Expand-Archive -LiteralPath $zipPath -DestinationPath $stage -Force\r\n" +
                            "$srcRoot = $stage\r\n" +
                            "if (-not (Test-Path (Join-Path $srcRoot 'HLL'))) {\r\n" +
                            "    $hit = Get-ChildItem -Path $stage -Directory -Recurse | Where-Object { Test-Path (Join-Path $_.FullName 'HLL') } | Select-Object -First 1\r\n" +
                            "    if ($hit) { $srcRoot = $hit.FullName }\r\n" +
                            "}\r\n" +
                            "$iniRel = 'HLL\\Binaries\\Win64\\ue4ss\\Mods\\HLLBotFix\\solo.ini'\r\n" +
                            "$userIni = Join-Path $dest $iniRel\r\n" +
                            "$savedIni = $null\r\n" +
                            "if (Test-Path $userIni) { $savedIni = [System.IO.File]::ReadAllBytes($userIni) }\r\n" +
                            "Copy-Item -Path (Join-Path $srcRoot '*') -Destination $dest -Recurse -Force\r\n" +
                            "if ($null -ne $savedIni) { [System.IO.File]::WriteAllBytes($userIni, $savedIni) }\r\n" +
                            "$cnExe = Join-Path $dest '单机控制台.exe'\r\n" +
                            "$enExe = Join-Path $dest 'HLLSoloConsole.exe'\r\n" +
                            "if ((Test-Path $cnExe) -and ($relaunch -ieq $enExe) -and (-not (Test-Path $enExe))) { Copy-Item $cnExe $enExe -Force }\r\n" +
                            "Remove-Item $zipPath -Force -ErrorAction SilentlyContinue\r\n" +
                            "Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue\r\n" +
                            "if (Test-Path $relaunch) { Start-Process -FilePath $relaunch -WorkingDirectory $dest } elseif (Test-Path $cnExe) { Start-Process -FilePath $cnExe -WorkingDirectory $dest }\r\n";
                        File.WriteAllText(psPath, psBody, new UTF8Encoding(true));

                        if (!dlg.IsDisposed && dlg.IsHandleCreated) {
                            dlg.BeginInvoke((MethodInvoker)delegate {
                                if (dlg.IsDisposed) return;
                                downloading = false;
                                lblProg.Text = zh ? "下载完成，正在自动解压覆盖并重启启动器..." : "Downloaded! Applying update and restarting...";
                                prog.Value = 100;
                                StopCloudHostRelay();
                                Process.Start(new ProcessStartInfo("powershell.exe",
                                    "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File " + QuoteCliArg(psPath)) {
                                    UseShellExecute = false,
                                    CreateNoWindow = true
                                });
                                dlg.Close();
                                Application.Exit();
                            });
                        }
                    } catch (OperationCanceledException) {
                        try { if (File.Exists(tempZip)) File.Delete(tempZip); } catch (Exception) { }
                        if (!dlg.IsDisposed && dlg.IsHandleCreated) {
                            try {
                                dlg.BeginInvoke((MethodInvoker)delegate {
                                    if (dlg.IsDisposed) return;
                                    downloading = false;
                                    btnUpdate.Enabled = true;
                                    btnIgnore.Enabled = true;
                                    btnLater.Text = zh ? "稍后再说" : "Later";
                                    prog.Visible = false;
                                    lblProg.ForeColor = muted;
                                    lblProg.Text = zh ? "已取消下载。" : "Download cancelled.";
                                });
                            } catch (Exception) { }
                        }
                    } catch (Exception ex) {
                        try { if (File.Exists(tempZip)) File.Delete(tempZip); } catch (Exception) { }
                        if (!dlg.IsDisposed && dlg.IsHandleCreated) {
                            try {
                                dlg.BeginInvoke((MethodInvoker)delegate {
                                    if (dlg.IsDisposed) return;
                                    downloading = false;
                                    btnUpdate.Enabled = true;
                                    btnIgnore.Enabled = true;
                                    btnLater.Text = zh ? "稍后再说" : "Later";
                                    prog.Visible = false;
                                    lblProg.ForeColor = Color.FromArgb(182, 56, 56);
                                    lblProg.Text = (zh ? "下载失败：" : "Download failed: ") + ex.Message;
                                    MessageBox.Show(dlg,
                                        (zh ? "自动下载更新失败：\n" + ex.Message + "\n\n您也可以点击「浏览器下载」手动下载覆盖。" : "Auto-download failed:\n" + ex.Message + "\n\nYou can click 'Open Link' to download manually."),
                                        dlg.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                                });
                            } catch (Exception) { }
                        }
                    }
                });
            };

            dlg.Shown += delegate {
                txtNotes.SelectionStart = 0;
                txtNotes.SelectionLength = 0;
                btnUpdate.Focus();
            };

            dlg.ShowDialog(this);
        }
    }

    void OpenLanServerDialog() {
        bool zh = (langIdx <= 1);
        using (var dlg = new Form {
            Text = zh ? "联机大厅 & 云中转自建服（真人+BOT vs 全BOT）" : "Online Server Browser & Cloud Relay Host (PvE)",
            StartPosition = FormStartPosition.CenterParent,
            FormBorderStyle = FormBorderStyle.FixedDialog,
            MaximizeBox = false,
            MinimizeBox = false,
            BackColor = paper,
            Font = new Font("Microsoft YaHei UI", 9.0f),
            ClientSize = new Size(780, 576),
            TopMost = TopMost
        }) {
            var fNorm = new Font("Microsoft YaHei UI", 9.0f, FontStyle.Regular);
            var fBold = new Font("Microsoft YaHei UI", 9.0f, FontStyle.Bold);

            // Top Banner
            Panel hdr = new Panel { Bounds = new Rectangle(0, 0, 780, 42), BackColor = ink };
            dlg.Controls.Add(hdr);
            mkLabel(hdr, zh ? "联机大厅 · 在线服务器列表 & 云中转建房" : "Online Lobby · Server Browser & Cloud Relay Hosting",
                18, 9, 740, 24, Color.White, 12.0f, true);

            // Hub Address & Status Bar
            Panel hubBar = new Panel { Bounds = new Rectangle(16, 50, 748, 34), BackColor = Color.FromArgb(238, 242, 240) };
            dlg.Controls.Add(hubBar);
            hubBar.Controls.Add(new Label { Text = zh ? "中介大厅:" : "Hub Server:", Bounds = new Rectangle(10, 8, 72, 20), Font = fBold, ForeColor = ink });
            var txtHub = new TextBox {
                Bounds = new Rectangle(84, 5, 196, 24),
                Text = CloudHubClient.NormalizeHubAddress(hubServerAddress),
                Font = fNorm
            };
            hubBar.Controls.Add(txtHub);
            var btnRefreshTop = new Button {
                Text = zh ? "刷新列表" : "Refresh",
                Bounds = new Rectangle(288, 4, 86, 26),
                FlatStyle = FlatStyle.Flat, BackColor = Color.White, ForeColor = ink, Cursor = Cursors.Hand
            };
            btnRefreshTop.FlatAppearance.BorderColor = Color.FromArgb(170, 178, 174);
            hubBar.Controls.Add(btnRefreshTop);
            var lblHubStat = new Label {
                Text = zh ? "正在连接大厅..." : "Connecting to hub...",
                Bounds = new Rectangle(384, 8, 354, 20),
                Font = fBold, ForeColor = muted, TextAlign = ContentAlignment.MiddleRight
            };
            hubBar.Controls.Add(lblHubStat);

            // Active Cloud Hosting Banner (visible only when currently hosting via relay)
            Panel hostLiveBar = new Panel {
                Bounds = new Rectangle(16, 88, 748, 32),
                BackColor = Color.FromArgb(223, 244, 232),
                Visible = (activeCloudRelay != null && activeCloudRelay.IsRunning)
            };
            dlg.Controls.Add(hostLiveBar);
            var lblHostLive = new Label {
                Bounds = new Rectangle(10, 7, 520, 20),
                Font = fBold, ForeColor = Color.FromArgb(22, 95, 58)
            };
            hostLiveBar.Controls.Add(lblHostLive);
            var btnCopyRelay = new Button {
                Text = zh ? "复制中转地址" : "Copy Relay Addr",
                Bounds = new Rectangle(536, 3, 108, 26),
                FlatStyle = FlatStyle.Flat, BackColor = Color.White, ForeColor = ink, Cursor = Cursors.Hand
            };
            btnCopyRelay.FlatAppearance.BorderColor = Color.FromArgb(140, 185, 158);
            hostLiveBar.Controls.Add(btnCopyRelay);
            var btnStopRelay = new Button {
                Text = zh ? "停止托管" : "Stop Hosting",
                Bounds = new Rectangle(650, 3, 90, 26),
                FlatStyle = FlatStyle.Flat, BackColor = Color.FromArgb(182, 56, 56), ForeColor = Color.White,
                Font = fBold, Cursor = Cursors.Hand
            };
            btnStopRelay.FlatAppearance.BorderColor = btnStopRelay.BackColor;
            hostLiveBar.Controls.Add(btnStopRelay);

            // Two-Tab Control
            var lanTabs = new TabControl {
                Bounds = new Rectangle(16, 126, 748, 412),
                Font = fNorm
            };
            dlg.Controls.Add(lanTabs);

            var tabBrowse = new TabPage(zh ? " 在线服务器列表（加入游戏） " : " Online Servers (Join) ") { BackColor = paper };
            var tabHost = new TabPage(zh ? " 我要当房主（创建房间 / PvE服） " : " Host a Room / PvE Server ") { BackColor = paper };
            lanTabs.TabPages.Add(tabBrowse);
            lanTabs.TabPages.Add(tabHost);

            // ==================== TAB 1: SERVER BROWSER ====================
            var lv = new ListView {
                Bounds = new Rectangle(10, 10, 720, 248),
                View = View.Details,
                FullRowSelect = true,
                GridLines = true,
                MultiSelect = false,
                HideSelection = false,
                Font = fNorm,
                BackColor = Color.White
            };
            lv.Columns.Add(zh ? "状态" : "Status", 66);
            lv.Columns.Add(zh ? "房间名称" : "Room Name", 182);
            lv.Columns.Add(zh ? "当前地图" : "Map", 132);
            lv.Columns.Add(zh ? "模式 / 阵营" : "Mode / Factions", 104);
            lv.Columns.Add(zh ? "真人" : "Humans", 58);
            lv.Columns.Add(zh ? "AI" : "Bots", 46);
            lv.Columns.Add(zh ? "密码" : "Lock", 50);
            lv.Columns.Add(zh ? "延迟" : "Ping", 56);
            tabBrowse.Controls.Add(lv);

            var lblEmptyHint = new Label {
                Text = zh ? "当前暂无在线房间。点击上方「我要当房主」标签页即可一键开房并自动显示在这里！" : "No online rooms right now. Switch to 'Host a Room' to start one!",
                Bounds = new Rectangle(12, 262, 716, 20),
                Font = new Font("Microsoft YaHei UI", 8.5f), ForeColor = muted
            };
            tabBrowse.Controls.Add(lblEmptyHint);

            tabBrowse.Controls.Add(new Label { Text = zh ? "联机昵称:" : "Nickname:", Bounds = new Rectangle(12, 292, 68, 22), Font = fNorm, ForeColor = ink });
            var txtJoinNick = new TextBox { Bounds = new Rectangle(82, 289, 134, 24), Text = lanPlayerName ?? "", Font = fNorm };
            tabBrowse.Controls.Add(txtJoinNick);

            tabBrowse.Controls.Add(new Label { Text = zh ? "房间密码:" : "Password:", Bounds = new Rectangle(228, 292, 68, 22), Font = fNorm, ForeColor = ink });
            var txtJoinPass = new TextBox { Bounds = new Rectangle(298, 289, 126, 24), Text = lanPassword ?? "", Font = fNorm };
            tabBrowse.Controls.Add(txtJoinPass);

            var btnJoinSelected = new Button {
                Text = zh ? "加入选中服务器" : "Join Selected Server",
                Bounds = new Rectangle(438, 284, 174, 34),
                FlatStyle = FlatStyle.Flat, BackColor = accent, ForeColor = Color.White,
                Font = fBold, Cursor = Cursors.Hand
            };
            btnJoinSelected.FlatAppearance.BorderColor = accent;
            tabBrowse.Controls.Add(btnJoinSelected);

            var btnGoHostTab = new Button {
                Text = zh ? "去当房主 ->" : "Host Room ->",
                Bounds = new Rectangle(620, 284, 110, 34),
                FlatStyle = FlatStyle.Flat, BackColor = Color.White, ForeColor = ink, Cursor = Cursors.Hand
            };
            btnGoHostTab.FlatAppearance.BorderColor = Color.FromArgb(170, 178, 174);
            btnGoHostTab.Click += delegate { lanTabs.SelectedTab = tabHost; };
            tabBrowse.Controls.Add(btnGoHostTab);

            // Manual Direct IP Fallback Row
            Panel directRow = new Panel { Bounds = new Rectangle(10, 330, 720, 44), BackColor = Color.FromArgb(242, 244, 242) };
            tabBrowse.Controls.Add(directRow);
            directRow.Controls.Add(new Label { Text = zh ? "手动直连 (局域网/自定义 IP:端口):" : "Manual Direct IP:Port:", Bounds = new Rectangle(10, 12, 212, 20), Font = new Font("Microsoft YaHei UI", 8.6f), ForeColor = muted });
            var txtDirect = new TextBox {
                Bounds = new Rectangle(226, 9, 344, 24),
                Text = string.IsNullOrEmpty(lanJoinAddress) ? "127.0.0.1:7777" : lanJoinAddress,
                Font = fNorm
            };
            directRow.Controls.Add(txtDirect);
            var btnDirectJoin = new Button {
                Text = zh ? "直连加入" : "Direct Join",
                Bounds = new Rectangle(580, 7, 128, 28),
                FlatStyle = FlatStyle.Flat, BackColor = Color.White, ForeColor = ink, Font = fBold, Cursor = Cursors.Hand
            };
            btnDirectJoin.FlatAppearance.BorderColor = Color.FromArgb(150, 162, 158);
            directRow.Controls.Add(btnDirectJoin);

            // ==================== TAB 2: HOST / PVE SERVER ====================
            tabHost.Controls.Add(new Label { Text = zh ? "房间名称:" : "Room Name:", Bounds = new Rectangle(16, 18, 76, 22), Font = fBold, ForeColor = ink });
            var txtRoomName = new TextBox {
                Bounds = new Rectangle(96, 15, 290, 24),
                Text = !string.IsNullOrEmpty(lanRoomName) ? lanRoomName : DefaultRoomDisplayName(),
                Font = fNorm
            };
            tabHost.Controls.Add(txtRoomName);

            tabHost.Controls.Add(new Label { Text = zh ? "房主昵称:" : "Host Name:", Bounds = new Rectangle(406, 18, 76, 22), Font = fNorm, ForeColor = ink });
            var txtHostNick = new TextBox { Bounds = new Rectangle(484, 15, 236, 24), Text = lanPlayerName ?? "", Font = fNorm };
            tabHost.Controls.Add(txtHostNick);

            var chkSame = new CheckBox {
                Text = zh ? "PvE 同阵营锁定（所有真人玩家自动与友军 BOT 一边，敌方全为 BOT）" : "PvE Same-Team Lock (All Humans + Friendly Bots vs All Enemy Bots)",
                Bounds = new Rectangle(16, 54, 706, 24), Checked = lanForceSameTeam, Font = fNorm, ForeColor = ink
            };
            tabHost.Controls.Add(chkSame);

            var chkReplaceBot = new CheckBox {
                Text = zh ? "进一个真人自动踢一个己方 AI，退一个真人自动补回（保持双方总人数平衡）" : "1-for-1 Human Replaces AI (each joining human retires 1 friendly bot)",
                Bounds = new Rectangle(16, 84, 706, 24), Checked = lanHumanReplacesBot, Font = fNorm, ForeColor = ink
            };
            tabHost.Controls.Add(chkReplaceBot);

            tabHost.Controls.Add(new Label { Text = zh ? "最大真人:" : "Max Humans:", Bounds = new Rectangle(16, 124, 76, 22), Font = fNorm, ForeColor = ink });
            var numMax = new NumericUpDown { Bounds = new Rectangle(96, 121, 76, 24), Minimum = 2, Maximum = 32, Value = Math.Max(2, Math.Min(32, lanMaxPlayers)), Font = fNorm };
            tabHost.Controls.Add(numMax);

            tabHost.Controls.Add(new Label { Text = zh ? "房间密码:" : "Password:", Bounds = new Rectangle(192, 124, 74, 22), Font = fNorm, ForeColor = ink });
            var txtHostPass = new TextBox { Bounds = new Rectangle(268, 121, 136, 24), Text = lanPassword ?? "", Font = fNorm };
            tabHost.Controls.Add(txtHostPass);
            tabHost.Controls.Add(new Label { Text = zh ? "(留空为公开房)" : "(blank = public)", Bounds = new Rectangle(410, 124, 114, 20), Font = new Font("Microsoft YaHei UI", 8.2f), ForeColor = muted });

            tabHost.Controls.Add(new Label { Text = zh ? "本地端口:" : "Local UDP:", Bounds = new Rectangle(532, 124, 74, 22), Font = fNorm, ForeColor = ink });
            var numPort = new NumericUpDown { Bounds = new Rectangle(610, 121, 110, 24), Minimum = 1024, Maximum = 65535, Value = Math.Max(1024, Math.Min(65535, lanPort)), Font = fNorm };
            tabHost.Controls.Add(numPort);

            tabHost.Controls.Add(new Label { Text = zh ? "真人阵营:" : "Human Team:", Bounds = new Rectangle(16, 162, 76, 22), Font = fNorm, ForeColor = ink });
            var cbTeam = new ComboBox { Bounds = new Rectangle(96, 159, 220, 24), DropDownStyle = ComboBoxStyle.DropDownList, Font = fNorm };
            cbTeam.Items.Add(zh ? "盟军 / 联军 (Allies · Team 2)" : "Allies (Team 2)");
            cbTeam.Items.Add(zh ? "轴心 / 德军 (Axis · Team 1)" : "Axis (Team 1)");
            cbTeam.SelectedIndex = (lanHumanTeam == 1) ? 1 : 0;
            tabHost.Controls.Add(cbTeam);

            tabHost.Controls.Add(new Label { Text = zh ? "本机局域网IP:" : "Local LAN IP:", Bounds = new Rectangle(334, 162, 92, 22), Font = fNorm, ForeColor = ink });
            var cbIp = new ComboBox { Bounds = new Rectangle(428, 159, 196, 24), DropDownStyle = ComboBoxStyle.DropDownList, Font = fNorm };
            foreach (string item in EnumerateLocalIPv4Addresses()) cbIp.Items.Add(item);
            if (cbIp.Items.Count > 0) cbIp.SelectedIndex = 0;
            tabHost.Controls.Add(cbIp);
            var btnCopyIp = new Button {
                Text = zh ? "复制" : "Copy",
                Bounds = new Rectangle(630, 158, 90, 26),
                FlatStyle = FlatStyle.Flat, BackColor = Color.White, ForeColor = ink, Cursor = Cursors.Hand
            };
            btnCopyIp.FlatAppearance.BorderColor = Color.FromArgb(170, 178, 174);
            tabHost.Controls.Add(btnCopyIp);

            string curLayer = ResolvedQuickLayerPath();
            tabHost.Controls.Add(new Label {
                Text = (zh ? "当前待开房地图（在主界面「快速开局」中切换）：" : "Selected Map Layer (change in Quick Play tab): ") + FriendlyMapCodeLabel(curLayer) + "  (" + curLayer + ")",
                Bounds = new Rectangle(16, 202, 706, 22), Font = new Font("Microsoft YaHei UI", 8.8f, FontStyle.Bold), ForeColor = accent
            });
            tabHost.Controls.Add(new Label {
                Text = zh ? "说明：开启云中转开房后请保持「单机控制台」在后台运行（勿退出进程，按 F8 可随时呼出）；游戏进入战场后大厅将自动亮绿灯开放好友加入。" : "Keep Console open in background while cloud hosting (press F8 in-game). Room turns green once map loads.",
                Bounds = new Rectangle(16, 230, 706, 36), Font = new Font("Microsoft YaHei UI", 8.4f), ForeColor = muted
            });

            var btnHost = new Button {
                Text = zh ? "一键开房并当房主 (Host)" : "Host Match Now",
                Bounds = new Rectangle(16, 288, 226, 44),
                FlatStyle = FlatStyle.Flat, BackColor = Color.FromArgb(35, 118, 78), ForeColor = Color.White,
                Font = new Font("Microsoft YaHei UI", 9.6f, FontStyle.Bold), Cursor = Cursors.Hand
            };
            btnHost.FlatAppearance.BorderColor = btnHost.BackColor;
            tabHost.Controls.Add(btnHost);

            var btnPve = new Button {
                Text = zh ? "一键启动 PvE 挂机服务器" : "Start Auto PvE Server",
                Bounds = new Rectangle(254, 288, 214, 44),
                FlatStyle = FlatStyle.Flat, BackColor = accent, ForeColor = Color.White,
                Font = new Font("Microsoft YaHei UI", 9.6f, FontStyle.Bold), Cursor = Cursors.Hand
            };
            btnPve.FlatAppearance.BorderColor = accent;
            tabHost.Controls.Add(btnPve);

            var btnSaveLan = new Button {
                Text = zh ? "仅保存配置" : "Save Settings",
                Bounds = new Rectangle(480, 288, 114, 44),
                FlatStyle = FlatStyle.Flat, BackColor = Color.White, ForeColor = ink, Cursor = Cursors.Hand
            };
            btnSaveLan.FlatAppearance.BorderColor = Color.FromArgb(170, 178, 174);
            tabHost.Controls.Add(btnSaveLan);

            var btnGuide = new Button {
                Text = zh ? "联机教程" : "Guide",
                Bounds = new Rectangle(604, 288, 116, 44),
                FlatStyle = FlatStyle.Flat, BackColor = Color.White, ForeColor = ink, Cursor = Cursors.Hand
            };
            btnGuide.FlatAppearance.BorderColor = Color.FromArgb(170, 178, 174);
            tabHost.Controls.Add(btnGuide);

            // Bottom Footnote
            mkLabel(dlg, zh ? "提示：好友双击列表房间即可一键直连；切回单人离线只需点击主界面「保存并启动单机」即可自动停止托管。" : "Tip: Double-click any online room to join; click 'Save & Launch Solo' on main panel to stop hosting.",
                18, 546, 744, 20, muted, 8.3f, false);

            // Keep nickname/password synced between Tab 1 and Tab 2
            txtJoinNick.TextChanged += delegate { if (txtHostNick.Text != txtJoinNick.Text) txtHostNick.Text = txtJoinNick.Text; };
            txtHostNick.TextChanged += delegate { if (txtJoinNick.Text != txtHostNick.Text) txtJoinNick.Text = txtHostNick.Text; };
            txtJoinPass.TextChanged += delegate { if (txtHostPass.Text != txtJoinPass.Text) txtHostPass.Text = txtJoinPass.Text; };
            txtHostPass.TextChanged += delegate { if (txtJoinPass.Text != txtHostPass.Text) txtJoinPass.Text = txtHostPass.Text; };

            Action updateHostLiveBar = delegate {
                bool on = (activeCloudRelay != null && activeCloudRelay.IsRunning);
                hostLiveBar.Visible = on;
                if (on) {
                    string ackTxt = activeCloudRelay.IsTunnelAcked ? (zh ? "隧道已通" : "Tunnel OK") : (zh ? "握手中..." : "Connecting...");
                    lblHostLive.Text = string.Format(
                        zh ? "● 云中转托管中：{0}  [{1}]  ({2} · 已连接客户端:{3})" : "● Cloud Hosting: {0}  [{1}]  ({2} · Clients:{3})",
                        activeCloudRelay.RoomName, activeCloudRelay.ConnectAddr, ackTxt, activeCloudRelay.ActiveClientCount);
                }
            };
            updateHostLiveBar();

            Action<bool, bool> commitFields = delegate(bool forceEn, bool pveMode) {
                hubServerAddress = CloudHubClient.NormalizeHubAddress(txtHub.Text);
                txtHub.Text = hubServerAddress;
                lanEnabled = forceEn || lanEnabled;
                lanPort = (int)numPort.Value;
                lanMaxPlayers = (int)numMax.Value;
                lanForceSameTeam = chkSame.Checked;
                lanHumanReplacesBot = chkReplaceBot.Checked;
                lanHumanTeam = (cbTeam.SelectedIndex == 1) ? 1 : 2;
                pveServerMode = pveMode;
                lanPassword = txtHostPass.Text.Trim();
                lanJoinAddress = txtDirect.Text.Trim();
                lanPlayerName = txtHostNick.Text.Trim();
                lanRoomName = txtRoomName.Text.Trim();
                save();
            };

            bool refreshing = false;
            Action refreshServerList = delegate {
                if (refreshing) return;
                refreshing = true;
                string targetHub = CloudHubClient.NormalizeHubAddress(txtHub.Text);
                hubServerAddress = targetHub;
                lblHubStat.Text = zh ? "正在刷新服务器列表..." : "Refreshing server list...";
                lblHubStat.ForeColor = muted;
                ThreadPool.QueueUserWorkItem(delegate {
                    int pingMs, tPort;
                    string err;
                    List<HubRoomInfo> rooms = CloudHubClient.FetchRooms(targetHub, out pingMs, out tPort, out err);
                    try {
                        if (dlg.IsDisposed || !dlg.IsHandleCreated) { refreshing = false; return; }
                        dlg.BeginInvoke((MethodInvoker)delegate {
                            refreshing = false;
                            if (dlg.IsDisposed) return;
                            updateHostLiveBar();
                            if (!string.IsNullOrEmpty(err)) {
                                lblHubStat.Text = (zh ? "● 无法连接大厅：" : "● Hub offline: ") + (err.Length > 34 ? err.Substring(0, 34) + "..." : err);
                                lblHubStat.ForeColor = Color.FromArgb(182, 56, 56);
                                return;
                            }
                            string pingStr = pingMs >= 0 ? (pingMs.ToString(CultureInfo.InvariantCulture) + " ms") : "--";
                            lblHubStat.Text = string.Format(zh ? "● 大厅在线 · 在线房:{0} · UDP延迟 {1}" : "● Hub Online · Rooms:{0} · UDP {1}", rooms.Count, pingStr);
                            lblHubStat.ForeColor = Color.FromArgb(24, 118, 66);

                            string prevSelId = (lv.SelectedItems.Count > 0 && lv.SelectedItems[0].Tag is HubRoomInfo)
                                ? ((HubRoomInfo)lv.SelectedItems[0].Tag).RoomId : "";
                            lv.BeginUpdate();
                            lv.Items.Clear();
                            foreach (var rm in rooms) {
                                bool ready = rm.InMatch && rm.TunnelReady;
                                string stTxt = ready ? (zh ? "● 可加入" : "● Ready")
                                    : (rm.TunnelReady ? (zh ? "○ 载图中" : "○ Loading") : (zh ? "○ 准备中" : "○ Init"));
                                string mapDisp = !string.IsNullOrEmpty(rm.MapLabel) ? rm.MapLabel : FriendlyMapCodeLabel(rm.MapCode);
                                string modeDisp = (rm.Pve ? "PvE" : "PvP") + (string.IsNullOrEmpty(rm.Factions) || rm.Factions == "PvE" || rm.Factions == "PvP" ? "" : (" · " + rm.Factions));
                                var lvi = new ListViewItem(stTxt);
                                lvi.SubItems.Add(rm.Name);
                                lvi.SubItems.Add(mapDisp);
                                lvi.SubItems.Add(modeDisp);
                                lvi.SubItems.Add(rm.Humans.ToString(CultureInfo.InvariantCulture) + "/" + rm.MaxHumans.ToString(CultureInfo.InvariantCulture));
                                lvi.SubItems.Add(rm.Bots.ToString(CultureInfo.InvariantCulture));
                                lvi.SubItems.Add(rm.HasPassword ? (zh ? "加密" : "Lock") : (zh ? "公开" : "Open"));
                                lvi.SubItems.Add(pingStr);
                                lvi.Tag = rm;
                                lvi.ForeColor = ready ? Color.FromArgb(18, 96, 52) : muted;
                                lv.Items.Add(lvi);
                                if (!string.IsNullOrEmpty(prevSelId) && rm.RoomId == prevSelId) lvi.Selected = true;
                            }
                            lv.EndUpdate();
                            lblEmptyHint.Visible = (rooms.Count == 0);
                        });
                    } catch (Exception) {
                        refreshing = false;
                    }
                });
            };

            Action<string, bool> launchJoinAddress = delegate(string rawAddr, bool requirePwPrompt) {
                string addr = (rawAddr ?? "").Trim();
                if (string.IsNullOrEmpty(addr)) {
                    MessageBox.Show(dlg, zh ? "请先在列表中选择一个服务器，或在下方输入主机 IP:端口。" : "Select a server from the list or enter IP:Port.", dlg.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return;
                }
                if (requirePwPrompt && string.IsNullOrEmpty(txtJoinPass.Text.Trim())) {
                    MessageBox.Show(dlg, zh ? "该房间设有密码，请先在下方「房间密码」栏填写密码后再加入！" : "This room requires a password. Please fill in the Password box first.", dlg.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    txtJoinPass.Focus();
                    return;
                }
                if (addr.IndexOf(':') < 0) addr += ":" + ((int)numPort.Value).ToString(CultureInfo.InvariantCulture);
                txtDirect.Text = addr;
                string gameRoot, launcher;
                string err = ValidateLaunchEnvironment(out gameRoot, out launcher);
                if (err.Length > 0) {
                    MessageBox.Show(dlg, T(err == "noGameRoot" ? "msgNoGameRoot" : "msgNoLauncher"), dlg.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return;
                }
                commitFields(true, false);
                TrySyncSkipIntroGameIni();
                WriteQuickLaunchFile(false);
                string args = "--lan-join " + QuoteCliArg(addr);
                if (!string.IsNullOrEmpty(lanPlayerName)) args += " --name " + QuoteCliArg(lanPlayerName);
                EnsureHllUserSettingsGuard();
                Process.Start(new ProcessStartInfo(launcher, args) { WorkingDirectory = gameRoot, UseShellExecute = true });
                dlg.Close();
            };

            Action joinSelectedRoom = delegate {
                if (lv.SelectedItems.Count == 0 || !(lv.SelectedItems[0].Tag is HubRoomInfo)) {
                    MessageBox.Show(dlg, zh ? "请先点击选择一个在线房间！" : "Please select an online room first!", dlg.Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
                    return;
                }
                var rm = (HubRoomInfo)lv.SelectedItems[0].Tag;
                if (!rm.InMatch) {
                    var ask = MessageBox.Show(dlg,
                        zh ? "房主目前还在主菜单/载入地图中，过早加入可能超时。\n仍要现在尝试加入吗？" : "Host is still loading into the map. Try joining anyway?",
                        dlg.Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question);
                    if (ask != DialogResult.Yes) return;
                }
                launchJoinAddress(rm.ConnectAddr, rm.HasPassword);
            };

            Action<bool> startHostingAction = delegate(bool pveAutoMode) {
                string gameRoot, launcher;
                string err = ValidateLaunchEnvironment(out gameRoot, out launcher);
                if (err.Length > 0) {
                    MessageBox.Show(dlg, T(err == "noGameRoot" ? "msgNoGameRoot" : "msgNoLauncher"), dlg.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return;
                }
                if (pveAutoMode) chkSame.Checked = true;
                commitFields(true, pveAutoMode);
                if (lanUseCloudRelay) {
                    string hubErr;
                    if (!StartCloudHostRelay(out hubErr)) {
                        var cont = MessageBox.Show(dlg,
                            (zh ? "连接云中转大厅 (" + hubServerAddress + ") 失败：\n" + hubErr + "\n\n是否改用纯局域网方式继续建房？"
                                : "Failed to connect to Cloud Hub (" + hubServerAddress + "):\n" + hubErr + "\n\nContinue with LAN-only hosting?"),
                            dlg.Text, MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
                        if (cont != DialogResult.Yes) return;
                    }
                } else {
                    StopCloudHostRelay();
                }
                TrySyncSkipIntroGameIni();
                if (pveAutoMode) {
                    File.WriteAllText(Path.Combine(folder, "pve_map.txt"), ResolvedQuickLayerPath() + "\r\n", utf);
                } else {
                    WriteQuickLaunchFile(true);
                }
                string args = (pveAutoMode ? "--pve-server --port " : "--lan-host --port ") + lanPort;
                if (!string.IsNullOrEmpty(lanPlayerName)) args += " --name " + QuoteCliArg(lanPlayerName);
                EnsureHllUserSettingsGuard();
                Process.Start(new ProcessStartInfo(launcher, args) { WorkingDirectory = gameRoot, UseShellExecute = true });
                dlg.Close();
            };

            btnRefreshTop.Click += delegate { refreshServerList(); };
            btnJoinSelected.Click += delegate { joinSelectedRoom(); };
            lv.DoubleClick += delegate { joinSelectedRoom(); };
            btnDirectJoin.Click += delegate { launchJoinAddress(txtDirect.Text, false); };
            btnHost.Click += delegate { startHostingAction(false); };
            btnPve.Click += delegate { startHostingAction(true); };
            btnCopyRelay.Click += delegate {
                if (activeCloudRelay != null && !string.IsNullOrEmpty(activeCloudRelay.ConnectAddr)) {
                    try { Clipboard.SetText(activeCloudRelay.ConnectAddr); } catch (Exception) { }
                    btnCopyRelay.Text = zh ? "已复制！" : "Copied!";
                }
            };
            btnStopRelay.Click += delegate {
                StopCloudHostRelay();
                updateHostLiveBar();
                refreshServerList();
            };
            btnCopyIp.Click += delegate {
                string ip = ExtractRawIp(cbIp.SelectedItem != null ? cbIp.SelectedItem.ToString() : "127.0.0.1");
                string text = ip + ":" + ((int)numPort.Value).ToString(CultureInfo.InvariantCulture);
                try { Clipboard.SetText(text); } catch (Exception) { }
                btnCopyIp.Text = zh ? "已复制" : "Copied";
            };
            btnSaveLan.Click += delegate {
                commitFields(false, pveServerMode);
                MessageBox.Show(dlg, zh ? "联机与大厅配置已保存到 solo.ini！" : "Online & Lobby settings saved to solo.ini!", dlg.Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
            };
            btnGuide.Click += delegate {
                string guidePath = Path.Combine(ResolveGameRoot(), "局域网联机与PvE自建服教程.md");
                if (File.Exists(guidePath)) {
                    Process.Start(new ProcessStartInfo(guidePath) { UseShellExecute = true });
                } else {
                    MessageBox.Show(dlg, zh ? "未找到教程文件：" + guidePath : "Guide not found: " + guidePath, dlg.Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
                }
            };

            var autoRefTimer = new System.Windows.Forms.Timer { Interval = 6000 };
            autoRefTimer.Tick += delegate { if (!dlg.IsDisposed) refreshServerList(); };
            dlg.Shown += delegate {
                refreshServerList();
                autoRefTimer.Start();
            };
            dlg.FormClosed += delegate {
                autoRefTimer.Stop();
                autoRefTimer.Dispose();
            };

            dlg.ShowDialog(this);
        }
    }

    FieldPanel(string path) : this(path, false) { }

    FieldPanel(string path, bool startOverlay) {
        folder = path;
        Text = T("winTitle");
        KeyPreview = true;
        TopMost = startOverlay || FindGameWindow() != IntPtr.Zero;
        BackColor = paper;
        Font = new Font("Microsoft YaHei UI", 9.5f);
        StartPosition = FormStartPosition.CenterScreen;
        AutoScaleMode = AutoScaleMode.None;
        FormBorderStyle = FormBorderStyle.FixedSingle;
        MaximizeBox = false;
        ClientSize = new Size(940, 680);

        KeyDown += delegate(object sender, KeyEventArgs e) {
            if (e.KeyCode == Keys.Escape && FindGameWindow() != IntPtr.Zero) {
                e.Handled = true;
                HideToGame();
            }
        };

        // Top Header Banner
        Panel banner = new Panel { Bounds = new Rectangle(0, 0, 940, 74), BackColor = ink };
        Controls.Add(banner);
        bannerTitle = mkLabel(banner, T("bannerTitle"), 22, 8, 286, 34, Color.White, 15.5f, true);
        hotkeyHint = mkLabel(banner, T("hotkeyHint"), 24, 44, 296, 22, Color.FromArgb(155, 205, 190), 8.6f, false);
        state = mkLabel(banner, T("stStandby"), 324, 10, 276, 54, Color.FromArgb(190, 218, 208), 8.8f, false);
        state.TextAlign = ContentAlignment.MiddleRight;

        langBox = mkCombo(banner, 610, 22, 134);
        langBox.Items.AddRange(langNames);
        langBox.SelectedIndex = 0;
        langBox.SelectedIndexChanged += delegate {
            if (langBox.SelectedIndex < 0 || langBox.SelectedIndex >= langCodes.Length) return;
            langIdx = langBox.SelectedIndex;
            applyLanguage();
            if (!suppressLangSave) {
                try { save(); } catch (Exception) { }
            }
        };

        backToGame = new Button {
            Text = T("backToGame"), Bounds = new Rectangle(754, 18, 134, 38), FlatStyle = FlatStyle.Flat,
            BackColor = accent, ForeColor = Color.White, Cursor = Cursors.Hand, Visible = false,
            Font = new Font("Microsoft YaHei UI", 9.3f, FontStyle.Bold), UseMnemonic = false
        };
        backToGame.FlatAppearance.BorderColor = accent;
        backToGame.Click += delegate { HideToGame(); };
        banner.Controls.Add(backToGame);

        checkUpdBtn = new Button {
            Text = "检查更新 v" + CloudHubClient.AppVersion,
            Bounds = new Rectangle(754, 18, 134, 38),
            FlatStyle = FlatStyle.Flat,
            BackColor = Color.FromArgb(40, 62, 66),
            ForeColor = Color.FromArgb(224, 240, 234),
            Cursor = Cursors.Hand,
            Visible = true,
            Font = new Font("Microsoft YaHei UI", 8.8f, FontStyle.Bold),
            UseMnemonic = false
        };
        checkUpdBtn.FlatAppearance.BorderColor = Color.FromArgb(88, 128, 122);
        checkUpdBtn.Click += delegate { CheckForUpdatesAsync(true); };
        banner.Controls.Add(checkUpdBtn);

        helpBadge(banner, 898, 23, "tipHeader", true);

        // 8 Clean Tabs (compact padding so all 8 languages fit cleanly on 1 single row in 904px)
        tabs.Bounds = new Rectangle(18, 86, 904, 522);
        tabs.SizeMode = TabSizeMode.Normal;
        tabs.Padding = new Point(5, 6);
        tabs.Font = new Font("Microsoft YaHei UI", 8.5f);
        Controls.Add(tabs);

        buildQuickTab();
        buildMatchTab();
        buildArmorTab();
        buildPlayerTab();
        buildUniformTab();
        buildPerfTab();
        buildSpawnTab();
        buildScoreTab();

        // Bottom Bar
        feedback = mkLabel(this, T("fbDefault"), 20, 613, 428, 59, muted, 8.8f, false);
        lanBtn = locButton(this, "btnLan", 456, 620, 146, 40, false, OpenLanServerDialog);
        saveBtn = locButton(this, "btnSave", 610, 620, 134, 40, false, save);
        launchBtn = locButton(this, "btnLaunch", 752, 620, 170, 40, true, delegate {
            update();
            Control qEnCtrl;
            bool quickEn = controls.TryGetValue("QuickLaunchEnabled", out qEnCtrl) && ((CheckBox)qEnCtrl).Checked;
            if (IsGameRunning()) {
                save();
                TrySyncSkipIntroGameIni();
                WriteQuickLaunchFile(quickEn && session.Length == 0);
                TopMost = true;
                lastFeedbackMode = (quickEn && session.Length == 0) ? "quickTravel" : "running";
                feedback.Text = T(lastFeedbackMode == "quickTravel" ? "fbQuickTravel" : "fbRunning");
                return;
            }
            string gameRoot, launcher;
            string err = ValidateLaunchEnvironment(out gameRoot, out launcher);
            if (err.Length > 0) {
                lastFeedbackMode = err;
                feedback.Text = T(err == "noGameRoot" ? "fbNoGameRoot" : "fbNoLauncher");
                MessageBox.Show(this, T(err == "noGameRoot" ? "msgNoGameRoot" : "msgNoLauncher"), T("bannerTitle"), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            StopCloudHostRelay();
            lanEnabled = false;
            pveServerMode = false;
            save();
            TrySyncSkipIntroGameIni();
            WriteQuickLaunchFile(quickEn && session.Length == 0);
            TopMost = true;
            EnsureHllUserSettingsGuard();
        Process.Start(new ProcessStartInfo(launcher) { WorkingDirectory = gameRoot, UseShellExecute = true });
            lastFeedbackMode = "launching";
            feedback.Text = T("fbLaunching");
        });

        EnsureHllUserSettingsGuard();
        loadSettings();
        Shown += delegate {
            if (startOverlay) ShowOverlay();
            else CheckForUpdatesAsync(false);
        };
        update();
        timer.Interval = 550;
        timer.Tick += delegate { update(); };
        timer.Start();
    }

    // Crash & Force-Exit Resilient User Settings Guard (matches settings_guard.h in C++):
    // Snapshots valid GameUserSettings.ini / Input.ini / ProgressionData.sav to _HLLOfflineBackup\
    // and atomically restores them if a crash or force-kill left them empty, truncated, or EULA-reset!
    internal static bool IsValidGameUserSettingsText(byte[] raw) {
        if (raw == null || raw.Length < 400 || raw.Length > 2 * 1024 * 1024) return false;
        string txt = DecodeIniNoNul(raw);
        if (string.IsNullOrEmpty(txt)) return false;
        if (txt.IndexOf("[/Script/HLL.ShooterGameUserSettings]", StringComparison.OrdinalIgnoreCase) < 0) return false;
        int eula = ReadIniIntInSection(txt, "/Script/HLL.ShooterGameUserSettings", "LastSeenEULAVersion");
        int hllv = ReadIniIntInSection(txt, "/Script/HLL.ShooterGameUserSettings", "HLLSettingsVersion");
        return eula >= 1 && hllv >= 1;
    }

    internal static bool IsValidInputIniBytes(byte[] raw) {
        if (raw == null || raw.Length < 128 || raw.Length > 4 * 1024 * 1024) return false;
        string txt = DecodeIniNoNul(raw);
        if (string.IsNullOrEmpty(txt)) return false;
        return txt.IndexOf("[/Script/Engine.InputSettings]", StringComparison.OrdinalIgnoreCase) >= 0
            || txt.IndexOf("ActionMappings=", StringComparison.OrdinalIgnoreCase) >= 0
            || txt.IndexOf("AxisMappings=", StringComparison.OrdinalIgnoreCase) >= 0;
    }

    internal static bool IsValidSaveGameBytes(byte[] raw) {
        return raw != null && raw.Length >= 64 && raw.Length <= 4 * 1024 * 1024
            && raw[0] == (byte)'G' && raw[1] == (byte)'V' && raw[2] == (byte)'A' && raw[3] == (byte)'S';
    }

    static string DecodeIniNoNul(byte[] raw) {
        if (raw.Length >= 2 && raw[0] == 0xFF && raw[1] == 0xFE) {
            string s = Encoding.Unicode.GetString(raw, 2, raw.Length - 2);
            return s.IndexOf('\0') >= 0 ? null : s;
        }
        int off = (raw.Length >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) ? 3 : 0;
        for (int i = off; i < raw.Length; i++) if (raw[i] == 0) return null;
        return Encoding.UTF8.GetString(raw, off, raw.Length - off);
    }

    static int ReadIniIntInSection(string txt, string section, string key) {
        bool inSec = false;
        using (var sr = new StringReader(txt)) {
            string line;
            while ((line = sr.ReadLine()) != null) {
                string s = line.Trim();
                if (s.Length == 0 || s[0] == ';' || s[0] == '#') continue;
                if (s[0] == '[' && s[s.Length - 1] == ']') {
                    inSec = string.Equals(s.Substring(1, s.Length - 2).Trim(), section, StringComparison.OrdinalIgnoreCase);
                    continue;
                }
                if (!inSec) continue;
                int eq = s.IndexOf('=');
                if (eq <= 0) continue;
                string k = s.Substring(0, eq).Trim();
                if (!string.Equals(k, key, StringComparison.OrdinalIgnoreCase)) continue;
                int val;
                if (int.TryParse(s.Substring(eq + 1).Trim(), NumberStyles.Integer, CultureInfo.InvariantCulture, out val)) return val;
            }
        }
        return -1;
    }

    static bool BytesEqual(byte[] a, byte[] b) {
        if (a == null || b == null || a.Length != b.Length) return false;
        for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false;
        return true;
    }

    static void WriteAtomicBytes(string dstPath, byte[] bytes) {
        string dir = Path.GetDirectoryName(dstPath);
        if (!string.IsNullOrEmpty(dir) && !Directory.Exists(dir)) Directory.CreateDirectory(dir);
        string tmp = dstPath + ".hlltmp";
        using (var fs = new FileStream(tmp, FileMode.Create, FileAccess.Write, FileShare.None)) {
            fs.Write(bytes, 0, bytes.Length);
            fs.Flush(true);
        }
        if (File.Exists(dstPath)) {
            try {
                FileAttributes at = File.GetAttributes(dstPath);
                if ((at & FileAttributes.ReadOnly) != 0) File.SetAttributes(dstPath, at & ~FileAttributes.ReadOnly);
            } catch (Exception) { }
            try { File.Replace(tmp, dstPath, null); }
            catch (Exception) { File.Copy(tmp, dstPath, true); try { File.Delete(tmp); } catch (Exception) { } }
        } else {
            File.Move(tmp, dstPath);
        }
    }

    static void GuardOneSettingsFile(string livePath, string bakPath, Predicate<byte[]> isValid) {
        try {
            byte[] live = File.Exists(livePath) ? File.ReadAllBytes(livePath) : null;
            if (live != null && isValid(live)) {
                byte[] bak = File.Exists(bakPath) ? File.ReadAllBytes(bakPath) : null;
                if (bak == null || !BytesEqual(live, bak)) WriteAtomicBytes(bakPath, live);
                return;
            }
            byte[] bakRestore = File.Exists(bakPath) ? File.ReadAllBytes(bakPath) : null;
            if (bakRestore != null && isValid(bakRestore)) {
                WriteAtomicBytes(livePath, bakRestore);
            }
        } catch (Exception) { }
    }

    internal static void EnsureHllUserSettingsGuard(string savedDirOverride = null) {
        try {
            string savedDir = !string.IsNullOrEmpty(savedDirOverride)
                ? savedDirOverride
                : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"HLL\Saved");
            string cfgDir = Path.Combine(savedDir, @"Config\WindowsNoEditor");
            string bakDir = Path.Combine(cfgDir, "_HLLOfflineBackup");
            string savDir = Path.Combine(savedDir, "SaveGames");
            GuardOneSettingsFile(Path.Combine(cfgDir, "GameUserSettings.ini"), Path.Combine(bakDir, "GameUserSettings.ini.bak"), IsValidGameUserSettingsText);
            GuardOneSettingsFile(Path.Combine(cfgDir, "Input.ini"), Path.Combine(bakDir, "Input.ini.bak"), IsValidInputIniBytes);
            GuardOneSettingsFile(Path.Combine(savDir, "ProgressionData.sav"), Path.Combine(bakDir, "ProgressionData.sav.bak"), IsValidSaveGameBytes);
        } catch (Exception) { }
    }

    [STAThread]
    static void Main(string[] args) {
        bool createdNew = false;
        using (var mutex = new Mutex(true, @"Local\HLL_SoloFieldPanel_Mutex", out createdNew)) {
            if (!createdNew) {
                if (WM_PANEL_SHOW != 0) PostMessage((IntPtr)0xFFFF, WM_PANEL_SHOW, IntPtr.Zero, IntPtr.Zero);
                return;
            }
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            bool overlay = Array.Exists(args, a => a == "--overlay");
            try {
                var p = new FieldPanel(Path.Combine(root, @"HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix"), overlay);
                Application.Run(p);
            } catch (Exception ex) {
                MessageBox.Show(ex.Message, "Solo Console");
            }
        }
    }
}
