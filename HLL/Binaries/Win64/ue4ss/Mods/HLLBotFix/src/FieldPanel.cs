// Offline single-player pre-game launcher & in-game F8 overlay control panel.
// Build with Windows .NET Framework 4.x csc /codepage:65001 /target:winexe.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows.Forms;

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
    static readonly string[] langCodes = new[] { "zh-CN", "zh-TW", "en", "ja", "ko", "de", "fr", "ru" };
    static readonly string[] langNames = new[] { "简体中文", "繁體中文", "English", "日本語", "한국어", "Deutsch", "Français", "Русский" };
    static readonly string[] roleKeys = "Rifleman Assault AutomaticRifleman Medic Support HeavyMachineGunner AntiTank Engineer Officer TankCommander Crewman ArtilleryObserver ArtillerySupport ArtilleryEngineer Spotter Sniper ArmyCommander".Split(' ');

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
            "单机离线控制台说明：\n• 局外修改后点击「保存并启动单机」即可进入游戏。\n• 局内随时按 F8 或 Insert 呼出/隐藏本面板，设置实时同步到对局（约 1 秒生效）。\n• 悬停任意 ? 图标可查看该选项的详细说明。\n• 切换右上角语言下拉框可立即切换面板与游戏内招募界面语言。",
            "單機離線控制台說明：\n• 局外修改後點擊「儲存並啟動單機」即可進入遊戲。\n• 局內隨時按 F8 或 Insert 呼出/隱藏本面板，設定即時同步至對局（約 1 秒生效）。\n• 游標停留在任意 ? 圖示可查看詳細說明。\n• 切換右上角語言下拉選單可立即更新面板與遊戲內招募介面語言。",
            "Offline Solo Console Help:\n• Adjust settings before launch and click 'Save & Launch Solo'.\n• Press F8 or Insert anytime in-game to toggle this overlay; changes sync live (~1s).\n• Hover any '?' badge for detailed help on each option.\n• Changing the language dropdown updates both this panel and the in-game Enlist browser immediately.",
            "オフラインソロコンソール案内：\n• 起動前に設定を変更し「保存して起動」を押してください。\n• ゲーム中はいつでも F8 / Insert で開閉でき、設定は即座に反映されます（約1秒）。\n• 各 ? アイコンにカーソルを合わせると詳細説明が表示されます。\n• 右上の言語切替で本パネルとゲーム内サーバー一覧の言語が即時に変わります。",
            "오프라인 솔로 콘솔 안내:\n• 실행 전 설정을 조정하고 '저장 후 실행'을 클릭하세요.\n• 게임 중 언제든 F8 / Insert로 오버레이를 열고 닫을 수 있으며 설정이 실시간 반영됩니다.\n• 각 ? 아이콘에 마우스를 올리면 상세 설명이 표시됩니다.\n• 언어 드롭다운 변경 시 콘솔과 인게임 참전 브라우저 언어가 즉시 전환됩니다.",
            "Offline-Solo-Konsole Hilfe:\n• Einstellungen vor dem Start anpassen und 'Speichern & Starten' klicken.\n• Im Spiel jederzeit F8 / Einfg drücken; Änderungen wirken live (~1 Sek.).\n• Über ein '?'-Symbol fahren für detaillierte Erklärungen.\n• Sprachwechsel aktualisiert Konsole und Einberufungs-Menü sofort.",
            "Aide Console Solo Hors-Ligne :\n• Modifiez vos réglages puis cliquez sur « Enregistrer et lancer ».\n• Appuyez sur F8 / Inser en jeu pour afficher l'overlay ; synchronisation en direct (~1 s).\n• Survolez un badge « ? » pour afficher l'aide détaillée.\n• Changer de langue met immédiatement à jour la console et le navigateur S'engager.",
            "Справка Соло-консоли:\n• Настройте параметры до запуска и нажмите «Сохранить и запустить».\n• Нажмите F8 или Insert в игре, чтобы открыть/скрыть панель; настройки применяются сразу (~1 с).\n• Наведите на любой значок «?» для подробного описания.\n• Смена языка мгновенно обновляет панель и внутриигровое меню «Вербовка».");

        // Tabs
        A("tabMatch", "对局与步兵", "對局與步兵", "Match & Infantry", "対局・歩兵", "매치 · 보병", "Match & Infanterie", "Match & Infanterie", "Матч и пехота");
        A("tabArmor", "装甲与指挥官", "裝甲與指揮官", "Armor & Commander", "装甲・指揮官", "기갑 · 지휘관", "Panzer & Kommando", "Blindés & Command.", "Броня и команд.");
        A("tabPlayer", "玩家与地图", "玩家與地圖", "Player & Map Intel", "プレイヤー・地図", "플레이어 · 지도", "Spieler & Karte", "Joueur & Carte", "Игрок и карта");
        A("tabUniform", "AI 着装", "AI 著裝", "AI Uniforms", "AI服装", "AI 복장", "KI-Uniformen", "Uniformes IA", "Форма ИИ");
        A("tabPerf", "性能优化", "效能最佳化", "Performance", "性能最適化", "성능 최적화", "Leistung", "Performances", "Оптимизация");
        A("tabSpawn", "刷车与兵种", "刷車與兵種", "Spawner & Roles", "車両・兵科", "차량 · 병과", "Fahrzeuge & Rollen", "Véhicules & Rôles", "Техника и роли");
        A("tabScore", "实时计分板", "即時記分板", "Live Scoreboard", "スコアボード", "실시간 점수판", "Punktestand", "Tableau des scores", "Таблица счёта");

        // Card Headers
        A("hdrInfantry", "步兵与 AI 难度", "步兵與 AI 難度", "Infantry & AI", "歩兵・AI難易度", "보병 및 AI 난이도", "Infanterie & KI", "Infanterie & IA", "Пехота и ИИ");
        A("hdrTimers", "对局时长与占领速度", "對局時長與佔領速度", "Match Timers & Capture", "試合時間・占領速度", "경기 시간 및 점령", "Spielzeit & Eroberung", "Durée & Capture", "Время и захват");
        A("hdrArmor", "坦克与装甲平衡", "坦克與裝甲平衡", "Tanks & Armor Balance", "戦車・装甲バランス", "전차 및 기갑 밸런스", "Panzer & Balance", "Chars & Équilibre", "Танки и баланс");
        A("hdrAiCmd", "AI 指挥官导演", "AI 指揮官導演", "AI Commander Director", "AI指揮官ディレクター", "AI 지휘관 디렉터", "KI-Kommandant", "Commandant IA", "ИИ-командир");
        A("hdrPlayer", "玩家与装备规则", "玩家與裝備規則", "Player & Loadout", "プレイヤー・装備", "플레이어 및 장비", "Spieler & Ausrüstung", "Joueur & Équipement", "Игрок и снаряжение");
        A("hdrMap", "战术地图情报", "戰術地圖情報", "Tactical Map Intel", "戦術マップ情報", "전술 지도 정보", "Taktikkarte-Aufklärung", "Renseignement Carte", "Разведка на карте");
        A("hdrSpawnVeh", "自由刷坦克 / 载具", "自由刷坦克 / 載具", "Vehicle & Tank Spawner", "戦車・車両スポーン", "전차 / 차량 소환", "Panzer- & Fahrzeug-Spawner", "Apparition de véhicules", "Спавн танков и техники");
        A("hdrRoles", "自由切兵种 & 永久 OP", "自由切兵種 & 永久 OP", "Role Switch & Permanent OP", "兵科切替・永久OP", "병과 전환 · 영구 OP", "Rollenwechsel & Dauer-OP", "Changement rôle & OP", "Смена роли и вечный OP");

        // Tab 0 — Match & Infantry Labels
        A("lblFriendly", "友军 Bot 数量", "友軍 Bot 數量", "Friendly Bots", "味方Bot数", "아군 봇 수", "Verbündete Bots", "Bots alliés", "Союзные боты");
        A("lblEnemy", "敌军 Bot 数量", "敵軍 Bot 數量", "Enemy Bots", "敵Bot数", "적군 봇 수", "Feindliche Bots", "Bots ennemis", "Вражеские боты");
        A("botTotalFmt",
            "总计: {0} / 255（原版 50v50，>120 人需高配 CPU）",
            "總計: {0} / 255（原版 50v50，>120 人需高配 CPU）",
            "Total: {0} / 255 (Vanilla 50v50; >120 needs strong CPU)",
            "合計: {0} / 255（標準 50v50、120人超は高CPU負荷）",
            "합계: {0} / 255 (원판 50v50, 120명 초과 시 고사양 CPU 필요)",
            "Gesamt: {0} / 255 (Standard 50v50; >120 hohe CPU-Last)",
            "Total : {0} / 255 (Vanilla 50v50 ; >120 CPU élevé requis)",
            "Всего: {0} / 255 (Стандарт 50v50; >120 — высокая нагрузка CPU)");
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
        A("lblHitSound", "原生中弹音效", "原生中彈音效", "Native Hit Sound", "被弾サウンド再生", "피격 사운드", "Treffer-Soundeffekt", "Son d'impact natif", "Звук попадания");
        A("lblSpeed", "玩家移速 (%)", "玩家移速 (%)", "Player Speed (%)", "プレイヤー移動速度 (%)", "플레이어 이동 속도 (%)", "Spielertempo (%)", "Vitesse du joueur (%)", "Скорость игрока (%)");
        A("lblAmmo", "玩家弹药规则", "玩家彈藥規則", "Player Ammo Rule", "プレイヤー弾薬ルール", "플레이어 탄약 규칙", "Spieler-Munition", "Munitions joueur", "Боезапас игрока");
        A("lblFreeRoles", "全兵种自由切换与上车", "全兵種自由切換與上車", "Unlock All Roles & Vehicles", "全兵科・全車両を解放", "모든 병과·차량 자유 이용", "Alle Rollen & Fahrzeuge", "Débloquer rôles & chars", "Все роли и техника");
        A("lblCommander", "指挥官配发 OP 怀表", "指揮官配發 OP 懷錶", "Commander OP Pocket Watch", "指揮官にOP懐中時計を支給", "지휘관 OP 회중시계 지급", "Kommandant OP-Taschenuhr", "Montre OP Commandant", "Карманные часы OP командира");
        A("lblKeepOP", "玩家永久 OP (不消失)", "玩家永久 OP (不消失)", "Permanent Player OP", "プレイヤーOPを永久化", "플레이어 OP 영구 유지", "Dauerhafter Spieler-OP", "OP joueur permanent", "Вечный OP игрока");
        A("lblMapInf", "地图显示敌方步兵红点", "地圖顯示敵方步兵紅點", "Show Enemy Infantry Red Dots", "敵歩兵の赤点をマップ表示", "지도에 적 보병 빨간 점 표시", "Feind-Infanterie (rote Punkte)", "Afficher infanterie ennemie", "Враж. пехота на карте (точки)");
        A("lblMapVeh", "地图显示敌方坦克与载具", "地圖顯示敵方坦克與載具", "Show Enemy Tanks & Vehicles", "敵戦車・車両をマップ表示", "지도에 적 전차·차량 표시", "Feind-Panzer auf Karte", "Afficher chars ennemis", "Враж. танки на карте");
        A("lblMapSpawns", "地图显示敌方驻军点与 OP", "地圖顯示敵方駐軍點與 OP", "Show Enemy Garrisons & OPs", "敵ギャリソン・OPをマップ表示", "지도에 적 거점·OP 표시", "Feind-Garnisonen & OPs", "Afficher garnisons/OPs", "Враж. гарнизоны и OP");
        A("btnMapAllOn", "全开敌军", "全開敵軍", "Show All Enemy", "敵表示 全オン", "적군 전체 표시", "Alle Feinde an", "Afficher ennemis", "Показать врагов");
        A("btnMapAllOff", "全关敌军", "全關敵軍", "Hide All Enemy", "敵表示 全オフ", "적군 전체 숨김", "Alle Feinde aus", "Masquer ennemis", "Скрыть врагов");
        A("mapHint",
            "实时情报说明：\n• 可分别开关敌方步兵红点、敌方坦克/载具、敌方驻军点/OP 在战术地图 (M) 与部署界面上的原生红标。\n• 点击上方「全开敌军 / 全关敌军」可一键同步三项并立即保存生效，我方图标始终保持不变。\n• 局内随时按 F8 / Insert 切换，约 1 秒生效，方便侦察演练或硬核盲打。",
            "即時情報說明：\n• 可分別開關敵方步兵紅點、敵方坦克/載具、敵方駐軍點/OP 在戰術地圖 (M) 與部署介面上的原生紅標。\n• 點擊上方「全開敵軍 / 全關敵軍」可一鍵同步三項並立即儲存生效，我方圖示始終保持不變。\n• 局內隨時按 F8 / Insert 切換，約 1 秒生效，方便偵察演練或硬核盲打。",
            "Live Intel Notes:\n• Independently toggle native red icons for enemy infantry, enemy tanks/vehicles, and enemy Garrisons/OPs on Tactical (M) & Deployment maps.\n• Click 'Show All Enemy' / 'Hide All Enemy' above to switch all three at once and save immediately; friendly icons stay intact.\n• Changes sync live (~1s) anytime via F8 / Insert.",
            "リアルタイム情報案内：\n• 敵歩兵赤点・敵戦車/車両・敵ギャリソン/OPの赤アイコンを戦術マップ(M)と展開画面で個別に切替できます。\n• 上の「敵表示 全オン / 全オフ」で3項目を一括切替し即時保存（味方アイコンは維持）。\n• 試合中も F8 / Insert で約1秒反映されます。",
            "실시간 정보 안내:\n• 전술 지도(M)와 배치 지도에서 적 보병 빨간 점·적 전차/차량·적 거점/OP 표시를 개별 전환할 수 있습니다.\n• 위 '적군 전체 표시 / 숨김' 버튼으로 3개 항목을 한 번에 전환·즉시 저장합니다(아군 아이콘 유지).\n• 게임 중 F8 / Insert로 약 1초 내 반영됩니다.",
            "Live-Aufklärung:\n• Schaltet rote Symbole für Feind-Infanterie, Panzer/Fahrzeuge und Garnisonen/OPs auf Taktikkarte (M) & Einsatzkarte einzeln um.\n• 'Alle Feinde an / aus' schaltet alle drei sofort um und speichert direkt; verbündete Symbole bleiben sichtbar.\n• Jederzeit live (~1 Sek.) per F8 / Einfg.",
            "Renseignement en direct :\n• Activez séparément les icônes rouges d'infanterie, chars/véhicules et garnisons/OPs ennemis sur la carte tactique (M) et de déploiement.\n• « Afficher / Masquer ennemis » synchronise les 3 options et sauvegarde aussitôt ; les icônes alliées restent visibles.\n• Effet en direct (~1 s) via F8 / Inser.",
            "Разведка в реальном времени:\n• Отдельно включает красные значки вражеской пехоты, техники и гарнизонов/OP на карте (M) и экране высадки.\n• Кнопки «Показать / Скрыть врагов» сразу переключают и сохраняют все 3 слоя (союзники остаются).\n• Обновляется в бою за ~1 с по F8 / Insert.");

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

        // Tooltips (?) for every single option
        A("tipFriendly",
            "己方步兵 AI 数量（0–255，友军+敌军总计上限 255）。默认 25v25 兼顾流畅与稳定；原版满编为 49+50（50v50）；总计超过 120 人需要高配 CPU。AI 坦克乘员独立编制，不计入此人数。",
            "己方步兵 AI 數量（0–255，友軍+敵軍總計上限 255）。預設 25v25 兼顧流暢與穩定；原版滿編為 49+50（50v50）；總計超過 120 人需要高配 CPU。AI 坦克乘員獨立編制，不計入此人數。",
            "Friendly infantry AI bots (0–255; Friendly + Enemy max 255 combined). Default 25v25 for stability; vanilla full match is 49+50 (50v50); >120 total bots requires a strong CPU. AI tank crews are counted separately.",
            "味方歩兵AIの人数（0〜255、味方+敵の合計上限255）。安定性のため既定は25v25、バニラ満員は49+50（50v50）。合計120人超は高性能CPUが必要です。AI戦車乗員は別枠です。",
            "아군 보병 AI 수 (0~255, 아군+적군 합계 최대 255). 안정성을 위해 기본값은 25v25이며 원판 풀방은 49+50 (50v50)입니다. 총 120명 초과 시 고사양 CPU가 필요합니다. AI 전차 승무원은 별도입니다.",
            "Verbündete Infanterie-Bots (0–255; gesamt max. 255). Standard 25v25 für Stabilität; Standard-Match ist 49+50 (50v50); >120 Bots erfordern eine starke CPU. Panzerbesatzungen zählen extra.",
            "Bots d'infanterie alliés (0–255 ; total combiné max 255). Défaut 25v25 pour la stabilité ; match vanilla 49+50 (50v50) ; >120 bots requiert un CPU puissant. Les équipages de chars sont séparés.",
            "Союзные пехотные боты (0–255; сумма союзников и врагов до 255). По умолчанию 25v25 для стабильности; стандартный матч 49+50 (50v50); >120 ботов требуют мощный CPU. Экипажи танков считаются отдельно.");
        A("tipEnemy",
            "敌方步兵 AI 数量（0–255，友军+敌军总计上限 255）。默认 25v25 兼顾流畅与稳定；原版满编为 49+50（50v50）；总计超过 120 人需要高配 CPU。局内调整实时生效。",
            "敵方步兵 AI 數量（0–255，友軍+敵軍總計上限 255）。預設 25v25 兼顧流暢與穩定；原版滿編為 49+50（50v50）；總計超過 120 人需要高配 CPU。局內調整即時生效。",
            "Enemy infantry AI bots (0–255; Friendly + Enemy max 255 combined). Default 25v25 for stability; vanilla full match is 49+50 (50v50); >120 total bots requires a strong CPU. Applies live in-match.",
            "敵歩兵AIの人数（0〜255、味方+敵の合計上限255）。安定性のため既定は25v25、バニラ満員は49+50（50v50）。合計120人超は高性能CPUが必要です。試合中でもリアルタイムに反映されます。",
            "적군 보병 AI 수 (0~255, 아군+적군 합계 최대 255). 안정성을 위해 기본값은 25v25이며 원판 풀방은 49+50 (50v50)입니다. 총 120명 초과 시 고사양 CPU가 필요합니다. 게임 중 실시간 반영됩니다.",
            "Feindliche Infanterie-Bots (0–255; gesamt max. 255). Standard 25v25 für Stabilität; Standard-Match ist 49+50 (50v50); >120 Bots erfordern eine starke CPU. Wirkt live im Match.",
            "Bots d'infanterie ennemis (0–255 ; total combiné max 255). Défaut 25v25 pour la stabilité ; match vanilla 49+50 (50v50) ; >120 bots requiert un CPU puissant. Effet en direct.",
            "Вражеские пехотные боты (0–255; сумма союзников и врагов до 255). По умолчанию 25v25 для стабильности; стандартный матч 49+50 (50v50); >120 ботов требуют мощный CPU. Применяется сразу в бою.");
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
        A("tipFreeRoles",
            "任意小队不限兵种人数限制，且全兵种均可自由上下坦克、侦察车与火炮。",
            "任意小隊不限兵種人數限制，且全兵種均可自由上下坦克、偵察車與火砲。",
            "Removes per-squad role limits and lets any infantry role enter/operate tanks, vehicles, and artillery.",
            "分隊ごとの兵科制限を解除し、全兵科で戦車・車両・砲を自由に操作可能にします。",
            "분대별 병과 인원 제한을 해제하고 모든 병과가 전차·차량·야포에 자유롭게 탑승할 수 있습니다.",
            "Hebt Rollenlimits im Trupp auf und erlaubt jeder Rolle das Betreten von Panzern & Geschützen.",
            "Supprime les limites de rôle et permet à tout soldat de piloter chars et artillerie.",
            "Снимает лимит ролей в отряде и позволяет любой роли управлять танками и артиллерией.");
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
    bool suppressAutoSave = false;
    bool dirtySettings = false;
    bool loadingUe4ss = false;
    string ue4ssIniPathOverride = "";
    Action scheduleBotCapSaveFn;
    Action syncOffFlankGrSecEnabledFn;
    ComboBox langBox, model, side, mode, role, category, crewMode;
    NumericUpDown x, y, z, angle;
    Button spawn, choose, op, backToGame, saveBtn, launchBtn, btnMapAllOn, btnMapAllOff, btnClearTanks;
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

    static IntPtr FindGameWindow() {
        foreach (var p in Process.GetProcessesByName("HLL-Win64-Shipping")) {
            if (p.MainWindowHandle != IntPtr.Zero) return p.MainWindowHandle;
        }
        return IntPtr.Zero;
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
        matchNum("Friendly", "lblFriendly", "tipFriendly", 40, 0, 255, 25, 1);
        matchNum("Enemy", "lblEnemy", "tipEnemy", 67, 0, 255, 25, 1);
        var nFriendly = (NumericUpDown)controls["Friendly"];
        var nEnemy = (NumericUpDown)controls["Enemy"];
        botTotalLbl = mkLabel(left, "", 16, 93, 386, 34, muted, 8.5f, false);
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
            syncingBotCap = true;
            try {
                if (nFriendly.Value + nEnemy.Value > 255) {
                    nEnemy.Value = Math.Max(nEnemy.Minimum, 255 - nFriendly.Value);
                }
            } finally {
                syncingBotCap = false;
            }
            updateBotTotal();
            scheduleBotCapSave();
        };
        nEnemy.ValueChanged += delegate {
            if (syncingBotCap) return;
            syncingBotCap = true;
            try {
                if (nFriendly.Value + nEnemy.Value > 255) {
                    nFriendly.Value = Math.Max(nFriendly.Minimum, 255 - nEnemy.Value);
                }
            } finally {
                syncingBotCap = false;
            }
            updateBotTotal();
            scheduleBotCapSave();
        };
        refreshers.Add(updateBotTotal);
        updateBotTotal();

        var diffLbl = locLabel(left, "lblDifficulty", 16, 128, 352, 22, ink, 9.3f, false);
        helpBadge(left, 376, 128, "tipDifficulty", false);
        var diffBar = new TrackBar {
            Minimum = 40, Maximum = 300, Value = 140, TickFrequency = 20, SmallChange = 10, LargeChange = 20,
            AutoSize = false, Bounds = new Rectangle(12, 151, 276, 26), BackColor = Color.White
        };
        var diffNum = mkNum(left, 294, 151, 104, 40, 300, 140, 10);
        var diffTierLbl = new Label {
            Bounds = new Rectangle(16, 179, 382, 23),
            TextAlign = ContentAlignment.MiddleCenter,
            Font = new Font("Microsoft YaHei UI", 8.5f, FontStyle.Bold),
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

        var fireRateLbl = locLabel(left, "lblBotFireRate", 16, 207, 352, 21, ink, 9.3f, false);
        helpBadge(left, 376, 206, "tipBotFireRate", false);
        fireRateBar = new TrackBar {
            Minimum = 25, Maximum = 300, Value = 100, TickFrequency = 25, SmallChange = 25, LargeChange = 25,
            AutoSize = false, Bounds = new Rectangle(12, 229, 276, 26), BackColor = Color.White
        };
        var fireRateNum = mkNum(left, 294, 229, 104, 25, 300, 100, 25);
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

        var burstLbl = locLabel(left, "lblAutoBurst", 16, 261, 152, 24, ink, 9.0f, false);
        var burstCb = locCombo(left, "autoBurstItems", 170, 260, 200, 4);
        burstCb.Font = new Font("Microsoft YaHei UI", 8.8f);
        burstCb.DropDownWidth = 246;
        controls["AutoBurstInterval"] = burstCb;
        helpBadge(left, 376, 261, "tipAutoBurst", false);
        bindTip(burstLbl, "tipAutoBurst");
        bindTip(burstCb, "tipAutoBurst");
        burstCb.SelectedIndexChanged += delegate {
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };

        matchNum("BotHealth", "lblBotHealth", "tipBotHealth", 291, 10, 500, 100, 10);
        ((NumericUpDown)controls["BotHealth"]).ValueChanged += delegate {
            if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };
        comboBlock(left, "BotAmmo", "lblBotAmmo", "tipBotAmmo", "botAmmoItems", 320, 1);
        comboBlock(left, "AtAmmo", "lblAtAmmo", "tipAtAmmo", "atAmmoItems", 376, 1);
        foreach (string ak in new[] { "BotAmmo", "AtAmmo" }) {
            ((ComboBox)controls[ak]).SelectedIndexChanged += delegate {
                if (!suppressAutoSave && !syncingPerf && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
            };
        }

        var right = card(p, 456, 14, 424, 452, "hdrTimers", null);
        numRow(right, "Warfare", "lblWarfare", "tipWarfare", 52, 0, 360, 0, 5);
        numRow(right, "Offensive", "lblOffensive", "tipOffensive", 92, 0, 180, 0, 5);
        numRow(right, "Skirmish", "lblSkirmish", "tipSkirmish", 132, 0, 180, 0, 5);
        numRow(right, "Capture", "lblCapture", "tipCapture", 172, 0, 900, 0, 5);
        numRow(right, "BotRespawn", "lblBotRespawn", "tipBotRespawn", 212, 1, 60, 5, 1);
        foreach (string tk in new[] { "Warfare", "Offensive", "Skirmish", "Capture", "BotRespawn" }) {
            ((NumericUpDown)controls[tk]).ValueChanged += delegate {
                if (!suppressAutoSave && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
            };
        }
        togRow(right, "OffFlankGR", "lblOffFlankGR", "tipOffFlankGR", 254, true);
        numRow(right, "OffFlankGRSec", "lblOffFlankGRSec", "tipOffFlankGRSec", 294, 30, 900, 300, 15);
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
            if (!suppressAutoSave && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };
        ((NumericUpDown)controls["OffFlankGRSec"]).ValueChanged += delegate {
            if (!suppressAutoSave && scheduleBotCapSaveFn != null) scheduleBotCapSaveFn();
        };
        var noteLbl = locLabel(right, "timerHint", 16, 334, 392, 108, muted, 8.2f, false);
        noteLbl.TextAlign = ContentAlignment.TopLeft;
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
                Text = T(lKey), Checked = val, Bounds = new Rectangle(16, py, 352, 24),
                ForeColor = ink, Font = new Font("Microsoft YaHei UI", 9.1f), UseMnemonic = false
            };
            left.Controls.Add(q);
            controls[key] = q;
            refreshers.Add(delegate { q.Text = T(lKey); });
            q.CheckedChanged += delegate {
                if (immediate) triggerArmorImmediateSave();
                else triggerArmorLiveSave();
            };
            helpBadge(left, 376, py + 1, tKey, false);
            bindTip(q, tKey);
        };
        Action<string, string, string, int, int, int, int, int> armorNum = delegate(string key, string lKey, string tKey, int py, int lo, int hi, int val, int inc) {
            var lbl = locLabel(left, lKey, 16, py, 250, 24, ink, 9.1f, false);
            var n = new NumericUpDown {
                Minimum = lo, Maximum = hi, Value = val, Increment = inc,
                Bounds = new Rectangle(272, py, 94, 24), TextAlign = HorizontalAlignment.Right,
                Font = new Font("Microsoft YaHei UI", 9.1f)
            };
            left.Controls.Add(n);
            controls[key] = n;
            n.ValueChanged += delegate { triggerArmorLiveSave(); };
            helpBadge(left, 376, py + 1, tKey, false);
            bindTip(lbl, tKey);
            bindTip(n, tKey);
        };
        Action<string, string, string, string, int, int> armorCombo = delegate(string key, string lKey, string tKey, string iKey, int py, int defIdx) {
            var lbl = locLabel(left, lKey, 16, py + 1, 114, 24, ink, 9.1f, false);
            var cb = locCombo(left, iKey, 132, py, 234, defIdx);
            cb.Font = new Font("Microsoft YaHei UI", 8.9f);
            cb.DropDownWidth = 260;
            controls[key] = cb;
            cb.SelectedIndexChanged += delegate { triggerArmorLiveSave(); };
            helpBadge(left, 376, py + 2, tKey, false);
            bindTip(lbl, tKey);
            bindTip(cb, tKey);
        };

        armorTog("TanksEnabled",    "lblTanksEnabled",    "tipTanksEnabled",    42, true,  false);
        armorTog("TankIgnoreArmor", "lblTankIgnoreArmor", "tipTankIgnoreArmor", 70, false, false);
        armorCombo("TankTier",      "lblTankTier",        "tipTankTier", "tankTierItems", 98, 0);
        armorNum("Armor",           "lblArmor",           "tipArmor",           128, 0, 6, 1, 1);
        armorNum("MaxTanksPerTeam", "lblMaxTanksPerTeam", "tipMaxTanksPerTeam", 156, 0, 8, 2, 1);
        armorNum("MaxTanksGlobal",  "lblMaxTanksGlobal",  "tipMaxTanksGlobal",  184, 0, 12, 4, 1);
        armorNum("TankRespawnSec",  "lblTankRespawnSec",  "tipTankRespawnSec",  212, 15, 600, 120, 15);
        armorNum("TankRange",       "lblTankRange",       "tipTankRange",       240, 30, 800, 300, 10);
        armorNum("TankSpawnDist",   "lblTankSpawnDist",   "tipTankSpawnDist",   268, 150, 600, 360, 20);
        armorTog("ArmorBalance",    "lblArmorBalance",    "tipArmorBalance",    296, true,  true);
        armorNum("BalanceScore",    "lblBalanceScore",    "tipBalanceScore",    324, 3, 12, 6, 1);
        armorTog("FastSeat",        "lblFastSeat",        "tipFastSeat",        352, true,  false);

        var armorSep = new Panel { Bounds = new Rectangle(16, 388, 382, 1), BackColor = cardBorder };
        left.Controls.Add(armorSep);
        btnClearTanks = locButton(left, "btnClearTanks", 16, 398, 350, 36, false, delegate {
            send("clear_tanks");
        });
        btnClearTanks.BackColor = Color.FromArgb(253, 240, 238);
        btnClearTanks.ForeColor = Color.FromArgb(165, 42, 34);
        btnClearTanks.FlatAppearance.BorderColor = Color.FromArgb(218, 150, 144);
        btnClearTanks.Font = new Font("Microsoft YaHei UI", 9.3f, FontStyle.Bold);
        helpBadge(left, 376, 405, "tipClearTanks", false);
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
        togRow(left, "God", "lblGod", "tipGod", 50, false);
        togRow(left, "HitSound", "lblHitSound", "tipHitSound", 86, true);

        var spdLbl = locLabel(left, "lblSpeed", 16, 126, 352, 24, ink, 9.4f, false);
        helpBadge(left, 376, 127, "tipSpeed", false);
        var spdBar = new TrackBar {
            Minimum = 50, Maximum = 300, Value = 100, TickFrequency = 25, SmallChange = 10, LargeChange = 25,
            AutoSize = false, Bounds = new Rectangle(12, 152, 276, 28), BackColor = Color.White
        };
        var spdNum = mkNum(left, 294, 152, 104, 50, 300, 100, 10);
        spdBar.ValueChanged += delegate { if ((int)spdNum.Value != spdBar.Value) spdNum.Value = spdBar.Value; };
        spdNum.ValueChanged += delegate { int v = (int)spdNum.Value; if (spdBar.Value != v) spdBar.Value = v; };
        left.Controls.Add(spdBar);
        controls["PlayerSpeed"] = spdNum;
        bindTip(spdLbl, "tipSpeed");
        bindTip(spdBar, "tipSpeed");
        bindTip(spdNum, "tipSpeed");

        comboBlock(left, "Ammo", "lblAmmo", "tipAmmo", "ammoItems", 194, 1);
        togRow(left, "FreeRoles", "lblFreeRoles", "tipFreeRoles", 264, true);
        togRow(left, "Commander", "lblCommander", "tipCommander", 302, true);
        togRow(left, "KeepOP", "lblKeepOP", "tipKeepOP", 340, true);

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
        var mapSep = new Panel { Bounds = new Rectangle(16, 198, 382, 1), BackColor = cardBorder };
        right.Controls.Add(mapSep);
        var mapLbl = locLabel(right, "mapHint", 16, 210, 388, 230, muted, 9.0f, false);
        mapLbl.TextAlign = ContentAlignment.TopLeft;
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
            bool isTank = models.Exists(m => m[0] == vk && m[1] == "tank");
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
            position.Text = T("posPrefix") + lastStatusParts[8];
            summary.Text = string.Format(T("scoreSummaryFmt"), lastStatusParts[4], lastStatusParts[5], lastStatusParts[6], lastStatusParts[7]);
            guns.Text = string.Format(T("scoreGunsFmt"), lastStatusParts[9], lastStatusParts[10], lastStatusParts[11]);
        } else {
            bool gameRunning = FindGameWindow() != IntPtr.Zero;
            state.Text = gameRunning ? T("stGameUp") : T("stStandby");
            position.Text = T("posPrefix") + "—";
            summary.Text = T("scoreWait");
            guns.Text = T("scoreGunsDefault");
        }
        if (lastFeedbackMode == "saved") feedback.Text = string.Format(T("fbSaved"), lastSavedTime);
        else if (lastFeedbackMode == "needMatch") feedback.Text = T("fbNeedMatch");
        else if (lastFeedbackMode == "cmdSent") feedback.Text = T("fbCmdSent");
        else if (lastFeedbackMode == "running") feedback.Text = T("fbRunning");
        else if (lastFeedbackMode == "launching") feedback.Text = T("fbLaunching");
        else if (lastFeedbackMode == "ue4ssOn") feedback.Text = T("fbUe4ssOn");
        else if (lastFeedbackMode == "ue4ssOff") feedback.Text = T("fbUe4ssOff");
        else if (lastFeedbackMode == "cmdReply") feedback.Text = translate(lastCmdRaw);
        else feedback.Text = T("fbDefault");
    }

    void loadSettings() {
        loadUe4ssDebugState();
        string iniPath = Path.Combine(folder, "solo.ini");
        if (!File.Exists(iniPath)) {
            if (syncOffFlankGrSecEnabledFn != null) syncOffFlankGrSecEnabledFn();
            applyLanguage();
            return;
        }
        suppressAutoSave = true;
        syncingPerf = true;
        try {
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
            if (syncOffFlankGrSecEnabledFn != null) syncOffFlankGrSecEnabledFn();
            suppressLangSave = true;
            langBox.SelectedIndex = langIdx;
            suppressLangSave = false;
            applyLanguage();
        } finally {
            syncingPerf = false;
            suppressAutoSave = false;
            dirtySettings = false;
        }
    }

    void save() {
        botCapSaveTimer.Stop();
        var data = new StringBuilder("[Solo]\r\n");
        data.AppendLine("Lang=" + langCodes[langIdx]);
        foreach (var item in controls) {
            var c = item.Value;
            int v = c is CheckBox ? (((CheckBox)c).Checked ? 1 : 0)
                  : c is ComboBox ? ((ComboBox)c).SelectedIndex
                  : (int)((NumericUpDown)c).Value;
            data.AppendLine(item.Key + "=" + v);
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
            default: return msg;
        }
    }

    string read(string path) {
        using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
        using (var r = new StreamReader(f, utf)) return r.ReadToEnd();
    }

    void update() {
        bool gameRunning = FindGameWindow() != IntPtr.Zero;
        backToGame.Visible = gameRunning;
        try {
            string file = Path.Combine(folder, "status.txt");
            if (!File.Exists(file) || (DateTime.UtcNow - File.GetLastWriteTimeUtc(file)).TotalSeconds > 6) {
                lastStatusParts = null;
                state.Text = gameRunning ? T("stGameUp") : T("stStandby");
                session = "";
                return;
            }
            string[] a = read(file).Trim().Split('|');
            if (a.Length != 12) return;
            lastStatusParts = a;
            if (session != a[0]) { session = a[0]; last = a[1]; pending = ""; previousScore = ""; }
            state.Text = string.Format(T("stLiveFmt"), a[3], a[4], a[5], a[6]);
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
        } finally {
            spawn.Enabled = choose.Enabled = op.Enabled = (session.Length > 0);
            if (btnClearTanks != null) btnClearTanks.Enabled = (session.Length > 0);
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

        helpBadge(banner, 898, 23, "tipHeader", true);

        // 7 Clean Tabs (compact padding so all 8 languages fit cleanly in 904px)
        tabs.Bounds = new Rectangle(18, 86, 904, 522);
        tabs.SizeMode = TabSizeMode.Normal;
        tabs.Padding = new Point(7, 7);
        tabs.Font = new Font("Microsoft YaHei UI", 8.9f);
        Controls.Add(tabs);

        buildMatchTab();
        buildArmorTab();
        buildPlayerTab();
        buildUniformTab();
        buildPerfTab();
        buildSpawnTab();
        buildScoreTab();

        // Bottom Bar
        feedback = mkLabel(this, T("fbDefault"), 20, 622, 520, 40, muted, 9.1f, false);
        saveBtn = locButton(this, "btnSave", 552, 620, 168, 40, false, save);
        launchBtn = locButton(this, "btnLaunch", 732, 620, 190, 40, true, delegate {
            save();
            TopMost = true;
            if (Process.GetProcessesByName("HLL-Win64-Shipping").Length > 0) {
                lastFeedbackMode = "running";
                feedback.Text = T("fbRunning");
                return;
            }
            string launcher = Path.Combine(root, "HLLoffline_start.exe");
            Process.Start(new ProcessStartInfo(launcher) { WorkingDirectory = root, UseShellExecute = true });
            lastFeedbackMode = "launching";
            feedback.Text = T("fbLaunching");
        });

        loadSettings();
        Shown += delegate { if (startOverlay) ShowOverlay(); };
        update();
        timer.Interval = 550;
        timer.Tick += delegate { update(); };
        timer.Start();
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
