using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;

class PanelTests {
    static void Assert(bool cond, string msg) {
        if (!cond) throw new Exception("ASSERT FAILED: " + msg);
    }

    static void CheckCardLayout(Panel card, string cardName) {
        var children = new List<Control>();
        foreach (Control c in card.Controls) {
            // Skip header strip (at top y==1)
            if (c is Panel && c.Top <= 2 && c.Height <= 40) continue;
            children.Add(c);
            Assert(c.Left >= 4 && c.Top >= 37, cardName + " control out of top/left bounds: " + c.Name + " " + c.Bounds);
            Assert(c.Right <= card.Width - 4 && c.Bottom <= card.Height - 4,
                cardName + " control overflows card (" + card.Width + "x" + card.Height + "): " + c.GetType().Name + " " + c.Bounds);
        }
        for (int i = 0; i < children.Count; i++) {
            for (int j = i + 1; j < children.Count; j++) {
                Rectangle a = children[i].Bounds;
                Rectangle b = children[j].Bounds;
                if (a.IntersectsWith(b)) {
                    throw new Exception("OVERLAP in " + cardName + ": "
                        + children[i].GetType().Name + " " + a + " (" + children[i].Text + ") vs "
                        + children[j].GetType().Name + " " + b + " (" + children[j].Text + ")");
                }
            }
        }
    }

    static void CheckSubCardLayout(Panel sub, string subName) {
        var children = new List<Control>();
        foreach (Control c in sub.Controls) {
            // Skip top 4px colored accent bar
            if (c is Panel && c.Top <= 2 && c.Height <= 6) continue;
            children.Add(c);
            Assert(c.Left >= 4 && c.Top >= 6, subName + " control out of top/left bounds: " + c.GetType().Name + " " + c.Bounds);
            Assert(c.Right <= sub.Width - 4 && c.Bottom <= sub.Height - 2,
                subName + " control overflows sub-card (" + sub.Width + "x" + sub.Height + "): " + c.GetType().Name + " " + c.Bounds);
        }
        for (int i = 0; i < children.Count; i++) {
            for (int j = i + 1; j < children.Count; j++) {
                Rectangle a = children[i].Bounds;
                Rectangle b = children[j].Bounds;
                if (a.IntersectsWith(b)) {
                    throw new Exception("OVERLAP in " + subName + ": "
                        + children[i].GetType().Name + " " + a + " (" + children[i].Text + ") vs "
                        + children[j].GetType().Name + " " + b + " (" + children[j].Text + ")");
                }
            }
        }
    }

    static string ResolveMainLuaPath(string[] args) {
        if (args.Length > 2 && !string.IsNullOrEmpty(args[2]) && File.Exists(args[2])) return args[2];
        string[] probes = new[] {
            @"f:\Hell Let Loose\HLL\Binaries\Win64\ue4ss\Mods\HLLoffline_start\Scripts\main.lua",
            Path.GetFullPath(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, @"..\..\HLLoffline_start\Scripts\main.lua")),
            Path.GetFullPath(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, @"..\..\..\HLLoffline_start\Scripts\main.lua")),
        };
        foreach (string probe in probes) {
            if (File.Exists(probe)) return probe;
        }
        return "";
    }

    static HashSet<string> ExtractLuaLevelPaths(string luaPath) {
        string text = File.ReadAllText(luaPath, new UTF8Encoding(false));
        var levels = new HashSet<string>(StringComparer.Ordinal);
        var entryRe = new Regex(@"\{([^\r\n{}]+)\}");
        var pathRe = new Regex(@"""(/Game/[^""]+)""");
        foreach (Match em in entryRe.Matches(text)) {
            string body = em.Groups[1].Value;
            if (!body.Contains("\"level\"")) continue;
            Match pm = pathRe.Match(body);
            if (pm.Success) levels.Add(pm.Groups[1].Value);
        }
        return levels;
    }

    static string BuildSampleUe4ssIni(string[] hookKeys, string initialVal) {
        var sb = new StringBuilder();
        sb.Append("[General]\r\n");
        sb.Append("; Keep hot reload disabled\r\n");
        sb.Append("EnableHotReloadSystem = 0\r\n");
        sb.Append("\r\n");
        sb.Append("[Debug]\r\n");
        sb.Append("; Whether to enable the external UE4SS debug console.\r\n");
        sb.Append("ConsoleEnabled = " + initialVal + "\r\n");
        sb.Append("GuiConsoleEnabled = " + initialVal + " ; inline comment kept\r\n");
        sb.Append("GuiConsoleVisible = " + initialVal + "\r\n");
        sb.Append("GraphicsAPI = opengl\r\n");
        sb.Append("\r\n");
        sb.Append("[Hooks]\r\n");
        sb.Append("; Engine hooks comment preserved\r\n");
        sb.Append("HookLoadMap = 1\r\n");
        sb.Append("HookEngineTick = 1\r\n");
        sb.Append("HookLocalPlayerExec = 1\r\n");
        sb.Append("HookProcessConsoleExec = 1\r\n");
        sb.Append("EngineTickResolveMethod = Scan\r\n");
        foreach (string k in hookKeys) {
            if (k == "HookBeginPlay" || k == "HookEndPlay") {
                sb.Append(k + "  = " + initialVal + "\r\n");
            } else {
                sb.Append(k + " = " + initialVal + "\r\n");
            }
        }
        sb.Append("FExecVTableOffsetInLocalPlayer = 0x28\r\n");
        return sb.ToString();
    }

    static void VerifyGameIniHelpers(string root) {
        string subDir = Path.Combine(root, "game_ini_unit");
        string ini = Path.Combine(subDir, "Game.ini");
        if (Directory.Exists(subDir)) Directory.Delete(subDir, true);

        // 1. Non-existent + skipIntro=false must NOT create file
        Assert(!FieldPanel.ReadSkipIntroGameIni(ini), "ReadSkipIntroGameIni must be false when missing");
        FieldPanel.WriteSkipIntroGameIni(ini, false);
        Assert(!File.Exists(ini), "WriteSkipIntroGameIni(false) must not create missing Game.ini");

        // 2. Existing Game.ini with comments & unrelated section -> add skip-intro cleanly
        Directory.CreateDirectory(subDir);
        string baseIni =
            "[/Script/Engine.GameSession]\r\n" +
            "; Keep user comment intact\r\n" +
            "MaxPlayers=100\r\n";
        File.WriteAllText(ini, baseIni, new UTF8Encoding(false));
        FieldPanel.WriteSkipIntroGameIni(ini, true);
        Assert(FieldPanel.ReadSkipIntroGameIni(ini), "ReadSkipIntroGameIni must be true after enable");
        string enabledText = File.ReadAllText(ini, new UTF8Encoding(false));
        Assert(enabledText.Contains("[/Script/Engine.GameSession]"), "GameSession section lost");
        Assert(enabledText.Contains("; Keep user comment intact"), "User comment lost on Game.ini add");
        Assert(enabledText.Contains("MaxPlayers=100"), "MaxPlayers=100 lost on Game.ini add");
        Assert(enabledText.Contains("[/Script/MoviePlayer.MoviePlayerSettings]"), "Missing MoviePlayerSettings header");
        Assert(enabledText.Contains("bWaitForMoviesToComplete=False"), "Missing bWaitForMoviesToComplete=False");
        Assert(enabledText.Contains("bMoviesAreSkippable=True"), "Missing bMoviesAreSkippable=True");
        Assert(enabledText.Contains("!StartupMovies=ClearArray"), "Missing !StartupMovies=ClearArray");
        string[] expectedMovies = { "BlackMatter4K", "Cover6", "ExpressionLogo", "FlixInteractive", "Team17", "Unreal", "Vivox" };
        foreach (string mv in expectedMovies) {
            Assert(enabledText.Contains("-StartupMovies=" + mv), "Missing -StartupMovies=" + mv);
        }

        // 3. Idempotent re-write must produce byte-identical output (no duplicated lines)
        FieldPanel.WriteSkipIntroGameIni(ini, true);
        string enabledAgain = File.ReadAllText(ini, new UTF8Encoding(false));
        Assert(enabledAgain == enabledText, "WriteSkipIntroGameIni(true) is not idempotent");

        // 4. Disable removes managed MoviePlayerSettings section cleanly while preserving baseIni
        FieldPanel.WriteSkipIntroGameIni(ini, false);
        Assert(!FieldPanel.ReadSkipIntroGameIni(ini), "ReadSkipIntroGameIni must be false after disable");
        string restoredText = File.ReadAllText(ini, new UTF8Encoding(false));
        Assert(!restoredText.Contains("[/Script/MoviePlayer.MoviePlayerSettings]"), "Empty MoviePlayerSettings header was not removed");
        Assert(!restoredText.Contains("!StartupMovies="), "Stale !StartupMovies left behind");
        Assert(!restoredText.Contains("-StartupMovies=Team17"), "Stale -StartupMovies left behind");
        Assert(restoredText.Contains("; Keep user comment intact") && restoredText.Contains("MaxPlayers=100"),
            "Base Game.ini content lost after disabling skip intro");

        // 5. Preserve user-owned custom key inside MoviePlayerSettings when toggling OFF
        string customIni =
            "[/Script/MoviePlayer.MoviePlayerSettings]\r\n" +
            "; User custom note\r\n" +
            "CustomUserMovieFlag=1\r\n";
        File.WriteAllText(ini, customIni, new UTF8Encoding(false));
        FieldPanel.WriteSkipIntroGameIni(ini, true);
        string customOn = File.ReadAllText(ini, new UTF8Encoding(false));
        Assert(customOn.Contains("CustomUserMovieFlag=1") && customOn.Contains("; User custom note") &&
               customOn.Contains("!StartupMovies=ClearArray"), "Custom MoviePlayerSettings content lost on enable");
        FieldPanel.WriteSkipIntroGameIni(ini, false);
        string customOff = File.ReadAllText(ini, new UTF8Encoding(false));
        Assert(customOff.Contains("[/Script/MoviePlayer.MoviePlayerSettings]") &&
               customOff.Contains("; User custom note") &&
               customOff.Contains("CustomUserMovieFlag=1") &&
               !customOff.Contains("!StartupMovies="),
            "Disabling skip intro must keep non-managed keys inside MoviePlayerSettings");
    }

    [STAThread]
    static int Main(string[] args) {
        try {
            RunTests(args);
            return 0;
        } catch (Exception ex) {
            Console.WriteLine("FAIL: " + ex.GetType().FullName + ": " + ex.Message);
            Console.WriteLine(ex.StackTrace);
            return 1;
        }
    }

    static void RunTests(string[] args) {
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        string root = args.Length > 0 ? args[0] : AppDomain.CurrentDomain.BaseDirectory;
        string shotDir = args.Length > 1 ? args[1] : root;
        Directory.CreateDirectory(root);
        Directory.CreateDirectory(shotDir);

        // Verify isolated Game.ini helpers before touching any UI
        VerifyGameIniHelpers(root);

        // Verify QuickMaps / QuickLayers static catalog + exact 1-to-1 match with main.lua
        Assert(FieldPanel.QuickMaps.Length == 15, "Expected 15 QuickMaps, got " + FieldPanel.QuickMaps.Length);
        Assert(FieldPanel.QuickLayers.Length == 89, "Expected 89 QuickLayers, got " + FieldPanel.QuickLayers.Length);
        var catalogPathSet = new HashSet<string>(StringComparer.Ordinal);
        var catalogKeySet = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var l in FieldPanel.QuickLayers) {
            Assert(l.LevelPath.StartsWith("/Game/"), "Invalid QuickLayer path: " + l.LevelPath);
            Assert(catalogPathSet.Add(l.LevelPath), "Duplicate QuickLayer LevelPath: " + l.LevelPath);
            string ck = l.MapKey + "|" + l.Mode + "|" + l.Attacker + "|" + l.Weather;
            Assert(catalogKeySet.Add(ck), "Duplicate QuickLayer tuple: " + ck);
        }
        string mainLuaPath = ResolveMainLuaPath(args);
        Assert(!string.IsNullOrEmpty(mainLuaPath) && File.Exists(mainLuaPath),
            "Could not locate HLLoffline_start\\Scripts\\main.lua for 1-to-1 catalog cross-check");
        var luaLevels = ExtractLuaLevelPaths(mainLuaPath);
        Assert(luaLevels.Count == 89, "Expected 89 'level' paths in main.lua, got " + luaLevels.Count);
        Assert(catalogPathSet.SetEquals(luaLevels),
            "FieldPanel.QuickLayers does NOT match main.lua 'level' paths 1-to-1");

        var f = typeof(FieldPanel);
        var flags = BindingFlags.NonPublic | BindingFlags.Instance;
        var sflags = BindingFlags.NonPublic | BindingFlags.Static;
        var debugKeys = (string[])f.GetField("Ue4ssDebugSectionKeys", sflags).GetValue(null);
        var hookKeys = (string[])f.GetField("Ue4ssHookSectionKeys", sflags).GetValue(null);

        // Prepare isolated temp UE4SS-settings.ini inside test root (NEVER touches real game config)
        string tempUe4ssIni = Path.Combine(root, "UE4SS-settings.ini");
        File.WriteAllText(tempUe4ssIni, BuildSampleUe4ssIni(hookKeys, "0"), new UTF8Encoding(false));

        // Clean any leftover isolated Game.ini / quick_launch.txt in test root
        string tempGameIni = Path.Combine(root, "Game.ini");
        string tempQuickFile = Path.Combine(root, "quick_launch.txt");
        if (File.Exists(tempGameIni)) File.Delete(tempGameIni);
        if (File.Exists(tempQuickFile)) File.Delete(tempQuickFile);

        using (Form p = (Form)Activator.CreateInstance(f, flags, null, new object[] { root, false }, null)) {
            var fp = (FieldPanel)p;
            var tabs = (TabControl)f.GetField("tabs", flags).GetValue(p);
            var controls = (Dictionary<string, Control>)f.GetField("controls", flags).GetValue(p);
            var langBox = (ComboBox)f.GetField("langBox", flags).GetValue(p);
            var mode = (ComboBox)f.GetField("mode", flags).GetValue(p);
            var xNum = (NumericUpDown)f.GetField("x", flags).GetValue(p);
            var yNum = (NumericUpDown)f.GetField("y", flags).GetValue(p);
            var zNum = (NumericUpDown)f.GetField("z", flags).GetValue(p);
            var yawNum = (NumericUpDown)f.GetField("angle", flags).GetValue(p);
            var spawnBtn = (Button)f.GetField("spawn", flags).GetValue(p);
            var modelCb = (ComboBox)f.GetField("model", flags).GetValue(p);
            var sideCb = (ComboBox)f.GetField("side", flags).GetValue(p);
            var chkUe4ssDebug = (CheckBox)f.GetField("chkUe4ssDebug", flags).GetValue(p);
            var fireRateBar = (TrackBar)f.GetField("fireRateBar", flags).GetValue(p);
            var screenPctBar = (TrackBar)f.GetField("screenPctBar", flags).GetValue(p);
            var screenPctValLbl = (Label)f.GetField("screenPctValLbl", flags).GetValue(p);
            var ue4ssDebugHintLbl = (Label)f.GetField("ue4ssDebugHintLbl", flags).GetValue(p);
            var btnMapAllOn = (Button)f.GetField("btnMapAllOn", flags).GetValue(p);
            var btnMapAllOff = (Button)f.GetField("btnMapAllOff", flags).GetValue(p);
            var btnClearTanks = (Button)f.GetField("btnClearTanks", flags).GetValue(p);
            var cbQuickMap = (ComboBox)f.GetField("cbQuickMap", flags).GetValue(p);
            var cbQuickMode = (ComboBox)f.GetField("cbQuickMode", flags).GetValue(p);
            var cbQuickAttacker = (ComboBox)f.GetField("cbQuickAttacker", flags).GetValue(p);
            var cbQuickWeather = (ComboBox)f.GetField("cbQuickWeather", flags).GetValue(p);
            var quickLayerPreviewLbl = (Label)f.GetField("quickLayerPreviewLbl", flags).GetValue(p);
            var quickNativeFactionLbl = (Label)f.GetField("quickNativeFactionLbl", flags).GetValue(p);
            var quickMatchupLbl = (Label)f.GetField("quickMatchupLbl", flags).GetValue(p);
            var btnQuickLaunch = (Button)f.GetField("btnQuickLaunch", flags).GetValue(p);
            var btnFacReset = (Button)f.GetField("btnFacReset", flags).GetValue(p);
            var btnFacSwap = (Button)f.GetField("btnFacSwap", flags).GetValue(p);
            var btnFacUsRus = (Button)f.GetField("btnFacUsRus", flags).GetValue(p);
            var btnFacUkRus = (Button)f.GetField("btnFacUkRus", flags).GetValue(p);
            var btnModeNormal = (Button)f.GetField("btnModeNormal", flags).GetValue(p);
            var btnModeZombie = (Button)f.GetField("btnModeZombie", flags).GetValue(p);
            var btnModeTankBattle = (Button)f.GetField("btnModeTankBattle", flags).GetValue(p);
            var zombieSubCard = (Panel)f.GetField("zombieSubCard", flags).GetValue(p);
            var tankBattleSubCard = (Panel)f.GetField("tankBattleSubCard", flags).GetValue(p);
            var tbTypesBar = (Panel)f.GetField("tbTypesBar", flags).GetValue(p);
            var zombieBannerLbl = (Label)f.GetField("zombieBannerLbl", flags).GetValue(p);
            var friendlyVehicleTitle = f.GetMethod("FriendlyVehicleTitle", flags);
            var translateMethod = f.GetMethod("translate", flags);
            var resolveGameIniMethod = f.GetMethod("ResolveGameIniPath", flags);
            var writeQuickFileMethod = f.GetMethod("WriteQuickLaunchFile", flags);

            // Prove test root Game.ini is strictly isolated (NEVER %LOCALAPPDATA%)
            string resolvedGameIni = (string)resolveGameIniMethod.Invoke(p, null);
            Assert(string.Equals(Path.GetFullPath(resolvedGameIni), Path.GetFullPath(tempGameIni), StringComparison.OrdinalIgnoreCase),
                "ResolveGameIniPath in test root MUST isolate to <root>\\Game.ini, got: " + resolvedGameIni);
            // Also verify gameIniPathOverride works
            var gameIniOverrideField = f.GetField("gameIniPathOverride", flags);
            string customOverridePath = Path.Combine(root, "override_game.ini");
            gameIniOverrideField.SetValue(p, customOverridePath);
            Assert((string)resolveGameIniMethod.Invoke(p, null) == customOverridePath, "gameIniPathOverride ignored");
            gameIniOverrideField.SetValue(p, "");

            Assert(btnMapAllOn != null && btnMapAllOff != null, "Missing Map Intel one-click All-On/All-Off buttons");
            Assert(btnClearTanks != null, "Missing Delete All Tanks button (btnClearTanks)");
            Assert(!btnClearTanks.Enabled, "btnClearTanks must be disabled before match session connects");
            Assert(btnQuickLaunch != null && btnFacReset != null && btnFacSwap != null && btnFacUsRus != null && btnFacUkRus != null,
                "Missing Quick Play action / preset buttons");
            Assert(friendlyVehicleTitle != null && translateMethod != null, "Missing reflection methods");
            Assert(!controls.ContainsKey("AxisAllMG42"), "AxisAllMG42 toggle must NOT exist");

            p.ShowInTaskbar = false;
            p.Opacity = 0;
            p.Show();
            Application.DoEvents();

            // 1. Verify Quick Play controls & defaults (Tab 0)
            var cQuickEn = (CheckBox)controls["QuickLaunchEnabled"];
            var cSkipIntro = (CheckBox)controls["SkipIntroMovies"];
            var cFacT1 = (ComboBox)controls["FactionTeam1"];
            var cFacT2 = (ComboBox)controls["FactionTeam2"];
            Assert(cQuickEn.Checked == true, "QuickLaunchEnabled default must be true (1)");
            Assert(cSkipIntro.Checked == true, "SkipIntroMovies default must be true (1)");
            Assert(cFacT1.Items.Count == 7 && cFacT1.SelectedIndex == 0, "FactionTeam1 must have 7 items (0..6) default 0");
            Assert(cFacT2.Items.Count == 7 && cFacT2.SelectedIndex == 0, "FactionTeam2 must have 7 items (0..6) default 0");
            Assert(cbQuickMap.Items.Count == 15, "cbQuickMap must have 15 items");
            Assert(fp.ResolvedQuickLayerPath() == "/Game/Maps/carentan_warfare",
                "Default Quick Play layer must be /Game/Maps/carentan_warfare, got " + fp.ResolvedQuickLayerPath());
            Assert(!cbQuickAttacker.Enabled, "cbQuickAttacker must be disabled in Warfare mode");

            // 1a. Exhaustively traverse cascaded UI (Map -> Mode -> Attacker -> Weather) and prove all 89 layers reachable
            var reachedLayers = new HashSet<string>(StringComparer.Ordinal);
            for (int mi = 0; mi < cbQuickMap.Items.Count; mi++) {
                cbQuickMap.SelectedIndex = mi;
                Application.DoEvents();
                Assert(cbQuickMode.Items.Count >= 1, "No modes for map index " + mi);
                for (int moi = 0; moi < cbQuickMode.Items.Count; moi++) {
                    cbQuickMode.SelectedIndex = moi;
                    Application.DoEvents();
                    int atkCount = cbQuickAttacker.Enabled ? cbQuickAttacker.Items.Count : 1;
                    if (cbQuickAttacker.Enabled) {
                        Assert(atkCount == 2, "Offensive mode must expose exactly 2 attacker options for map index " + mi);
                    }
                    for (int ai = 0; ai < atkCount; ai++) {
                        if (cbQuickAttacker.Enabled) {
                            cbQuickAttacker.SelectedIndex = ai;
                            Application.DoEvents();
                        }
                        Assert(cbQuickWeather.Items.Count >= 1, "No weather options for map=" + mi + " mode=" + moi + " atk=" + ai);
                        for (int wi = 0; wi < cbQuickWeather.Items.Count; wi++) {
                            cbQuickWeather.SelectedIndex = wi;
                            Application.DoEvents();
                            string lp = fp.ResolvedQuickLayerPath();
                            Assert(!string.IsNullOrEmpty(lp) && lp.StartsWith("/Game/"), "Invalid resolved layer: " + lp);
                            Assert(quickLayerPreviewLbl.Text.Contains(lp), "Layer preview missing path " + lp);
                            reachedLayers.Add(lp);
                        }
                    }
                }
            }
            Assert(reachedLayers.Count == 89 && reachedLayers.SetEquals(catalogPathSet),
                "Cascaded Quick Play UI reached " + reachedLayers.Count + "/89 layers (expected exact 89 match)");

            // 1b. Verify Driel Offensive Attacker 2 displays UK/Commonwealth (not US) while resolving driel_offensive_us
            int drielIdx = -1;
            int elAlameinIdx = -1;
            int carentanIdx = -1;
            for (int qi = 0; qi < FieldPanel.QuickMaps.Length; qi++) {
                if (FieldPanel.QuickMaps[qi].Key == "driel") drielIdx = qi;
                if (FieldPanel.QuickMaps[qi].Key == "elalamein") elAlameinIdx = qi;
                if (FieldPanel.QuickMaps[qi].Key == "carentan") carentanIdx = qi;
            }
            Assert(drielIdx >= 0 && elAlameinIdx >= 0 && carentanIdx >= 0, "Missing driel/elalamein/carentan in QuickMaps");
            cbQuickMap.SelectedIndex = drielIdx;
            Application.DoEvents();
            cbQuickMode.SelectedIndex = 1; // off
            Application.DoEvents();
            cbQuickAttacker.SelectedIndex = 1; // Team 2 attacks
            Application.DoEvents();
            Assert(fp.ResolvedQuickLayerPath() == "/Game/Maps/driel_offensive_us",
                "Driel Offensive Team 2 must resolve /Game/Maps/driel_offensive_us, got " + fp.ResolvedQuickLayerPath());
            string drielAtkZh = cbQuickAttacker.Items[1].ToString();
            Assert(drielAtkZh.Contains("英军") && !drielAtkZh.Contains("美军"),
                "Driel Offensive Attacker 2 zh-CN must display UK (英军), got: " + drielAtkZh);
            Assert(quickNativeFactionLbl.Text.Contains("英军"), "Driel native faction zh-CN must show 英军: " + quickNativeFactionLbl.Text);
            langBox.SelectedIndex = 2; // English
            Application.DoEvents();
            string drielAtkEn = cbQuickAttacker.Items[1].ToString();
            Assert(drielAtkEn.Contains("British") && !drielAtkEn.Contains("United States"),
                "Driel Offensive Attacker 2 en must display British, got: " + drielAtkEn);
            Assert(quickNativeFactionLbl.Text.Contains("UK"), "Driel native faction en must show UK: " + quickNativeFactionLbl.Text);
            langBox.SelectedIndex = 0; // back to zh-CN
            Application.DoEvents();

            // 1c. Verify Custom Faction presets, Swap Sides (resolves native factions), Offensive attacker live label, and Civil War badge
            cbQuickMap.SelectedIndex = carentanIdx;
            Application.DoEvents();
            cbQuickMode.SelectedIndex = 1; // off
            Application.DoEvents();
            btnFacSwap.PerformClick();
            Application.DoEvents();
            Assert(cFacT1.SelectedIndex == 2 && cFacT2.SelectedIndex == 1,
                "Swap Sides on Carentan (native GER/US) must produce US(2) vs GER(1), got " + cFacT1.SelectedIndex + "/" + cFacT2.SelectedIndex);
            Assert(cbQuickAttacker.Items[0].ToString().Contains("美军") && cbQuickAttacker.Items[1].ToString().Contains("德军"),
                "Offensive attacker dropdown did not live-reflect swapped factions");

            btnFacUsRus.PerformClick();
            Application.DoEvents();
            Assert(cFacT1.SelectedIndex == 2 && cFacT2.SelectedIndex == 3, "US vs USSR preset must set (2,3)");

            btnFacUkRus.PerformClick();
            Application.DoEvents();
            Assert(cFacT1.SelectedIndex == 4 && cFacT2.SelectedIndex == 3, "UK vs USSR preset must set (4,3)");

            btnFacReset.PerformClick();
            Application.DoEvents();
            Assert(cFacT1.SelectedIndex == 0 && cFacT2.SelectedIndex == 0, "Map Default preset must reset to (0,0)");

            // Swap on El Alamein (native DAK=5, B8A=6)
            cbQuickMap.SelectedIndex = elAlameinIdx;
            Application.DoEvents();
            btnFacSwap.PerformClick();
            Application.DoEvents();
            Assert(cFacT1.SelectedIndex == 6 && cFacT2.SelectedIndex == 5,
                "Swap Sides on El Alamein (native DAK/B8A) must produce B8A(6) vs DAK(5), got " + cFacT1.SelectedIndex + "/" + cFacT2.SelectedIndex);
            btnFacReset.PerformClick();
            Application.DoEvents();

            // Civil War badge (explicit 2 vs 2 and implicit native-match 0 vs 1 on Carentan)
            cbQuickMap.SelectedIndex = carentanIdx;
            cbQuickMode.SelectedIndex = 1; // off -> restore QuickAttacker to default 1
            Application.DoEvents();
            cbQuickAttacker.SelectedIndex = 0;
            Application.DoEvents();
            cbQuickMode.SelectedIndex = 0; // war
            Application.DoEvents();
            Color normalMatchupFore = quickMatchupLbl.ForeColor;
            cFacT1.SelectedIndex = 2;
            cFacT2.SelectedIndex = 2;
            Application.DoEvents();
            Assert(quickMatchupLbl.Text.Contains("内战") && quickMatchupLbl.ForeColor != normalMatchupFore,
                "Civil War badge not activated for US vs US: " + quickMatchupLbl.Text);
            cFacT1.SelectedIndex = 0; // native GER (1)
            cFacT2.SelectedIndex = 1; // override GER (1) -> implicit Civil War
            Application.DoEvents();
            Assert(quickMatchupLbl.Text.Contains("内战"), "Implicit Civil War (native GER vs override GER) did not activate badge");
            btnFacReset.PerformClick();
            Application.DoEvents();
            Assert(!quickMatchupLbl.Text.Contains("内战") && quickMatchupLbl.ForeColor == normalMatchupFore,
                "Civil War badge did not clear after reset");

            // 1d. Verify SkipIntroMovies checkbox live-syncs isolated <root>\Game.ini
            cSkipIntro.Checked = false;
            Application.DoEvents();
            Assert(!FieldPanel.ReadSkipIntroGameIni(tempGameIni), "Unchecking SkipIntroMovies must leave Game.ini skip-intro false");
            cSkipIntro.Checked = true;
            Application.DoEvents();
            Assert(FieldPanel.ReadSkipIntroGameIni(tempGameIni), "Checking SkipIntroMovies must write isolated <root>\\Game.ini");
            cSkipIntro.Checked = false;
            Application.DoEvents();
            Assert(!FieldPanel.ReadSkipIntroGameIni(tempGameIni), "Unchecking SkipIntroMovies must cleanly revert isolated <root>\\Game.ini");
            cSkipIntro.Checked = true;
            Application.DoEvents();

            // 1e. Verify WriteQuickLaunchFile write + delete
            writeQuickFileMethod.Invoke(p, new object[] { true });
            Assert(File.Exists(tempQuickFile) && File.ReadAllText(tempQuickFile).Trim() == "/Game/Maps/carentan_warfare",
                "WriteQuickLaunchFile(true) did not write expected layer path");
            writeQuickFileMethod.Invoke(p, new object[] { false });
            Assert(!File.Exists(tempQuickFile), "WriteQuickLaunchFile(false) did not delete quick_launch.txt");

            // 2. Verify all Armor controls exist with exact defaults & bounds (Tab 2)
            string[] existingArmorKeys = { "TanksEnabled", "SpgEnabled", "Armor", "TankRange", "TankSpawnDist", "ArmorBalance", "BalanceScore", "FastSeat" };
            foreach (var k in existingArmorKeys) Assert(controls.ContainsKey(k), "Missing existing control: " + k);

            var cTanksEnabled = (CheckBox)controls["TanksEnabled"];
            var cSpgEnabled = (CheckBox)controls["SpgEnabled"];
            var cIgnore = (CheckBox)controls["TankIgnoreArmor"];
            Assert(cTanksEnabled.Checked == true, "TanksEnabled default must be true");
            Assert(cSpgEnabled.Checked == true, "SpgEnabled default must be true");
            Assert(!cIgnore.Checked, "TankIgnoreArmor default must be false");
            Assert(cSpgEnabled.Top >= cTanksEnabled.Bottom && cIgnore.Top >= cSpgEnabled.Bottom,
                "SpgEnabled must sit cleanly between TanksEnabled and TankIgnoreArmor");

            var cTier = (ComboBox)controls["TankTier"];
            Assert(cTier.Items.Count == 7 && cTier.SelectedIndex == 0, "TankTier must have 7 items (0..6) default 0");

            var cRespawn = (NumericUpDown)controls["TankRespawnSec"];
            Assert(cRespawn.Minimum == 15 && cRespawn.Maximum == 600 && cRespawn.Value == 120 && cRespawn.Increment == 15,
                "TankRespawnSec bounds/default mismatch");

            var cMaxTeam = (NumericUpDown)controls["MaxTanksPerTeam"];
            Assert(cMaxTeam.Minimum == 0 && cMaxTeam.Maximum == 10 && cMaxTeam.Value == 2 && cMaxTeam.Increment == 1,
                "MaxTanksPerTeam bounds/default mismatch");

            var cMaxGlobal = (NumericUpDown)controls["MaxTanksGlobal"];
            Assert(cMaxGlobal.Minimum == 0 && cMaxGlobal.Maximum == 16 && cMaxGlobal.Value == 4 && cMaxGlobal.Increment == 1,
                "MaxTanksGlobal bounds/default mismatch");

            var cTbMode = (CheckBox)controls["TankBattleMode"];
            var cTbBaseT1 = (NumericUpDown)controls["TankBattleBaseTanksTeam1"];
            var cTbBaseT2 = (NumericUpDown)controls["TankBattleBaseTanksTeam2"];
            var cTbMax = (NumericUpDown)controls["TankBattleMaxTanks"];
            var cTbDiff = (ComboBox)controls["TankBattleDifficulty"];
            var cTbSpg = (CheckBox)controls["TankBattleAllowSpg"];
            var cTbRecon = (CheckBox)controls["TankBattleAllowRecon"];
            var cTbLight = (CheckBox)controls["TankBattleAllowLight"];
            var cTbMed = (CheckBox)controls["TankBattleAllowMedium"];
            var cTbHeavy = (CheckBox)controls["TankBattleAllowHeavy"];
            var cZombieTeam = (ComboBox)controls["ZombieTeam"];
            var cFastRep = (CheckBox)controls["FastVehicleRepair"];
            Assert(!cTbMode.Checked &&
                   cTbBaseT1.Minimum == 1 && cTbBaseT1.Maximum == 999 && cTbBaseT1.Value == 5 &&
                   cTbBaseT2.Minimum == 1 && cTbBaseT2.Maximum == 999 && cTbBaseT2.Value == 5 &&
                   cTbMax.Minimum == 0 && cTbMax.Maximum == 999 && cTbMax.Value == 0 &&
                   cTbDiff.Items.Count == 3 && cTbDiff.SelectedIndex == 1 && !cFastRep.Checked,
                "TankBattleMode / BaseTanksT1&T2(1..999) / MaxTanks(0..999) / Difficulty(0..2) / FastVehicleRepair defaults mismatch");
            Assert(cTbSpg.Checked && cTbRecon.Checked && cTbLight.Checked && cTbMed.Checked && cTbHeavy.Checked,
                "All 5 Tank Battle vehicle-type checkboxes must default to checked (true)");
            Assert(!cTbSpg.Enabled && !cTbRecon.Enabled && !cTbLight.Enabled && !cTbMed.Enabled && !cTbHeavy.Enabled,
                "All 5 Tank Battle vehicle-type checkboxes must start disabled while Tank Battle is OFF");
            Assert(btnModeNormal != null && btnModeZombie != null && btnModeTankBattle != null &&
                   zombieSubCard != null && tankBattleSubCard != null && tbTypesBar != null,
                "Missing equal special mode pills, twin sub-cards, or tbTypesBar");
            Assert(btnModeNormal.Size == btnModeZombie.Size && btnModeZombie.Size == btnModeTankBattle.Size,
                "3-way mode pills must have strictly identical sizes");
            Assert(zombieSubCard.Size == tankBattleSubCard.Size && zombieSubCard.Top == tankBattleSubCard.Top,
                "Zombie & Tank Battle twin sub-cards MUST have strictly equal size and vertical alignment: " +
                zombieSubCard.Bounds + " vs " + tankBattleSubCard.Bounds);

            // Verify equal 3-way mode switching, asymmetric T1/T2 banner, mutual exclusivity, and >=1 vehicle type enforcement
            btnModeTankBattle.PerformClick();
            Application.DoEvents();
            Assert(cTbMode.Checked && cZombieTeam.SelectedIndex == 0 && cFastRep.Checked &&
                   cTbBaseT1.Enabled && cTbBaseT2.Enabled && cTbMax.Enabled &&
                   cTbSpg.Enabled && cTbRecon.Enabled && cTbLight.Enabled && cTbMed.Enabled && cTbHeavy.Enabled,
                "btnModeTankBattle failed to enable TankBattleMode, T1/T2 counts, and 5 vehicle-type checkboxes cleanly");
            Assert(zombieBannerLbl.Text.Contains("5v5") && zombieBannerLbl.Text.Contains("∞"),
                "Tank Battle banner missing 5v5 / unlimited(∞): " + zombieBannerLbl.Text);
            cTbBaseT1.Value = 8;
            cTbBaseT2.Value = 3;
            Application.DoEvents();
            Assert(zombieBannerLbl.Text.Contains("8v3"),
                "Tank Battle banner did not live-update to asymmetric 8v3: " + zombieBannerLbl.Text);
            cTbBaseT1.Value = 5;
            cTbBaseT2.Value = 5;
            Application.DoEvents();
            // Uncheck 4 of 5 -> allowed; attempt to uncheck the 5th (last remaining) -> MUST auto-revert to checked!
            cTbSpg.Checked = false;
            cTbRecon.Checked = false;
            cTbLight.Checked = false;
            cTbMed.Checked = false;
            Application.DoEvents();
            Assert(!cTbSpg.Checked && !cTbRecon.Checked && !cTbLight.Checked && !cTbMed.Checked && cTbHeavy.Checked,
                "Unchecking 4 of 5 Tank Battle types should leave the 5th (Heavy) checked");
            cTbHeavy.Checked = false;
            Application.DoEvents();
            Assert(cTbHeavy.Checked == true,
                "Unchecking the LAST remaining Tank Battle vehicle type MUST be blocked (>= 1 required)!");
            // Restore all 5 checked for subsequent default assertions
            cTbSpg.Checked = true; cTbRecon.Checked = true; cTbLight.Checked = true; cTbMed.Checked = true;
            Application.DoEvents();
            btnModeZombie.PerformClick();
            Application.DoEvents();
            Assert(!cTbMode.Checked && cZombieTeam.SelectedIndex == 1 && !cTbBaseT1.Enabled && !cTbBaseT2.Enabled && !cTbMax.Enabled && !cTbHeavy.Enabled,
                "btnModeZombie failed to switch exclusively to Zombie Mod");
            btnModeNormal.PerformClick();
            Application.DoEvents();
            Assert(!cTbMode.Checked && cZombieTeam.SelectedIndex == 0,
                "btnModeNormal failed to restore Normal mode");
            cFastRep.Checked = false;
            Application.DoEvents();

            // Verify Unlimited Bot Count (Item 5: 255 cap removed, Friendly/Enemy 0..9999 independent)
            var cFriendly = (NumericUpDown)controls["Friendly"];
            var cEnemy = (NumericUpDown)controls["Enemy"];
            var botTotalLbl = (Label)f.GetField("botTotalLbl", flags).GetValue(p);
            Assert(cFriendly.Minimum == 0 && cFriendly.Maximum == 9999 && cEnemy.Minimum == 0 && cEnemy.Maximum == 9999,
                "Friendly/Enemy bot count must allow 0..9999 (uncapped)");
            cFriendly.Value = 400;
            cEnemy.Value = 400;
            Application.DoEvents();
            Assert(cFriendly.Value == 400 && cEnemy.Value == 400,
                "Friendly=400 + Enemy=400 must NOT clamp to 255!");
            Assert(botTotalLbl.Text.Contains("800") && !botTotalLbl.Text.Contains("/ 255"),
                "botTotalLbl must show uncapped 800 without '/ 255': " + botTotalLbl.Text);
            cFriendly.Value = 25;
            cEnemy.Value = 25;
            Application.DoEvents();

            var cArmorBalance = (CheckBox)controls["ArmorBalance"];
            var cBalanceScore = (NumericUpDown)controls["BalanceScore"];
            Assert(cArmorBalance.Checked == true, "ArmorBalance default must be true");
            Assert(cBalanceScore.Minimum == 3 && cBalanceScore.Maximum == 12 && cBalanceScore.Value == 6 && cBalanceScore.Increment == 1,
                "BalanceScore bounds/default mismatch");

            var cCmdMaxStrikes = (NumericUpDown)controls["CmdMaxStrikes"];
            Assert(cCmdMaxStrikes.Minimum == 1 && cCmdMaxStrikes.Maximum == 50 && cCmdMaxStrikes.Value == 5 && cCmdMaxStrikes.Increment == 1,
                "CmdMaxStrikes bounds/default mismatch (expected 1..50 default 5 inc 1)");

            // 2b. Verify Performance tab controls & defaults (Tab 5)
            var cPerfProfile = (ComboBox)controls["PerfProfile"];
            var cScreenPct = (NumericUpDown)controls["PerfScreenPct"];
            var cMapIconCull = (CheckBox)controls["PerfMapIconCull"];
            var cFarMarkerCull = (CheckBox)controls["PerfFarMarkerCull"];
            Assert(cScreenPct.Minimum == 50 && cScreenPct.Maximum == 100 && cScreenPct.Value == 100 && cScreenPct.Increment == 5,
                "PerfScreenPct bounds/default mismatch");
            Assert(screenPctBar.Minimum == 50 && screenPctBar.Maximum == 100 && screenPctBar.Value == 100,
                "PerfScreenPct TrackBar mismatch");
            Assert(screenPctValLbl.Text.Contains("100%"), "PerfScreenPct live label default mismatch: " + screenPctValLbl.Text);
            Assert(cMapIconCull.Checked == true, "PerfMapIconCull default must be true (1)");
            Assert(cFarMarkerCull.Checked == false, "PerfFarMarkerCull default must be false (0)");
            Assert(chkUe4ssDebug.Enabled == true && chkUe4ssDebug.Checked == false,
                "UE4SS Debug checkbox must be enabled and unchecked for default perf UE4SS-settings.ini");

            // 2c. Verify Match Infantry & Timers controls (Tab 1) including Round 3 DefRearGrDist + AllowBombTankDestroyGR
            var cDifficulty = (NumericUpDown)controls["Difficulty"];
            var cBotFireRate = (NumericUpDown)controls["BotFireRate"];
            var cAutoBurst = (ComboBox)controls["AutoBurstInterval"];
            var cBotHealth = (NumericUpDown)controls["BotHealth"];
            var cBotAmmo = (ComboBox)controls["BotAmmo"];
            var cAtAmmo = (ComboBox)controls["AtAmmo"];
            Assert(cBotFireRate.Minimum == 25 && cBotFireRate.Maximum == 300 && cBotFireRate.Value == 100 && cBotFireRate.Increment == 25,
                "BotFireRate NumericUpDown bounds/default mismatch");
            Assert(fireRateBar.Minimum == 25 && fireRateBar.Maximum == 300 && fireRateBar.Value == 100 &&
                   fireRateBar.TickFrequency == 25 && fireRateBar.SmallChange == 25 && fireRateBar.LargeChange == 25,
                "BotFireRate TrackBar bounds/ticks/default mismatch");
            Assert(cAutoBurst.Items.Count == 11 && cAutoBurst.SelectedIndex == 4,
                "AutoBurstInterval must have 11 items (0..10) default 4");
            Assert(cBotFireRate.Top > cDifficulty.Bottom && cAutoBurst.Top > fireRateBar.Bottom && cBotHealth.Top > cAutoBurst.Bottom,
                "BotFireRate and AutoBurstInterval must sit cleanly between Difficulty and BotHealth");
            fireRateBar.Value = 175;
            Application.DoEvents();
            Assert(cBotFireRate.Value == 175, "BotFireRate TrackBar -> NumericUpDown sync failed");
            cBotFireRate.Value = 225;
            Application.DoEvents();
            Assert(fireRateBar.Value == 225, "BotFireRate NumericUpDown -> TrackBar sync failed");
            var onScroll = typeof(TrackBar).GetMethod("OnScroll", BindingFlags.NonPublic | BindingFlags.Instance);
            Assert(onScroll != null, "Could not reflect TrackBar.OnScroll");
            fireRateBar.Value = 138;
            onScroll.Invoke(fireRateBar, new object[] { EventArgs.Empty });
            Assert(fireRateBar.Value == 150 && cBotFireRate.Value == 150, "BotFireRate scroll snap (138->150) failed");
            fireRateBar.Value = 137;
            onScroll.Invoke(fireRateBar, new object[] { EventArgs.Empty });
            Assert(fireRateBar.Value == 125 && cBotFireRate.Value == 125, "BotFireRate scroll snap (137->125) failed");
            cBotFireRate.Value = 100;
            Application.DoEvents();
            Assert(fireRateBar.Value == 100, "BotFireRate restore to 100 failed");

            Assert(cBotHealth.Top == 277, "BotHealth expected at y=277, got " + cBotHealth.Top);
            Assert(cBotAmmo.Items.Count == 3 && cBotAmmo.SelectedIndex == 1, "BotAmmo mismatch");
            Assert(cAtAmmo.Items.Count == 3 && cAtAmmo.SelectedIndex == 1, "AtAmmo mismatch");
            var cForbidAiAt = (CheckBox)controls["ForbidAiAtWeapons"];
            Assert(cForbidAiAt.Checked == false, "ForbidAiAtWeapons default must be false");
            Assert(cAtAmmo.Enabled == true, "AtAmmo must be enabled when ForbidAiAtWeapons is unchecked");
            cForbidAiAt.Checked = true;
            Application.DoEvents();
            Assert(cAtAmmo.Enabled == false, "AtAmmo must disable when ForbidAiAtWeapons is checked");
            cForbidAiAt.Checked = false;
            Application.DoEvents();
            Assert(cAtAmmo.Enabled == true, "AtAmmo must re-enable when ForbidAiAtWeapons is unchecked");

            var cWarfare = (NumericUpDown)controls["Warfare"];
            var cOffensive = (NumericUpDown)controls["Offensive"];
            var cSkirmish = (NumericUpDown)controls["Skirmish"];
            var cCapture = (NumericUpDown)controls["Capture"];
            var cBotRespawn = (NumericUpDown)controls["BotRespawn"];
            var cOffFlankGR = (CheckBox)controls["OffFlankGR"];
            var cOffFlankGRSec = (NumericUpDown)controls["OffFlankGRSec"];
            var cDefSpGrRespawn = (CheckBox)controls["DefSpGrRespawn"];
            var cDefSpGrRespawnSec = (NumericUpDown)controls["DefSpGrRespawnSec"];
            var cDefRearGrDist = (NumericUpDown)controls["DefRearGrDist"];
            var cAllowBombTankDestroyGR = (CheckBox)controls["AllowBombTankDestroyGR"];
            Assert(cWarfare.Minimum == 0 && cWarfare.Maximum == 360 && cWarfare.Value == 0 && cWarfare.Increment == 5, "Warfare mismatch");
            Assert(cOffensive.Minimum == 0 && cOffensive.Maximum == 180 && cOffensive.Value == 0 && cOffensive.Increment == 5, "Offensive mismatch");
            Assert(cSkirmish.Minimum == 0 && cSkirmish.Maximum == 180 && cSkirmish.Value == 0 && cSkirmish.Increment == 5, "Skirmish mismatch");
            Assert(cCapture.Minimum == 0 && cCapture.Maximum == 900 && cCapture.Value == 0 && cCapture.Increment == 5, "Capture mismatch");
            Assert(cBotRespawn.Minimum == 1 && cBotRespawn.Maximum == 60 && cBotRespawn.Value == 5 && cBotRespawn.Increment == 1, "BotRespawn mismatch");
            Assert(cOffFlankGR.Checked == true && cOffFlankGRSec.Minimum == 30 && cOffFlankGRSec.Maximum == 900 && cOffFlankGRSec.Value == 300 && cOffFlankGRSec.Increment == 15,
                "OffFlankGR/Sec mismatch");
            cOffFlankGR.Checked = false; Application.DoEvents(); Assert(!cOffFlankGRSec.Enabled, "OffFlankGRSec disable failed");
            cOffFlankGR.Checked = true; Application.DoEvents(); Assert(cOffFlankGRSec.Enabled, "OffFlankGRSec enable failed");

            Assert(cDefSpGrRespawn.Checked == true && cDefSpGrRespawnSec.Minimum == 30 && cDefSpGrRespawnSec.Maximum == 900 && cDefSpGrRespawnSec.Value == 120 && cDefSpGrRespawnSec.Increment == 15,
                "DefSpGrRespawn/Sec mismatch");
            cDefSpGrRespawn.Checked = false; Application.DoEvents(); Assert(!cDefSpGrRespawnSec.Enabled, "DefSpGrRespawnSec disable failed");
            cDefSpGrRespawn.Checked = true; Application.DoEvents(); Assert(cDefSpGrRespawnSec.Enabled, "DefSpGrRespawnSec enable failed");

            Assert(cDefRearGrDist.Minimum == 30 && cDefRearGrDist.Maximum == 300 && cDefRearGrDist.Value == 100 && cDefRearGrDist.Increment == 10,
                "DefRearGrDist bounds/default mismatch (expected 30..300 default 100 inc 10)");
            Assert(cDefRearGrDist.Top > cDefSpGrRespawnSec.Bottom && cAllowBombTankDestroyGR.Top > cDefRearGrDist.Bottom,
                "DefRearGrDist must sit cleanly between DefSpGrRespawnSec and AllowBombTankDestroyGR");
            Assert(cAllowBombTankDestroyGR.Checked == true, "AllowBombTankDestroyGR default must be true");

            // 2d. Verify Player controls (Tab 3) including Round 3 FreeTeamSwitch, InstantFreeBuild, FreeSatchelPlace
            var cPlayerTankGod = (CheckBox)controls["PlayerTankGod"];
            var cTankAmmo = (ComboBox)controls["TankAmmo"];
            var cFreeTeamSwitch = (CheckBox)controls["FreeTeamSwitch"];
            var cInstantFreeBuild = (CheckBox)controls["InstantFreeBuild"];
            var cFreeSatchelPlace = (CheckBox)controls["FreeSatchelPlace"];
            var cFreeRoles = (CheckBox)controls["FreeRoles"];
            var cKeepOP = (CheckBox)controls["KeepOP"];
            Assert(cPlayerTankGod.Checked == false, "PlayerTankGod default must be false (0)");
            Assert(cTankAmmo.Items.Count == 3 && cTankAmmo.SelectedIndex == 0, "TankAmmo mismatch");
            Assert(cFreeTeamSwitch.Checked == true, "FreeTeamSwitch default must be true (1)");
            Assert(cInstantFreeBuild.Checked == true, "InstantFreeBuild default must be true (1)");
            Assert(cFreeSatchelPlace.Checked == true, "FreeSatchelPlace default must be true (1)");
            Assert(cFreeTeamSwitch.Top > cFreeRoles.Bottom && cInstantFreeBuild.Top > cFreeTeamSwitch.Bottom &&
                   cFreeSatchelPlace.Top > cInstantFreeBuild.Bottom && cKeepOP.Top > cFreeSatchelPlace.Bottom,
                "Round 3 Player checkboxes must stack cleanly between FreeRoles and KeepOP");
            var cMapInf = (CheckBox)controls["MapEnemyInfantry"];
            var cMapVeh = (CheckBox)controls["MapEnemyVehicles"];
            var cMapSpawns = (CheckBox)controls["MapEnemySpawns"];
            Assert(cMapInf.Checked == true && cMapVeh.Checked == true && cMapSpawns.Checked == true,
                "MapEnemy* defaults must be true (1)");

            // 3. Verify 8 tabs (RowCount == 1) & zero overlap / overflow inside ALL 8 tab pages
            Assert(tabs.TabCount == 8, "Expected 8 tabs total, got " + tabs.TabCount);
            Assert(tabs.RowCount == 1, "Expected tabs.RowCount == 1 in default zh-CN, got " + tabs.RowCount);

            // Tab 0: Quick Play (3 cards: Left Map, Right Top Factions, Right Bottom Special Modes w/ equal twin sub-cards)
            var quickTab = tabs.TabPages[0];
            tabs.SelectedIndex = 0;
            Application.DoEvents();
            int quickCards = 0;
            Panel quickLeftCard = null;
            Panel quickRightCard = null;
            Panel quickModesCard = null;
            foreach (Control c in quickTab.Controls) {
                if (c is Panel) {
                    CheckCardLayout((Panel)c, "QuickCard#" + quickCards);
                    if (quickCards == 0) quickLeftCard = (Panel)c;
                    if (quickCards == 1) quickRightCard = (Panel)c;
                    if (quickCards == 2) quickModesCard = (Panel)c;
                    quickCards++;
                }
            }
            Assert(quickCards == 3 && quickLeftCard != null && quickRightCard != null && quickModesCard != null,
                "Expected 3 cards in Quick tab (Map + Factions + SpecialModes), got " + quickCards);
            Assert(quickLeftCard.Width == 386 && quickLeftCard.Height == 464, "Expected hdrQuickMap 386x464, got " + quickLeftCard.Size);
            Assert(quickRightCard.Width == 474 && quickRightCard.Height == 174, "Expected hdrQuickFactions 474x174, got " + quickRightCard.Size);
            Assert(quickModesCard.Width == 474 && quickModesCard.Height == 282, "Expected hdrSpecialModes 474x282, got " + quickModesCard.Size);
            Assert(quickLeftCard.Bottom == quickModesCard.Bottom, "Quick Left and Right Bottom cards must align flush at bottom");
            CheckSubCardLayout(zombieSubCard, "ZombieSubCard");
            CheckSubCardLayout(tankBattleSubCard, "TankBattleSubCard");

            // Tab 1: Match & Infantry
            var matchTab = tabs.TabPages[1];
            tabs.SelectedIndex = 1;
            Application.DoEvents();
            int matchCards = 0;
            Panel infantryCard = null;
            Panel timerCard = null;
            foreach (Control c in matchTab.Controls) {
                if (c is Panel) {
                    CheckCardLayout((Panel)c, "MatchCard#" + matchCards);
                    if (matchCards == 0) infantryCard = (Panel)c;
                    if (matchCards == 1) timerCard = (Panel)c;
                    matchCards++;
                }
            }
            Assert(matchCards == 2 && infantryCard != null && timerCard != null, "Expected 2 cards in Match tab");
            Assert(infantryCard.Width == 424 && infantryCard.Height == 452, "Expected hdrInfantry 424x452");
            Assert(timerCard.Width == 424 && timerCard.Height == 452, "Expected hdrTimers 424x452");

            // Tab 2: Armor & AI Cmd
            var armorTab = tabs.TabPages[2];
            tabs.SelectedIndex = 2;
            Application.DoEvents();
            int cardIdx = 0;
            Panel armorLeftCard = null;
            Panel aiCmdCard = null;
            foreach (Control c in armorTab.Controls) {
                if (c is Panel) {
                    CheckCardLayout((Panel)c, "ArmorCard#" + cardIdx);
                    if (cardIdx == 0) armorLeftCard = (Panel)c;
                    if (cardIdx == 1) aiCmdCard = (Panel)c;
                    cardIdx++;
                }
            }
            Assert(cardIdx == 2 && armorLeftCard != null && aiCmdCard != null, "Expected 2 cards in Armor tab");

            // Tab 3: Player & Map Intel
            var playerTab = tabs.TabPages[3];
            tabs.SelectedIndex = 3;
            Application.DoEvents();
            int playerCards = 0;
            Panel playerLeftCard = null;
            Panel mapIntelCard = null;
            foreach (Control c in playerTab.Controls) {
                if (c is Panel) {
                    CheckCardLayout((Panel)c, "PlayerCard#" + playerCards);
                    if (playerCards == 0) playerLeftCard = (Panel)c;
                    if (playerCards == 1) mapIntelCard = (Panel)c;
                    playerCards++;
                }
            }
            Assert(playerCards == 2 && playerLeftCard != null && mapIntelCard != null, "Expected 2 cards in Player tab");
            Assert(playerLeftCard.Width == 424 && playerLeftCard.Height == 452, "Expected hdrPlayer 424x452");
            Assert(playerLeftCard.Height - cKeepOP.Bottom >= 25, "Expected >=25px bottom margin in hdrPlayer, got " + (playerLeftCard.Height - cKeepOP.Bottom));

            // Tab 4: Uniforms
            var uniformTab = tabs.TabPages[4];
            tabs.SelectedIndex = 4;
            Application.DoEvents();
            int uniformCards = 0;
            foreach (Control c in uniformTab.Controls) {
                if (c is Panel) CheckCardLayout((Panel)c, "UniformCard#" + (uniformCards++));
            }
            Assert(uniformCards == 3, "Expected 3 cards in Uniform tab");

            // Tab 5: Performance
            var perfTab = tabs.TabPages[5];
            tabs.SelectedIndex = 5;
            Application.DoEvents();
            int perfCards = 0;
            foreach (Control c in perfTab.Controls) {
                if (c is Panel) CheckCardLayout((Panel)c, "PerfCard#" + (perfCards++));
            }
            Assert(perfCards == 3, "Expected 3 cards in Performance tab");

            // Tab 6: Spawner
            var spawnTab = tabs.TabPages[6];
            tabs.SelectedIndex = 6;
            Application.DoEvents();
            int spawnCards = 0;
            foreach (Control c in spawnTab.Controls) {
                if (c is Panel) CheckCardLayout((Panel)c, "SpawnCard#" + (spawnCards++));
            }
            Assert(spawnCards == 2, "Expected 2 cards in Spawner tab");

            // Tab 7: Scoreboard
            var scoreTabPage = tabs.TabPages[7];
            tabs.SelectedIndex = 7;
            Application.DoEvents();
            var scoreChildren = new List<Control>();
            foreach (Control sc in scoreTabPage.Controls) {
                Assert(sc.Left >= 4 && sc.Top >= 4 && sc.Right <= scoreTabPage.ClientSize.Width - 4 && sc.Bottom <= scoreTabPage.ClientSize.Height - 4,
                    "ScoreTab control out of bounds: " + sc.GetType().Name + " " + sc.Bounds);
                scoreChildren.Add(sc);
            }
            for (int si = 0; si < scoreChildren.Count; si++) {
                for (int sj = si + 1; sj < scoreChildren.Count; sj++) {
                    Assert(!scoreChildren[si].Bounds.IntersectsWith(scoreChildren[sj].Bounds),
                        "OVERLAP in ScoreTab: " + scoreChildren[si].Bounds + " vs " + scoreChildren[sj].Bounds);
                }
            }

            // 4. Verify all 8 languages: tabs.RowCount == 1, localization coverage, translations, 0 overlap & 0 text clipping across cards
            var tMethod = f.GetMethod("T", flags);
            string[] reqLocKeys = {
                "tabQuick", "hdrQuickMap", "hdrQuickFactions", "hdrSpecialModes",
                "modeBtnNormal", "modeBtnZombie", "modeBtnTankBattle",
                "cardZombieTitle", "cardTankBattleTitle", "modeStateOn", "modeStateOff",
                "zombieTagShort", "tankBattleTagShort",
                "tbDiffItems", "tbDiffShortItems", "tipTbDifficulty",
                "lblTbBaseTanks", "lblTbT1", "lblTbT2", "tipTbBaseTanks", "lblTbMaxTanks", "tipTbMaxTanks", "tbMaxInfText",
                "lblTbTypes", "lblTbTypeSpg", "lblTbTypeRecon", "lblTbTypeLight", "lblTbTypeMedium", "lblTbTypeHeavy", "tipTbTypes", "fbTbNeedOneType",
                "lblQuickLaunchEn", "tipQuickLaunchEn",
                "lblSkipIntroMovies", "tipSkipIntroMovies",
                "lblQuickMap", "tipQuickMap", "lblQuickMode", "tipQuickMode",
                "lblQuickAttacker", "tipQuickAttacker", "lblQuickWeather", "tipQuickWeather",
                "btnQuickLaunch", "tipQuickLaunch", "quickLaunchHint",
                "quickNonOff", "quickAtk1Fmt", "quickAtk2Fmt", "quickNativeFmt", "quickMatchupFmt", "quickCivilTag", "quickLayerFmt",
                "lblFactionTeam1", "lblFactionTeam2", "tipFactionTeam1", "tipFactionTeam2",
                "factionItems", "factionShortItems", "lblFactionPresets",
                "btnFacReset", "btnFacSwap", "btnFacUsRus", "btnFacUkRus", "quickFactionNote",
                "fbQuickTravel", "cmdTravel", "cmdTravelFail",
                "lblBotFireRate", "tipBotFireRate",
                "lblAutoBurst", "autoBurstItems", "tipAutoBurst",
                "lblBotAmmo", "botAmmoItems", "tipBotAmmo",
                "lblAtAmmo", "atAmmoItems", "tipAtAmmo",
                "lblForbidAiAt", "tipForbidAiAt",
                "lblWarfare", "lblOffensive", "lblSkirmish", "lblCapture", "lblBotRespawn",
                "lblOffFlankGR", "tipOffFlankGR", "lblOffFlankGRSec", "tipOffFlankGRSec",
                "lblDefSpGrRespawn", "tipDefSpGrRespawn", "lblDefSpGrRespawnSec", "tipDefSpGrRespawnSec",
                "lblDefRearGrDist", "tipDefRearGrDist",
                "lblAllowBombTankDestroyGR", "tipAllowBombTankDestroyGR",
                "tipWarfare", "tipOffensive", "tipSkirmish", "tipCapture", "timerHint",
                "lblSpgEnabled", "tipSpgEnabled", "btnClearTanks", "tipClearTanks", "cmdCleared",
                "lblCmdMaxStrikes", "tipCmdMaxStrikes",
                "lblPlayerTankGod", "tipPlayerTankGod", "lblTankAmmo", "tankAmmoItems", "tipTankAmmo",
                "lblFreeTeamSwitch", "tipFreeTeamSwitch",
                "lblInstantFreeBuild", "tipInstantFreeBuild",
                "lblFreeSatchelPlace", "tipFreeSatchelPlace",
                "lblMapInf", "tipMapInf", "lblMapVeh", "tipMapVeh", "lblMapSpawns", "tipMapSpawns",
                "btnMapAllOn", "btnMapAllOff", "tipMapQuickAll", "mapHint",
                "tipUe4ssDebug", "ue4ssDebugHint",
                "tipHeader", "stNoGameRoot", "fbNoGameRoot", "fbNoLauncher", "msgNoGameRoot", "msgNoLauncher"
            };
            var seenQuickTab = new HashSet<string>();
            var seenDefRear = new HashSet<string>();
            var seenAllowBomb = new HashSet<string>();
            var seenFreeTeam = new HashSet<string>();
            var seenFreeBuild = new HashSet<string>();
            var seenFreeSatchel = new HashSet<string>();
            var seenTravel = new HashSet<string>();
            var seenTravelFail = new HashSet<string>();
            var seenCivilTag = new HashSet<string>();
            var seenStNoGameRoot = new HashSet<string>();
            var seenFbNoGameRoot = new HashSet<string>();
            var seenFbNoLauncher = new HashSet<string>();
            var seenMsgNoGameRoot = new HashSet<string>();
            var seenMsgNoLauncher = new HashSet<string>();
            int comboUsableW = cBotAmmo.Width - SystemInformation.VerticalScrollBarWidth - 8;
            int tankAmmoUsableW = cTankAmmo.Width - SystemInformation.VerticalScrollBarWidth - 8;
            int burstComboUsableW = cAutoBurst.Width - SystemInformation.VerticalScrollBarWidth - 8;
            int quickComboUsableW = cbQuickMap.Width - SystemInformation.VerticalScrollBarWidth - 8;
            int facComboUsableW = cFacT1.Width - SystemInformation.VerticalScrollBarWidth - 8;
            int subComboUsableW = cZombieTeam.Width - SystemInformation.VerticalScrollBarWidth - 8;

            for (int li = 0; li < langBox.Items.Count; li++) {
                langBox.SelectedIndex = li;
                Application.DoEvents();
                Assert(tabs.RowCount == 1, "tabs wrapped to " + tabs.RowCount + " rows in langIdx=" + li);
                Assert(cFacT1.Items.Count == 7 && cFacT2.Items.Count == 7, "Faction dropdown count != 7 for langIdx=" + li);
                Assert(cbQuickMap.Items.Count == 15, "cbQuickMap count != 15 for langIdx=" + li);
                Assert(cAutoBurst.Items.Count == 11, "AutoBurstInterval count != 11 for langIdx=" + li);
                Assert(cBotAmmo.Items.Count == 3 && cAtAmmo.Items.Count == 3 && cTankAmmo.Items.Count == 3,
                    "Ammo combo count != 3 for langIdx=" + li);
                Assert(cTier.Items.Count == 7 && mode.Items.Count == 5, "TankTier/spawnMode count mismatch for langIdx=" + li);
                Assert(screenPctValLbl.Text.Contains("100%"), "screenPctValLbl missing 100% for langIdx=" + li);
                foreach (string lk in reqLocKeys) {
                    string val = (string)tMethod.Invoke(p, new object[] { lk });
                    Assert(!string.IsNullOrEmpty(val) && val != lk, "Missing localization for " + lk + " langIdx=" + li);
                }

                // Translations for CLEARED, TRAVEL, TRAVELING, TRAVEL_FAIL
                string clearedReply = (string)translateMethod.Invoke(p, new object[] { "CLEARED 3" });
                Assert(clearedReply.StartsWith((string)tMethod.Invoke(p, new object[] { "cmdCleared" })) && clearedReply.Contains("3"),
                    "translate('CLEARED 3') mismatch langIdx=" + li);
                string travelReply = (string)translateMethod.Invoke(p, new object[] { "TRAVEL foy_warfare" });
                string travelPrefix = (string)tMethod.Invoke(p, new object[] { "cmdTravel" });
                Assert(travelReply.StartsWith(travelPrefix) && travelReply.Contains("foy_warfare"),
                    "translate('TRAVEL foy_warfare') mismatch langIdx=" + li + ": " + travelReply);
                string travelingReply = (string)translateMethod.Invoke(p, new object[] { "TRAVELING carentan_warfare" });
                Assert(travelingReply.StartsWith(travelPrefix) && travelingReply.Contains("carentan_warfare"),
                    "translate('TRAVELING ...') mismatch langIdx=" + li);
                string travelFailReply = (string)translateMethod.Invoke(p, new object[] { "TRAVEL_FAIL" });
                string travelFailPrefix = (string)tMethod.Invoke(p, new object[] { "cmdTravelFail" });
                Assert(travelFailReply == travelFailPrefix, "translate('TRAVEL_FAIL') mismatch langIdx=" + li);
                string badMapReply = (string)translateMethod.Invoke(p, new object[] { "BAD_MAP" });
                Assert(badMapReply == travelFailPrefix, "translate('BAD_MAP') mismatch langIdx=" + li);

                // Round 3 Req 1a & Req 1b tooltip content sanity
                string tipDefRear = (string)tMethod.Invoke(p, new object[] { "tipDefRearGrDist" });
                Assert(tipDefRear.Contains("30") && tipDefRear.Contains("300") && tipDefRear.Contains("100"),
                    "tipDefRearGrDist missing 30/300/100 in langIdx=" + li);
                string tipAllowGr = (string)tMethod.Invoke(p, new object[] { "tipAllowBombTankDestroyGR" });
                Assert(tipAllowGr.Length >= 80, "tipAllowBombTankDestroyGR unexpectedly short in langIdx=" + li);

                string ueTip = (string)tMethod.Invoke(p, new object[] { "tipUe4ssDebug" });
                Assert(ueTip.Contains("Alt+Z") && ueTip.Contains("OpenGL") && ueTip.Contains("UE4SS.log") && ueTip.Contains("HLLBotFix.log"),
                    "tipUe4ssDebug missing required notes langIdx=" + li);
                Size ueHintSz = TextRenderer.MeasureText(ue4ssDebugHintLbl.Text, ue4ssDebugHintLbl.Font,
                    new Size(ue4ssDebugHintLbl.Width, int.MaxValue), TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                Assert(ueHintSz.Height <= ue4ssDebugHintLbl.Height,
                    "ue4ssDebugHintLbl clipped in langIdx=" + li);

                seenQuickTab.Add((string)tMethod.Invoke(p, new object[] { "tabQuick" }));
                seenDefRear.Add((string)tMethod.Invoke(p, new object[] { "lblDefRearGrDist" }));
                seenAllowBomb.Add((string)tMethod.Invoke(p, new object[] { "lblAllowBombTankDestroyGR" }));
                seenFreeTeam.Add((string)tMethod.Invoke(p, new object[] { "lblFreeTeamSwitch" }));
                seenFreeBuild.Add((string)tMethod.Invoke(p, new object[] { "lblInstantFreeBuild" }));
                seenFreeSatchel.Add((string)tMethod.Invoke(p, new object[] { "lblFreeSatchelPlace" }));
                seenTravel.Add(travelPrefix);
                seenTravelFail.Add(travelFailPrefix);
                seenCivilTag.Add((string)tMethod.Invoke(p, new object[] { "quickCivilTag" }));
                string tipHdr = (string)tMethod.Invoke(p, new object[] { "tipHeader" });
                Assert(tipHdr.Contains("HLL.exe") && tipHdr.Contains("HLLEpicGamesStore.exe"),
                    "tipHeader must document both HLL.exe and HLLEpicGamesStore.exe in langIdx=" + li);
                seenStNoGameRoot.Add((string)tMethod.Invoke(p, new object[] { "stNoGameRoot" }));
                seenFbNoGameRoot.Add((string)tMethod.Invoke(p, new object[] { "fbNoGameRoot" }));
                seenFbNoLauncher.Add((string)tMethod.Invoke(p, new object[] { "fbNoLauncher" }));
                seenMsgNoGameRoot.Add((string)tMethod.Invoke(p, new object[] { "msgNoGameRoot" }));
                seenMsgNoLauncher.Add((string)tMethod.Invoke(p, new object[] { "msgNoLauncher" }));

                // Check Quick Play Left, Right Factions, Right Special Modes & both equal twin sub-cards across all 8 languages
                CheckCardLayout(quickLeftCard, "QuickLeftCard_lang" + li);
                CheckCardLayout(quickRightCard, "QuickRightCard_lang" + li);
                CheckCardLayout(quickModesCard, "QuickModesCard_lang" + li);
                CheckSubCardLayout(zombieSubCard, "ZombieSubCard_lang" + li);
                CheckSubCardLayout(tankBattleSubCard, "TankBattleSubCard_lang" + li);
                foreach (Control qc in quickLeftCard.Controls) {
                    if (qc is CheckBox) {
                        Size m = TextRenderer.MeasureText(qc.Text, qc.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= qc.Width - 22,
                            "CheckBox clipped in hdrQuickMap langIdx=" + li + " text='" + qc.Text + "' measuredW=" + m.Width + " usableW=" + (qc.Width - 22));
                    } else if (qc is Button) {
                        Size m = TextRenderer.MeasureText(qc.Text, qc.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= qc.Width - 12,
                            "Button clipped in hdrQuickMap langIdx=" + li + " text='" + qc.Text + "' measuredW=" + m.Width + " usableW=" + (qc.Width - 12));
                    } else if (qc is Label && qc.Text != "?" && qc != quickLayerPreviewLbl && qc.Width >= 100) {
                        Size m = TextRenderer.MeasureText(qc.Text, qc.Font, new Size(qc.Width, int.MaxValue),
                            TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                        Assert(m.Height <= qc.Height + 2,
                            "Label clipped in hdrQuickMap langIdx=" + li + " text='" + qc.Text + "' measuredH=" + m.Height + " boxH=" + qc.Height);
                    }
                }
                foreach (Control qr in quickRightCard.Controls) {
                    if (qr is Button) {
                        Size m = TextRenderer.MeasureText(qr.Text, qr.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= qr.Width - 8,
                            "Button clipped in hdrQuickFactions langIdx=" + li + " text='" + qr.Text + "' measuredW=" + m.Width + " usableW=" + (qr.Width - 8));
                    } else if (qr is Label && qr.Text != "?" && qr.Width >= 150) {
                        var qlbl = (Label)qr;
                        int padW = qlbl.Padding.Horizontal + (qlbl.BorderStyle == BorderStyle.FixedSingle ? 6 : 0);
                        Size m = TextRenderer.MeasureText(qlbl.Text, qlbl.Font, new Size(qlbl.Width - padW, int.MaxValue),
                            TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                        Assert(m.Height <= qlbl.Height + 2,
                            "Label clipped in hdrQuickFactions langIdx=" + li + " text='" + qlbl.Text.Substring(0, Math.Min(35, qlbl.Text.Length)) +
                            "' measuredH=" + m.Height + " boxH=" + qlbl.Height);
                    }
                }
                foreach (Control qm in quickModesCard.Controls) {
                    if (qm is Button) {
                        Size m = TextRenderer.MeasureText(qm.Text, qm.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= qm.Width - 8,
                            "Mode pill button clipped in hdrSpecialModes langIdx=" + li + " text='" + qm.Text + "' measuredW=" + m.Width + " usableW=" + (qm.Width - 8));
                    } else if (qm is CheckBox) {
                        Size m = TextRenderer.MeasureText(qm.Text, qm.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= qm.Width - 22,
                            "CheckBox clipped in hdrSpecialModes langIdx=" + li + " text='" + qm.Text + "' measuredW=" + m.Width + " usableW=" + (qm.Width - 22));
                    }
                }
                // Check tbTypesBar 5 vehicle-class checkboxes & label (zero overlap, zero clipping across all 8 languages)
                {
                    var barChildren = new List<Control>();
                    foreach (Control bc in tbTypesBar.Controls) {
                        Assert(bc.Left >= 2 && bc.Top >= 1 && bc.Right <= tbTypesBar.Width - 2 && bc.Bottom <= tbTypesBar.Height - 1,
                            "tbTypesBar control out of bounds langIdx=" + li + " " + bc.GetType().Name + " " + bc.Bounds);
                        if (bc is CheckBox) {
                            Size m = TextRenderer.MeasureText(bc.Text, bc.Font, new Size(int.MaxValue, int.MaxValue),
                                TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                            Assert(m.Width <= bc.Width - 18,
                                "tbTypesBar CheckBox clipped langIdx=" + li + " text='" + bc.Text + "' measuredW=" + m.Width + " usableW=" + (bc.Width - 18));
                        } else if (bc is Label) {
                            Size m = TextRenderer.MeasureText(bc.Text, bc.Font, new Size(int.MaxValue, int.MaxValue),
                                TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                            Assert(m.Width <= bc.Width + 2,
                                "tbTypesBar Label clipped langIdx=" + li + " text='" + bc.Text + "' measuredW=" + m.Width + " boxW=" + bc.Width);
                        }
                        barChildren.Add(bc);
                    }
                    for (int bi = 0; bi < barChildren.Count; bi++) {
                        for (int bj = bi + 1; bj < barChildren.Count; bj++) {
                            Assert(!barChildren[bi].Bounds.IntersectsWith(barChildren[bj].Bounds),
                                "OVERLAP in tbTypesBar langIdx=" + li + ": " + barChildren[bi].Bounds + " vs " + barChildren[bj].Bounds);
                        }
                    }
                }
                foreach (Panel subP in new[] { zombieSubCard, tankBattleSubCard }) {
                    foreach (Control sc in subP.Controls) {
                        if (sc is Label && sc.Text != "?" && sc.Width >= 90) {
                            Size m = TextRenderer.MeasureText(sc.Text, sc.Font, new Size(int.MaxValue, int.MaxValue),
                                TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                            Assert(m.Width <= sc.Width + 2,
                                "SubCard label clipped in langIdx=" + li + " text='" + sc.Text + "' measuredW=" + m.Width + " boxW=" + sc.Width);
                        }
                    }
                }
                foreach (ComboBox scb in new[] { cZombieTeam, cTbDiff }) {
                    foreach (object itemObj in scb.Items) {
                        string itemText = itemObj.ToString();
                        Size sz = TextRenderer.MeasureText(itemText, scb.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(sz.Width <= subComboUsableW,
                            "SpecialMode ComboBox clipped in langIdx=" + li + " text='" + itemText + "' measuredW=" + sz.Width + " usableW=" + subComboUsableW);
                    }
                }
                foreach (ComboBox qcb in new[] { cbQuickMap, cbQuickMode, cbQuickAttacker, cbQuickWeather }) {
                    foreach (object itemObj in qcb.Items) {
                        string itemText = itemObj.ToString();
                        Size sz = TextRenderer.MeasureText(itemText, qcb.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(sz.Width <= quickComboUsableW,
                            "Quick ComboBox item clipped in langIdx=" + li + " text='" + itemText + "' measuredW=" + sz.Width + " usableW=" + quickComboUsableW);
                    }
                }
                foreach (object itemObj in cFacT1.Items) {
                    string itemText = itemObj.ToString();
                    Size sz = TextRenderer.MeasureText(itemText, cFacT1.Font, new Size(int.MaxValue, int.MaxValue),
                        TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                    Assert(sz.Width <= facComboUsableW,
                        "Faction ComboBox item clipped in langIdx=" + li + " text='" + itemText + "' measuredW=" + sz.Width + " usableW=" + facComboUsableW);
                }

                // Check Armor & AI Cmd cards
                CheckCardLayout(armorLeftCard, "ArmorLeftCard_lang" + li);
                CheckCardLayout(aiCmdCard, "AiCmdCard_lang" + li);
                foreach (Control ac in armorLeftCard.Controls) {
                    if (ac is Button) {
                        Size m = TextRenderer.MeasureText(ac.Text, ac.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= ac.Width - 12, "Button clipped in hdrArmor langIdx=" + li + " text='" + ac.Text + "'");
                    } else if (ac is CheckBox) {
                        Size m = TextRenderer.MeasureText(ac.Text, ac.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= ac.Width - 22, "CheckBox clipped in hdrArmor langIdx=" + li + " text='" + ac.Text + "'");
                    } else if (ac is Label && ac.Text != "?" && ac.Width >= 100) {
                        Size m = TextRenderer.MeasureText(ac.Text, ac.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= ac.Width, "Label clipped in hdrArmor langIdx=" + li + " text='" + ac.Text + "'");
                    }
                }

                // Check Player & MapIntel cards (including FreeTeamSwitch, InstantFreeBuild, FreeSatchelPlace)
                CheckCardLayout(playerLeftCard, "PlayerLeftCard_lang" + li);
                CheckCardLayout(mapIntelCard, "MapIntelCard_lang" + li);
                foreach (Control pc in playerLeftCard.Controls) {
                    if (pc is CheckBox) {
                        Size m = TextRenderer.MeasureText(pc.Text, pc.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= pc.Width - 22,
                            "CheckBox clipped in hdrPlayer langIdx=" + li + " text='" + pc.Text + "' measuredW=" + m.Width + " usableW=" + (pc.Width - 22));
                    } else if (pc is Label && pc.Text != "?" && pc.Width >= 100) {
                        Size m = TextRenderer.MeasureText(pc.Text, pc.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= pc.Width, "Label clipped in hdrPlayer langIdx=" + li + " text='" + pc.Text + "'");
                    }
                }
                foreach (object itemObj in cTankAmmo.Items) {
                    string itemText = itemObj.ToString();
                    Size sz = TextRenderer.MeasureText(itemText, cTankAmmo.Font, new Size(int.MaxValue, int.MaxValue),
                        TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                    Assert(sz.Width <= tankAmmoUsableW, "TankAmmo ComboBox clipped in langIdx=" + li + " text='" + itemText + "'");
                }
                foreach (Control mc in mapIntelCard.Controls) {
                    if (mc is Label && mc.Text != "?" && mc.Width >= 200) {
                        Size m = TextRenderer.MeasureText(mc.Text, mc.Font, new Size(mc.Width, int.MaxValue),
                            TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                        Assert(m.Height <= mc.Height, "Label clipped in hdrMap langIdx=" + li);
                    } else if (mc is CheckBox) {
                        Size m = TextRenderer.MeasureText(mc.Text, mc.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= mc.Width - 22, "CheckBox clipped in hdrMap langIdx=" + li + " text='" + mc.Text + "'");
                    } else if (mc is Button) {
                        Size m = TextRenderer.MeasureText(mc.Text, mc.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= mc.Width - 12, "Button clipped in hdrMap langIdx=" + li + " text='" + mc.Text + "'");
                    }
                }

                // Check hdrInfantry & hdrTimers cards (including DefRearGrDist + updated AllowBombTankDestroyGR)
                CheckCardLayout(infantryCard, "MatchInfantryCard_lang" + li);
                foreach (Control ic in infantryCard.Controls) {
                    if (ic is Label && ic.Text != "?") {
                        if (ic.Width >= 200) {
                            Size m = TextRenderer.MeasureText(ic.Text, ic.Font, new Size(ic.Width, int.MaxValue),
                                TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                            Assert(m.Height <= ic.Height, "Label clipped in hdrInfantry langIdx=" + li);
                        } else if (ic.Width >= 100) {
                            Size m = TextRenderer.MeasureText(ic.Text, ic.Font, new Size(int.MaxValue, int.MaxValue),
                                TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                            Assert(m.Width <= ic.Width, "Single-line label clipped in hdrInfantry langIdx=" + li + " text='" + ic.Text + "'");
                        }
                    } else if (ic is CheckBox) {
                        Size m = TextRenderer.MeasureText(ic.Text, ic.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= ic.Width - 22, "CheckBox clipped in hdrInfantry langIdx=" + li + " text='" + ic.Text + "'");
                    }
                }
                foreach (object itemObj in cAutoBurst.Items) {
                    Size sz = TextRenderer.MeasureText(itemObj.ToString(), cAutoBurst.Font, new Size(int.MaxValue, int.MaxValue),
                        TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                    Assert(sz.Width <= burstComboUsableW, "AutoBurstInterval clipped in langIdx=" + li);
                }
                foreach (ComboBox ammoCb in new[] { cBotAmmo, cAtAmmo }) {
                    foreach (object itemObj in ammoCb.Items) {
                        Size sz = TextRenderer.MeasureText(itemObj.ToString(), ammoCb.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(sz.Width <= comboUsableW, "Ammo ComboBox clipped in langIdx=" + li);
                    }
                }
                CheckCardLayout(timerCard, "MatchTimerCard_lang" + li);
                foreach (Control tc in timerCard.Controls) {
                    if (tc is Label && tc.Text != "?") {
                        if (tc.Width >= 300) {
                            Size m = TextRenderer.MeasureText(tc.Text, tc.Font, new Size(tc.Width, int.MaxValue),
                                TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                            Assert(m.Height <= tc.Height,
                                "Text clipped in hdrTimers langIdx=" + li + " measuredH=" + m.Height + " boxH=" + tc.Height);
                        } else if (tc.Width >= 100) {
                            Size m = TextRenderer.MeasureText(tc.Text, tc.Font, new Size(int.MaxValue, int.MaxValue),
                                TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                            Assert(m.Width <= tc.Width,
                                "Single-line label clipped in hdrTimers langIdx=" + li + " text='" + tc.Text + "' measuredW=" + m.Width + " boxW=" + tc.Width);
                        }
                    } else if (tc is CheckBox) {
                        Size m = TextRenderer.MeasureText(tc.Text, tc.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(m.Width <= tc.Width - 22,
                            "CheckBox clipped in hdrTimers langIdx=" + li + " text='" + tc.Text + "' measuredW=" + m.Width + " usableW=" + (tc.Width - 22));
                    }
                }
            }
            Assert(seenQuickTab.Count == 8, "Expected 8 distinct tabQuick strings, got " + seenQuickTab.Count);
            Assert(seenDefRear.Count == 8, "Expected 8 distinct lblDefRearGrDist strings, got " + seenDefRear.Count);
            Assert(seenAllowBomb.Count == 8, "Expected 8 distinct lblAllowBombTankDestroyGR strings, got " + seenAllowBomb.Count);
            Assert(seenFreeTeam.Count == 8, "Expected 8 distinct lblFreeTeamSwitch strings, got " + seenFreeTeam.Count);
            Assert(seenFreeBuild.Count == 8, "Expected 8 distinct lblInstantFreeBuild strings, got " + seenFreeBuild.Count);
            Assert(seenFreeSatchel.Count == 8, "Expected 8 distinct lblFreeSatchelPlace strings, got " + seenFreeSatchel.Count);
            Assert(seenTravel.Count == 8, "Expected 8 distinct cmdTravel strings, got " + seenTravel.Count);
            Assert(seenTravelFail.Count == 8, "Expected 8 distinct cmdTravelFail strings, got " + seenTravelFail.Count);
            Assert(seenCivilTag.Count == 8, "Expected 8 distinct quickCivilTag strings, got " + seenCivilTag.Count);
            Assert(seenStNoGameRoot.Count == 8, "Expected 8 distinct stNoGameRoot strings, got " + seenStNoGameRoot.Count);
            Assert(seenFbNoGameRoot.Count == 8, "Expected 8 distinct fbNoGameRoot strings, got " + seenFbNoGameRoot.Count);
            Assert(seenFbNoLauncher.Count == 8, "Expected 8 distinct fbNoLauncher strings, got " + seenFbNoLauncher.Count);
            Assert(seenMsgNoGameRoot.Count == 8, "Expected 8 distinct msgNoGameRoot strings, got " + seenMsgNoGameRoot.Count);
            Assert(seenMsgNoLauncher.Count == 8, "Expected 8 distinct msgNoLauncher strings, got " + seenMsgNoLauncher.Count);

            // 4b. Steam + Epic dual-platform process names, root detection (incl. Chinese path),
            //     ValidateLaunchEnvironment, and 0-clip banner/feedback checks across 8 langs x 4 states
            Assert(FieldPanel.GameProcessNames != null && FieldPanel.GameProcessNames.Length == 2 &&
                   FieldPanel.GameProcessNames[0] == "HLL-Win64-Shipping" &&
                   FieldPanel.GameProcessNames[1] == "HLLEpicGamesStore-Win64-Shipping",
                "GameProcessNames must list Steam and Epic shipping process names");

            string dpBase = Path.Combine(root, "dual_platform");
            string dpEmpty = Path.Combine(dpBase, "empty_root");
            string dpSteam = Path.Combine(dpBase, "steam_root");
            string dpEpicCn = Path.Combine(dpBase, "\u6D4B\u8BD5_Epic\u4E2D\u6587\u76EE\u5F55");
            string dpBoth = Path.Combine(dpBase, "both_root");
            Directory.CreateDirectory(dpEmpty);
            Directory.CreateDirectory(Path.Combine(dpSteam, @"HLL\Binaries\Win64"));
            Directory.CreateDirectory(Path.Combine(dpEpicCn, @"HLL\Binaries\Win64"));
            Directory.CreateDirectory(Path.Combine(dpBoth, @"HLL\Binaries\Win64"));
            File.WriteAllText(Path.Combine(dpSteam, @"HLL\Binaries\Win64\HLL-Win64-Shipping.exe"), "");
            File.WriteAllText(Path.Combine(dpEpicCn, @"HLL\Binaries\Win64\HLLEpicGamesStore-Win64-Shipping.exe"), "");
            File.WriteAllText(Path.Combine(dpBoth, @"HLL\Binaries\Win64\HLL-Win64-Shipping.exe"), "");
            File.WriteAllText(Path.Combine(dpBoth, @"HLL\Binaries\Win64\HLLEpicGamesStore-Win64-Shipping.exe"), "");

            Assert(FieldPanel.DetectGamePlatform(null) == "", "DetectGamePlatform(null) must return empty");
            Assert(FieldPanel.DetectGamePlatform("") == "", "DetectGamePlatform('') must return empty");
            Assert(FieldPanel.DetectGamePlatform(dpEmpty) == "", "DetectGamePlatform(empty) must return empty");
            Assert(FieldPanel.DetectGamePlatform(dpSteam) == "Steam", "DetectGamePlatform(steam) must return Steam");
            Assert(FieldPanel.DetectGamePlatform(dpEpicCn) == "Epic", "DetectGamePlatform(epic CN path) must return Epic");
            Assert(FieldPanel.DetectGamePlatform(dpBoth) == "Steam+Epic", "DetectGamePlatform(both) must return Steam+Epic");

            var gameRootOverrideField = f.GetField("gameRootOverride", flags);
            var updateStandbyBannerMethod = f.GetMethod("UpdateStandbyBannerState", flags);
            var stateLbl = (Label)f.GetField("state", flags).GetValue(p);
            var feedbackLbl = (Label)f.GetField("feedback", flags).GetValue(p);
            var stateNormalCol = (Color)f.GetField("stateNormalColor", BindingFlags.NonPublic | BindingFlags.Static).GetValue(null);
            var stateWarnCol = (Color)f.GetField("stateWarnColor", BindingFlags.NonPublic | BindingFlags.Static).GetValue(null);
            Assert(gameRootOverrideField != null && updateStandbyBannerMethod != null && stateLbl != null && feedbackLbl != null,
                "Missing dual-platform reflection members");

            string outRoot, outLauncher;
            gameRootOverrideField.SetValue(p, dpEmpty);
            Assert(fp.ValidateLaunchEnvironment(out outRoot, out outLauncher) == "noGameRoot", "Expected noGameRoot for empty dir");

            gameRootOverrideField.SetValue(p, dpSteam);
            Assert(fp.ValidateLaunchEnvironment(out outRoot, out outLauncher) == "noLauncher", "Expected noLauncher for Steam dir without exe");
            File.WriteAllText(Path.Combine(dpSteam, "HLLoffline_start.exe"), "");
            Assert(fp.ValidateLaunchEnvironment(out outRoot, out outLauncher) == "" && outRoot == dpSteam &&
                   outLauncher == Path.Combine(dpSteam, "HLLoffline_start.exe"), "Expected valid Steam launch environment");

            gameRootOverrideField.SetValue(p, dpEpicCn);
            Assert(fp.ValidateLaunchEnvironment(out outRoot, out outLauncher) == "noLauncher", "Expected noLauncher for Epic CN dir without exe");
            File.WriteAllText(Path.Combine(dpEpicCn, "HLLoffline_start.exe"), "");
            Assert(fp.ValidateLaunchEnvironment(out outRoot, out outLauncher) == "" && outRoot == dpEpicCn &&
                   outLauncher == Path.Combine(dpEpicCn, "HLLoffline_start.exe"), "Expected valid Epic CN launch environment");

            string[] platRoots = { dpEmpty, dpSteam, dpEpicCn, dpBoth };
            string[] platPrefixes = { "", "[Steam] ", "[Epic] ", "[Steam+Epic] " };
            for (int li = 0; li < langBox.Items.Count; li++) {
                langBox.SelectedIndex = li;
                Application.DoEvents();
                for (int pi = 0; pi < platRoots.Length; pi++) {
                    gameRootOverrideField.SetValue(p, platRoots[pi]);
                    updateStandbyBannerMethod.Invoke(p, new object[] { false });
                    if (pi == 0) {
                        Assert(stateLbl.ForeColor == stateWarnCol && stateLbl.Text == (string)tMethod.Invoke(p, new object[] { "stNoGameRoot" }),
                            "Empty root standby banner must use warn color & stNoGameRoot in langIdx=" + li);
                    } else {
                        Assert(stateLbl.ForeColor == stateNormalCol && stateLbl.Text.StartsWith(platPrefixes[pi]),
                            "Platform standby banner prefix mismatch for " + platPrefixes[pi] + " in langIdx=" + li + ": " + stateLbl.Text);
                    }
                    Size stSz = TextRenderer.MeasureText(stateLbl.Text, stateLbl.Font, new Size(stateLbl.Width, int.MaxValue),
                        TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                    Assert(stSz.Height <= stateLbl.Height,
                        "Standby banner state clipped for platIdx=" + pi + " langIdx=" + li + " measuredH=" + stSz.Height + " boxH=" + stateLbl.Height);
                }
                foreach (string fbKey in new[] { "fbNoGameRoot", "fbNoLauncher" }) {
                    string fbTxt = (string)tMethod.Invoke(p, new object[] { fbKey });
                    Size fbSz = TextRenderer.MeasureText(fbTxt, feedbackLbl.Font, new Size(feedbackLbl.Width, int.MaxValue),
                        TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                    Assert(fbSz.Height <= feedbackLbl.Height,
                        "Bottom feedback clipped for " + fbKey + " langIdx=" + li + " measuredH=" + fbSz.Height + " boxH=" + feedbackLbl.Height);
                }
            }
            gameRootOverrideField.SetValue(p, "");

            // Capture English screenshots for visual review
            langBox.SelectedIndex = 2; // English
            int[] enShotTabs = { 0, 1, 2, 3, 5, 6 };
            string[] enShotNames = { "panel_quick_en.png", "panel_match_en.png", "panel_armor_en.png", "panel_player_en.png", "panel_perf_en.png", "panel_spawn_en.png" };
            for (int si = 0; si < enShotTabs.Length; si++) {
                tabs.SelectedIndex = enShotTabs[si];
                if (enShotTabs[si] == 6) mode.SelectedIndex = 3;
                Application.DoEvents();
                using (var b = new Bitmap(p.Width, p.Height)) {
                    p.DrawToBitmap(b, new Rectangle(0, 0, p.Width, p.Height));
                    b.Save(Path.Combine(shotDir, enShotNames[si]));
                }
            }

            // Switch back to zh-CN for defaults & roundtrip tests
            langBox.SelectedIndex = 0;
            tabs.SelectedIndex = 0;
            Application.DoEvents();

            // 5. Verify save() writes ALL keys with exact defaults in expected order
            f.GetMethod("save", flags).Invoke(p, null);
            string iniDefault = File.ReadAllText(Path.Combine(root, "solo.ini"));
            Assert(iniDefault.Contains("Lang=zh-CN\r\nQuickMap=carentan\r\nQuickMode=war\r\nQuickAttacker=1\r\nQuickWeather=std\r\nQuickLaunchEnabled=1\r\nSkipIntroMovies=1\r\nFactionTeam1=0\r\nFactionTeam2=0"),
                "solo.ini missing Quick Play / Faction defaults in expected order");
            Assert(iniDefault.Contains("Difficulty=140\r\nBotFireRate=100\r\nAutoBurstInterval=4\r\nBotHealth=100\r\nBotAmmo=1\r\nAtAmmo=1\r\nForbidAiAtWeapons=0\r\nWarfare=0\r\nOffensive=0\r\nSkirmish=0\r\nCapture=0\r\nBotRespawn=5\r\nOffFlankGR=1\r\nOffFlankGRSec=300\r\nDefSpGrRespawn=1\r\nDefSpGrRespawnSec=120\r\nDefRearGrDist=100\r\nAllowBombTankDestroyGR=1"),
                "solo.ini missing Match/GR defaults (incl. DefRearGrDist=100) in expected order");
            Assert(iniDefault.Contains("TanksEnabled=1\r\nSpgEnabled=1\r\nTankIgnoreArmor=0"),
                "solo.ini missing Armor/SPG defaults");
            Assert(iniDefault.Contains("God=0\r\nPlayerTankGod=0"), "solo.ini missing God/PlayerTankGod defaults");
            Assert(iniDefault.Contains("Ammo=1\r\nTankAmmo=0"), "solo.ini missing Ammo/TankAmmo defaults");
            Assert(iniDefault.Contains("FreeRoles=1\r\nFreeTeamSwitch=1\r\nInstantFreeBuild=1\r\nFreeSatchelPlace=1\r\nCommander=1\r\nKeepOP=1"),
                "solo.ini missing Player Round 3 defaults (FreeTeamSwitch/InstantFreeBuild/FreeSatchelPlace)");
            Assert(iniDefault.Contains("MapEnemyInfantry=1\r\nMapEnemyVehicles=1\r\nMapEnemySpawns=1"),
                "solo.ini missing MapEnemy* defaults");

            // 5b. Performance presets sanity
            cPerfProfile.SelectedIndex = 5; // Extreme
            Application.DoEvents();
            Assert(cScreenPct.Value == 85 && cMapIconCull.Checked && cFarMarkerCull.Checked, "Extreme preset mismatch");
            cPerfProfile.SelectedIndex = 0; // Vanilla
            Application.DoEvents();
            Assert(cScreenPct.Value == 100 && !cMapIconCull.Checked && !cFarMarkerCull.Checked, "Vanilla preset mismatch");
            cPerfProfile.SelectedIndex = 2; // Balanced
            Application.DoEvents();

            // 6. Connect active match session & render all 8 zh-CN tabs
            File.WriteAllText(Path.Combine(root, "status.txt"), "TEST-2|0|Ready|foy_warfare|23|24|2|17|125, 5313, 17|3|7|1");
            File.WriteAllText(Path.Combine(root, "score.tsv"), "0\tPLAYER\t4\t1\t40\n1\t[BOT] AXIS-02\t0\t2\t0\n");
            for (int mi = 0; mi < 5; mi++) {
                mode.SelectedIndex = mi;
                Application.DoEvents();
                bool expectCoords = (mi == 4);
                Assert(xNum.Enabled == expectCoords && yNum.Enabled == expectCoords &&
                       zNum.Enabled == expectCoords && yawNum.Enabled == expectCoords,
                    "Coord controls enabled state wrong for spawn mode index=" + mi);
            }
            mode.SelectedIndex = 3; // Rear GR
            Application.DoEvents();

            for (int i = 0; i < tabs.TabCount; i++) {
                tabs.SelectedIndex = i;
                Application.DoEvents();
                tabs.SelectedTab.CreateControl();
                f.GetMethod("update", flags).Invoke(p, null);
                using (var b = new Bitmap(p.Width, p.Height)) {
                    p.DrawToBitmap(b, new Rectangle(0, 0, p.Width, p.Height));
                    b.Save(Path.Combine(shotDir, "panel" + i + ".png"));
                    if (i == 0) b.Save(Path.Combine(shotDir, "panel_quick_zh.png"));
                    if (i == 1) b.Save(Path.Combine(shotDir, "panel_match_zh.png"));
                    if (i == 2) b.Save(Path.Combine(shotDir, "panel_armor_zh.png"));
                    if (i == 3) b.Save(Path.Combine(shotDir, "panel_player_zh.png"));
                }
            }

            // Capture zh-CN Tank Battle Active & Zombie Active screenshots for visual inspection
            tabs.SelectedIndex = 0;
            btnModeTankBattle.PerformClick();
            Application.DoEvents();
            using (var b = new Bitmap(p.Width, p.Height)) {
                p.DrawToBitmap(b, new Rectangle(0, 0, p.Width, p.Height));
                b.Save(Path.Combine(shotDir, "panel_quick_tb_zh.png"));
            }
            btnModeZombie.PerformClick();
            Application.DoEvents();
            using (var b = new Bitmap(p.Width, p.Height)) {
                p.DrawToBitmap(b, new Rectangle(0, 0, p.Width, p.Height));
                b.Save(Path.Combine(shotDir, "panel_quick_zb_zh.png"));
            }
            btnModeNormal.PerformClick();
            cFastRep.Checked = false;
            Application.DoEvents();

            // 6b. In-match Quick Launch button must emit travel|<levelPath> via commands.txt AND must NOT leave stale quick_launch.txt behind
            tabs.SelectedIndex = 0;
            Application.DoEvents();
            var botCapSaveTimer = (System.Windows.Forms.Timer)f.GetField("botCapSaveTimer", flags).GetValue(p);
            var suppressField = f.GetField("suppressAutoSave", flags);
            var syncingPerfField = f.GetField("syncingPerf", flags);
            var syncingQuickField = f.GetField("syncingQuick", flags);
            Assert(((string)f.GetField("session", flags).GetValue(p)) == "TEST-2", "Expected active session TEST-2");

            // Plant a stale quick_launch.txt first to ensure in-match travel cleans it up (prevents MainMenu bounce-back)
            File.WriteAllText(tempQuickFile, "/Game/Maps/foy_warfare\r\n", new UTF8Encoding(false));
            cbQuickMap.SelectedIndex = elAlameinIdx;
            Application.DoEvents();
            cbQuickMode.SelectedIndex = 1; // off
            Application.DoEvents();
            cbQuickAttacker.SelectedIndex = 1; // Team 2 attacks -> elalamein_offensive_CW
            Application.DoEvents();
            btnQuickLaunch.PerformClick();
            Application.DoEvents();
            string cmdsAfterTravel = File.ReadAllText(Path.Combine(root, "commands.txt"));
            Assert(cmdsAfterTravel.Contains("TEST-2|") && cmdsAfterTravel.Contains("|travel|/Game/Maps/elalamein_offensive_CW\r\n"),
                "In-match btnQuickLaunch did not emit travel|/Game/Maps/elalamein_offensive_CW: " + cmdsAfterTravel);
            Assert(!File.Exists(tempQuickFile),
                "In-match btnQuickLaunch MUST NOT leave quick_launch.txt on disk (would bounce player back when leaving to MainMenu)");

            // Quick Play live auto-save + guards (QuickLaunchEnabled, SkipIntroMovies, FactionTeam1/2)
            botCapSaveTimer.Stop();
            cQuickEn.Checked = false;
            Application.DoEvents();
            Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm on QuickLaunchEnabled change");
            botCapSaveTimer.Stop();
            suppressField.SetValue(p, true);
            cQuickEn.Checked = true;
            Application.DoEvents();
            Assert(!botCapSaveTimer.Enabled, "suppressAutoSave must guard QuickLaunchEnabled");
            suppressField.SetValue(p, false);
            syncingQuickField.SetValue(p, true);
            cFacT1.SelectedIndex = 3;
            Application.DoEvents();
            Assert(!botCapSaveTimer.Enabled, "syncingQuick must guard FactionTeam1");
            syncingQuickField.SetValue(p, false);
            cFacT1.SelectedIndex = 0;
            botCapSaveTimer.Stop();

            // Tab 1 (Match & Timers): DefRearGrDist + AllowBombTankDestroyGR + HideToGame commit flush
            tabs.SelectedIndex = 1;
            Application.DoEvents();
            botCapSaveTimer.Stop();
            cDefRearGrDist.Value = 160;
            Application.DoEvents();
            Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm on DefRearGrDist change");
            botCapSaveTimer.Stop();
            suppressField.SetValue(p, true);
            cDefRearGrDist.Value = 120;
            Application.DoEvents();
            Assert(!botCapSaveTimer.Enabled, "suppressAutoSave must guard DefRearGrDist");
            suppressField.SetValue(p, false);
            syncingPerfField.SetValue(p, true);
            cDefRearGrDist.Value = 100;
            Application.DoEvents();
            Assert(!botCapSaveTimer.Enabled, "syncingPerf must guard DefRearGrDist");
            syncingPerfField.SetValue(p, false);

            // HideToGame() manual typing flush on Offensive NumericUpDown
            cOffensive.Value = 10;
            botCapSaveTimer.Stop();
            cOffensive.Focus();
            Application.DoEvents();
            TextBox offEdit = null;
            foreach (Control child in cOffensive.Controls) {
                if (child is TextBox) { offEdit = (TextBox)child; break; }
            }
            Assert(offEdit != null, "Could not locate inner TextBox of Offensive NumericUpDown");
            offEdit.Text = "25";
            f.GetMethod("HideToGame", flags).Invoke(p, null);
            Assert(!botCapSaveTimer.Enabled && cOffensive.Value == 25, "HideToGame() failed to commit Offensive=25");
            Assert(File.ReadAllText(Path.Combine(root, "solo.ini")).Contains("Offensive=25"), "HideToGame() did not flush Offensive=25");

            // Tab 2 (Armor): clear_tanks + ArmorBalance immediate save + SpgEnabled live auto-save
            tabs.SelectedIndex = 2;
            Application.DoEvents();
            Assert(btnClearTanks.Enabled, "btnClearTanks must be enabled in active session");
            btnClearTanks.PerformClick();
            Application.DoEvents();
            Assert(cTanksEnabled.Checked == true, "Clicking Delete All Tanks MUST NOT disable TanksEnabled");
            Assert(File.ReadAllText(Path.Combine(root, "commands.txt")).Contains("|clear_tanks\r\n"), "clear_tanks command missing");

            // Tab 3 (Player): FreeTeamSwitch, InstantFreeBuild, FreeSatchelPlace live auto-save + guards + Map Intel all-off/all-on
            tabs.SelectedIndex = 3;
            Application.DoEvents();
            foreach (string pk in new[] { "FreeTeamSwitch", "InstantFreeBuild", "FreeSatchelPlace", "PlayerTankGod" }) {
                var cb = (CheckBox)controls[pk];
                bool orig = cb.Checked;
                botCapSaveTimer.Stop();
                cb.Checked = !orig;
                Application.DoEvents();
                Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm for " + pk);
                botCapSaveTimer.Stop();
                suppressField.SetValue(p, true);
                cb.Checked = orig;
                Application.DoEvents();
                Assert(!botCapSaveTimer.Enabled, "suppressAutoSave must guard " + pk);
                suppressField.SetValue(p, false);
                syncingPerfField.SetValue(p, true);
                cb.Checked = !orig;
                Application.DoEvents();
                Assert(!botCapSaveTimer.Enabled, "syncingPerf must guard " + pk);
                cb.Checked = orig;
                syncingPerfField.SetValue(p, false);
            }
            btnMapAllOff.PerformClick();
            Application.DoEvents();
            Assert(!cMapInf.Checked && !cMapVeh.Checked && !cMapSpawns.Checked, "btnMapAllOff failed");
            btnMapAllOn.PerformClick();
            Application.DoEvents();
            Assert(cMapInf.Checked && cMapVeh.Checked && cMapSpawns.Checked, "btnMapAllOn failed");

            // Tab 6 (Spawner) & Tab 7 (Scoreboard)
            if (modelCb.Items.Count > 0) {
                tabs.SelectedIndex = 6;
                Application.DoEvents();
                sideCb.SelectedIndex = 1;
                mode.SelectedIndex = 3;
                Application.DoEvents();
                spawnBtn.PerformClick();
                Assert(File.ReadAllText(Path.Combine(root, "commands.txt")).Contains("|1|reargr|"), "reargr spawn missing");
            }
            f.GetMethod("send", flags).Invoke(p, new object[] { "spawn|bp_tiger_c|1|reargr|0|0|0|1|0" });
            var grid = (DataGridView)f.GetField("grid", flags).GetValue(p);
            Assert(grid.Rows.Count == 2, "Scoreboard row count mismatch");

            // 7. Non-default save & reload round-trip covering ALL Round 1 + Round 3 keys
            int stalingradIdx = -1;
            for (int qi = 0; qi < FieldPanel.QuickMaps.Length; qi++) {
                if (FieldPanel.QuickMaps[qi].Key == "stalingrad") stalingradIdx = qi;
            }
            Assert(stalingradIdx >= 0, "Missing stalingrad in QuickMaps");
            cbQuickMap.SelectedIndex = stalingradIdx;
            Application.DoEvents();
            cbQuickMode.SelectedIndex = 1; // off
            Application.DoEvents();
            cbQuickAttacker.SelectedIndex = 1; // Team 2 (RUS) attacks -> STA_L_1942_OffensiveRUS
            Application.DoEvents();
            cQuickEn.Checked = false;
            cSkipIntro.Checked = false;
            tabs.SelectedIndex = 0;
            Application.DoEvents();
            cFacT1.SelectedIndex = 4; // GB
            cFacT2.SelectedIndex = 3; // RUS
            btnModeTankBattle.PerformClick();
            Application.DoEvents();
            cTbDiff.SelectedIndex = 2; // Hard (Hull Lock)
            cTbBaseT1.Value = 25;      // Asymmetric Team 1 > 10 tanks!
            cTbBaseT2.Value = 12;      // Asymmetric Team 2!
            cTbMax.Value = 40;
            cTbSpg.Checked = true;
            cTbRecon.Checked = true;
            cTbLight.Checked = false;
            cTbMed.Checked = false;
            cTbHeavy.Checked = false;
            cFriendly.Value = 320;
            cEnemy.Value = 280;
            cBotFireRate.Value = 225;
            cAutoBurst.SelectedIndex = 7;
            cBotAmmo.SelectedIndex = 2;
            cAtAmmo.SelectedIndex = 0;
            cForbidAiAt.Checked = true;
            cWarfare.Value = 45;
            cOffensive.Value = 25;
            cSkirmish.Value = 15;
            cCapture.Value = 30;
            cOffFlankGR.Checked = false;
            cOffFlankGRSec.Value = 450;
            cDefSpGrRespawn.Checked = false;
            cDefSpGrRespawnSec.Value = 240;
            cDefRearGrDist.Value = 180;
            cAllowBombTankDestroyGR.Checked = false;
            cSpgEnabled.Checked = false;
            cIgnore.Checked = true;
            cTier.SelectedIndex = 5;
            cRespawn.Value = 240;
            cMaxTeam.Value = 3;
            cMaxGlobal.Value = 6;
            cArmorBalance.Checked = false;
            cBalanceScore.Value = 9;
            cCmdMaxStrikes.Value = 50;
            cPlayerTankGod.Checked = true;
            cTankAmmo.SelectedIndex = 2;
            cFreeTeamSwitch.Checked = false;
            cInstantFreeBuild.Checked = false;
            cFreeSatchelPlace.Checked = false;
            cScreenPct.Value = 75;
            cMapIconCull.Checked = false;
            cFarMarkerCull.Checked = true;
            cMapInf.Checked = false;
            cMapVeh.Checked = true;
            cMapSpawns.Checked = false;
            Application.DoEvents();
            f.GetMethod("save", flags).Invoke(p, null);
            string iniMod = File.ReadAllText(Path.Combine(root, "solo.ini"));
            Assert(iniMod.Contains("QuickMap=stalingrad\r\nQuickMode=off\r\nQuickAttacker=2\r\nQuickWeather=std\r\nQuickLaunchEnabled=0\r\nSkipIntroMovies=0\r\nFactionTeam1=4\r\nFactionTeam2=3"),
                "Modified Quick Play / Faction values missing from solo.ini");
            Assert(iniMod.Contains("TankBattleMode=1") && iniMod.Contains("TankBattleDifficulty=2") &&
                   iniMod.Contains("TankBattleBaseTanksTeam1=25") && iniMod.Contains("TankBattleBaseTanksTeam2=12") &&
                   iniMod.Contains("TankBattleBaseTanks=18") && iniMod.Contains("TankBattleMaxTanks=40") &&
                   iniMod.Contains("TankBattleAllowSpg=1") && iniMod.Contains("TankBattleAllowRecon=1") &&
                   iniMod.Contains("TankBattleAllowLight=0") && iniMod.Contains("TankBattleAllowMedium=0") &&
                   iniMod.Contains("TankBattleAllowHeavy=0") &&
                   iniMod.Contains("Friendly=320") && iniMod.Contains("Enemy=280"),
                "Modified Tank Battle asymmetric T1/T2 / vehicle types / unlimited bots missing from solo.ini");
            Assert(iniMod.Contains("DefRearGrDist=180\r\nAllowBombTankDestroyGR=0"),
                "Modified DefRearGrDist=180 / AllowBombTankDestroyGR=0 missing from solo.ini");
            Assert(iniMod.Contains("FreeTeamSwitch=0\r\nInstantFreeBuild=0\r\nFreeSatchelPlace=0"),
                "Modified FreeTeamSwitch/InstantFreeBuild/FreeSatchelPlace=0 missing from solo.ini");

            // 8. UE4SS-settings.ini comment-preserving debug toggle round-trip
            Assert(hookKeys.Length == 10, "Expected 10 UE4SS hook keys");
            chkUe4ssDebug.Checked = true;
            Application.DoEvents();
            string ueOn = File.ReadAllText(tempUe4ssIni);
            Assert(FieldPanel.ReadUe4ssDebugMode(tempUe4ssIni) == true, "ReadUe4ssDebugMode enable failed");
            Assert(ueOn.Contains("GuiConsoleEnabled = 1 ; inline comment kept"), "UE4SS inline comment lost");
            chkUe4ssDebug.Checked = false;
            Application.DoEvents();
            Assert(FieldPanel.ReadUe4ssDebugMode(tempUe4ssIni) == false, "ReadUe4ssDebugMode disable failed");
            chkUe4ssDebug.Checked = true;
            Application.DoEvents();
        }

        // Reload in a fresh FieldPanel instance to prove loadSettings() restores all Round 1 + Round 3 keys
        using (Form p2 = (Form)Activator.CreateInstance(f, flags, null, new object[] { root }, null)) {
            var fp2 = (FieldPanel)p2;
            var c2 = (Dictionary<string, Control>)f.GetField("controls", flags).GetValue(p2);
            var chkUe2 = (CheckBox)f.GetField("chkUe4ssDebug", flags).GetValue(p2);
            Assert(fp2.ResolvedQuickLayerPath() == "/Game/_BNW/Maps/RUS/STA_L_1942/STA_L_1942_OffensiveRUS",
                "Reload Quick Play layer mismatch: " + fp2.ResolvedQuickLayerPath());
            Assert(((CheckBox)c2["QuickLaunchEnabled"]).Checked == false, "Reload QuickLaunchEnabled=0 failed");
            Assert(((CheckBox)c2["SkipIntroMovies"]).Checked == false, "Reload SkipIntroMovies=0 failed");
            Assert(((ComboBox)c2["FactionTeam1"]).SelectedIndex == 4, "Reload FactionTeam1=4 failed");
            Assert(((ComboBox)c2["FactionTeam2"]).SelectedIndex == 3, "Reload FactionTeam2=3 failed");
            Assert(((CheckBox)c2["TankBattleMode"]).Checked == true, "Reload TankBattleMode=1 failed");
            Assert(((ComboBox)c2["TankBattleDifficulty"]).SelectedIndex == 2, "Reload TankBattleDifficulty=2 failed");
            Assert(((NumericUpDown)c2["TankBattleBaseTanksTeam1"]).Value == 25, "Reload TankBattleBaseTanksTeam1=25 failed");
            Assert(((NumericUpDown)c2["TankBattleBaseTanksTeam2"]).Value == 12, "Reload TankBattleBaseTanksTeam2=12 failed");
            Assert(((NumericUpDown)c2["TankBattleMaxTanks"]).Value == 40, "Reload TankBattleMaxTanks=40 failed");
            Assert(((CheckBox)c2["TankBattleAllowSpg"]).Checked == true, "Reload TankBattleAllowSpg=1 failed");
            Assert(((CheckBox)c2["TankBattleAllowRecon"]).Checked == true, "Reload TankBattleAllowRecon=1 failed");
            Assert(((CheckBox)c2["TankBattleAllowLight"]).Checked == false, "Reload TankBattleAllowLight=0 failed");
            Assert(((CheckBox)c2["TankBattleAllowMedium"]).Checked == false, "Reload TankBattleAllowMedium=0 failed");
            Assert(((CheckBox)c2["TankBattleAllowHeavy"]).Checked == false, "Reload TankBattleAllowHeavy=0 failed");
            Assert(((NumericUpDown)c2["Friendly"]).Value == 320, "Reload Friendly=320 failed");
            Assert(((NumericUpDown)c2["Enemy"]).Value == 280, "Reload Enemy=280 failed");
            Assert(((NumericUpDown)c2["DefRearGrDist"]).Value == 180, "Reload DefRearGrDist=180 failed");
            Assert(((CheckBox)c2["AllowBombTankDestroyGR"]).Checked == false, "Reload AllowBombTankDestroyGR=0 failed");
            Assert(((CheckBox)c2["FreeTeamSwitch"]).Checked == false, "Reload FreeTeamSwitch=0 failed");
            Assert(((CheckBox)c2["InstantFreeBuild"]).Checked == false, "Reload InstantFreeBuild=0 failed");
            Assert(((CheckBox)c2["FreeSatchelPlace"]).Checked == false, "Reload FreeSatchelPlace=0 failed");
            Assert(((NumericUpDown)c2["BotFireRate"]).Value == 225, "Reload BotFireRate=225 failed");
            Assert(((ComboBox)c2["AutoBurstInterval"]).SelectedIndex == 7, "Reload AutoBurstInterval=7 failed");
            Assert(((CheckBox)c2["ForbidAiAtWeapons"]).Checked == true && !((ComboBox)c2["AtAmmo"]).Enabled, "Reload ForbidAiAtWeapons failed");
            Assert(((CheckBox)c2["DefSpGrRespawn"]).Checked == false && !((NumericUpDown)c2["DefSpGrRespawnSec"]).Enabled, "Reload DefSpGrRespawn failed");
            Assert(((CheckBox)c2["SpgEnabled"]).Checked == false, "Reload SpgEnabled=0 failed");
            Assert(((CheckBox)c2["PlayerTankGod"]).Checked == true && ((ComboBox)c2["TankAmmo"]).SelectedIndex == 2, "Reload PlayerTankGod/TankAmmo failed");
            Assert(((NumericUpDown)c2["PerfScreenPct"]).Value == 75, "Reload PerfScreenPct=75 failed");
            Assert(chkUe2.Checked == true, "Reload chkUe4ssDebug failed");
        }

        // 9. Boundary & OOB clamping tests (incl. DefRearGrDist, FactionTeam1/2, QuickMap/Mode/Attacker/Weather)
        string clampOobDir = Path.Combine(root, "clamp_oob");
        Directory.CreateDirectory(clampOobDir);
        File.WriteAllText(Path.Combine(clampOobDir, "solo.ini"),
            "[Solo]\r\nLang=en\r\nQuickMap=bogus_map\r\nQuickMode=bogus_mode\r\nQuickAttacker=99\r\nQuickWeather=bogus_wth\r\n" +
            "FactionTeam1=99\r\nFactionTeam2=-5\r\nTankBattleBaseTanksTeam1=0\r\nTankBattleBaseTanksTeam2=-3\r\nTankBattleMaxTanks=-5\r\nTankBattleDifficulty=99\r\nTankBattleAllowSpg=0\r\nTankBattleAllowRecon=0\r\nTankBattleAllowLight=0\r\nTankBattleAllowMedium=0\r\nTankBattleAllowHeavy=0\r\nDefRearGrDist=5\r\nCmdMaxStrikes=999\r\nOffFlankGRSec=5\r\nDefSpGrRespawnSec=5\r\nTankAmmo=99\r\n",
            new UTF8Encoding(false));
        using (Form pOob = (Form)Activator.CreateInstance(f, flags, null, new object[] { clampOobDir }, null)) {
            var fpOob = (FieldPanel)pOob;
            var cOob = (Dictionary<string, Control>)f.GetField("controls", flags).GetValue(pOob);
            Assert(fpOob.ResolvedQuickLayerPath() == "/Game/Maps/carentan_warfare",
                "Invalid QuickMap/Mode/Weather must fall back to /Game/Maps/carentan_warfare, got " + fpOob.ResolvedQuickLayerPath());
            Assert(((ComboBox)cOob["FactionTeam1"]).SelectedIndex == 6, "Clamp FactionTeam1=99 -> 6 failed");
            Assert(((ComboBox)cOob["FactionTeam2"]).SelectedIndex == 0, "Clamp FactionTeam2=-5 -> 0 failed");
            Assert(((NumericUpDown)cOob["TankBattleBaseTanksTeam1"]).Value == 1, "Clamp TankBattleBaseTanksTeam1=0 -> 1 failed");
            Assert(((NumericUpDown)cOob["TankBattleBaseTanksTeam2"]).Value == 1, "Clamp TankBattleBaseTanksTeam2=-3 -> 1 failed");
            Assert(((NumericUpDown)cOob["TankBattleMaxTanks"]).Value == 0, "Clamp TankBattleMaxTanks=-5 -> 0 failed");
            Assert(((ComboBox)cOob["TankBattleDifficulty"]).SelectedIndex == 2, "Clamp TankBattleDifficulty=99 -> 2 failed");
            Assert(((CheckBox)cOob["TankBattleAllowSpg"]).Checked && ((CheckBox)cOob["TankBattleAllowRecon"]).Checked &&
                   ((CheckBox)cOob["TankBattleAllowLight"]).Checked && ((CheckBox)cOob["TankBattleAllowMedium"]).Checked &&
                   ((CheckBox)cOob["TankBattleAllowHeavy"]).Checked,
                "Hand-edited all-0 TankBattleAllow* in solo.ini MUST auto-restore all 5 checked (>= 1 required)");
            Assert(((NumericUpDown)cOob["DefRearGrDist"]).Value == 30, "Clamp DefRearGrDist=5 -> 30 failed");
            Assert(((NumericUpDown)cOob["CmdMaxStrikes"]).Value == 50, "Clamp CmdMaxStrikes=999 -> 50 failed");
            Assert(((NumericUpDown)cOob["OffFlankGRSec"]).Value == 30, "Clamp OffFlankGRSec=5 -> 30 failed");
            Assert(((NumericUpDown)cOob["DefSpGrRespawnSec"]).Value == 30, "Clamp DefSpGrRespawnSec=5 -> 30 failed");
            Assert(((ComboBox)cOob["TankAmmo"]).SelectedIndex == 2, "Clamp TankAmmo=99 -> 2 failed");
        }

        string clampHighDir = Path.Combine(root, "clamp_high");
        Directory.CreateDirectory(clampHighDir);
        File.WriteAllText(Path.Combine(clampHighDir, "solo.ini"),
            "[Solo]\r\nLang=en\r\nTankBattleBaseTanksTeam1=5000\r\nTankBattleBaseTanksTeam2=4000\r\nTankBattleMaxTanks=5000\r\nTankBattleDifficulty=-1\r\nDefRearGrDist=999\r\nCmdMaxStrikes=0\r\nOffFlankGRSec=1500\r\nDefSpGrRespawnSec=1500\r\nTankAmmo=-1\r\n",
            new UTF8Encoding(false));
        using (Form pHigh = (Form)Activator.CreateInstance(f, flags, null, new object[] { clampHighDir }, null)) {
            var cHigh = (Dictionary<string, Control>)f.GetField("controls", flags).GetValue(pHigh);
            Assert(((NumericUpDown)cHigh["TankBattleBaseTanksTeam1"]).Value == 999, "Clamp TankBattleBaseTanksTeam1=5000 -> 999 failed");
            Assert(((NumericUpDown)cHigh["TankBattleBaseTanksTeam2"]).Value == 999, "Clamp TankBattleBaseTanksTeam2=4000 -> 999 failed");
            Assert(((NumericUpDown)cHigh["TankBattleMaxTanks"]).Value == 999, "Clamp TankBattleMaxTanks=5000 -> 999 failed");
            Assert(((ComboBox)cHigh["TankBattleDifficulty"]).SelectedIndex == 0, "Clamp TankBattleDifficulty=-1 -> 0 failed");
            Assert(((NumericUpDown)cHigh["DefRearGrDist"]).Value == 300, "Clamp DefRearGrDist=999 -> 300 failed");
            Assert(((NumericUpDown)cHigh["CmdMaxStrikes"]).Value == 1, "Clamp CmdMaxStrikes=0 -> 1 failed");
            Assert(((NumericUpDown)cHigh["OffFlankGRSec"]).Value == 900, "Clamp OffFlankGRSec=1500 -> 900 failed");
            Assert(((NumericUpDown)cHigh["DefSpGrRespawnSec"]).Value == 900, "Clamp DefSpGrRespawnSec=1500 -> 900 failed");
            Assert(((ComboBox)cHigh["TankAmmo"]).SelectedIndex == 0, "Clamp TankAmmo=-1 -> 0 failed");
        }

        // 10. Legacy solo.ini (omitting all Round 3 + Round 1 keys) falls back cleanly to defaults
        string legacyDir = Path.Combine(root, "legacy_upgrade");
        Directory.CreateDirectory(legacyDir);
        File.WriteAllText(Path.Combine(legacyDir, "solo.ini"),
            "[Solo]\r\nLang=zh-CN\r\nTankBattleBaseTanks=7\r\nMapEnemyVehicles=0\r\nMapEnemySpawns=1\r\n",
            new UTF8Encoding(false));
        using (Form pLegacy = (Form)Activator.CreateInstance(f, flags, null, new object[] { legacyDir }, null)) {
            var fpLeg = (FieldPanel)pLegacy;
            var cLeg = (Dictionary<string, Control>)f.GetField("controls", flags).GetValue(pLegacy);
            Assert(((NumericUpDown)cLeg["TankBattleBaseTanksTeam1"]).Value == 7 &&
                   ((NumericUpDown)cLeg["TankBattleBaseTanksTeam2"]).Value == 7,
                "Legacy TankBattleBaseTanks=7 must seed both Team1=7 and Team2=7");
            Assert(fpLeg.ResolvedQuickLayerPath() == "/Game/Maps/carentan_warfare", "Legacy default Quick layer failed");
            Assert(((CheckBox)cLeg["QuickLaunchEnabled"]).Checked == true, "Legacy default QuickLaunchEnabled must be true");
            Assert(((CheckBox)cLeg["SkipIntroMovies"]).Checked == true, "Legacy default SkipIntroMovies must be true");
            Assert(((ComboBox)cLeg["FactionTeam1"]).SelectedIndex == 0, "Legacy default FactionTeam1 must be 0");
            Assert(((ComboBox)cLeg["FactionTeam2"]).SelectedIndex == 0, "Legacy default FactionTeam2 must be 0");
            Assert(((NumericUpDown)cLeg["DefRearGrDist"]).Value == 100, "Legacy default DefRearGrDist must be 100");
            Assert(((CheckBox)cLeg["AllowBombTankDestroyGR"]).Checked == true, "Legacy default AllowBombTankDestroyGR must be true");
            Assert(((CheckBox)cLeg["FreeTeamSwitch"]).Checked == true, "Legacy default FreeTeamSwitch must be true");
            Assert(((CheckBox)cLeg["InstantFreeBuild"]).Checked == true, "Legacy default InstantFreeBuild must be true");
            Assert(((CheckBox)cLeg["FreeSatchelPlace"]).Checked == true, "Legacy default FreeSatchelPlace must be true");
            Assert(((CheckBox)cLeg["SpgEnabled"]).Checked == true, "Legacy default SpgEnabled must be true");
            Assert(((CheckBox)cLeg["ForbidAiAtWeapons"]).Checked == false, "Legacy default ForbidAiAtWeapons must be false");
            Assert(((CheckBox)cLeg["PlayerTankGod"]).Checked == false, "Legacy default PlayerTankGod must be false");
            Assert(((ComboBox)cLeg["TankAmmo"]).SelectedIndex == 0, "Legacy default TankAmmo must be 0");
            Assert(((CheckBox)cLeg["MapEnemyInfantry"]).Checked == true && !((CheckBox)cLeg["MapEnemyVehicles"]).Checked && ((CheckBox)cLeg["MapEnemySpawns"]).Checked,
                "Legacy MapEnemy* load mismatch");
        }

        // 11. SettingsGuard C# pre-launch crash/EULA recovery unit test
        string sgDir = Path.Combine(root, "settings_guard_cs");
        string sgCfg = Path.Combine(sgDir, @"Config\WindowsNoEditor");
        Directory.CreateDirectory(sgCfg);
        string sgGus = Path.Combine(sgCfg, "GameUserSettings.ini");
        string sgInp = Path.Combine(sgCfg, "Input.ini");
        string goodGus =
            "[/Script/HLL.ShooterGameUserSettings]\r\nLastSeenEULAVersion=1\r\nHLLSettingsVersion=10\r\n" +
            "ResolutionSizeX=1920\r\nResolutionSizeY=1080\r\nMasterVolume=0.800000\r\n" +
            "MouseSensitivity=0.250000\r\nFieldOfView=90.000000\r\n" + new string(' ', 260) + "\r\n";
        string goodInp =
            "[/Script/Engine.InputSettings]\r\nActionMappings=(ActionName=\"Fire\",Key=LeftMouseButton)\r\n" +
            "AxisMappings=(AxisName=\"MoveForward\",Scale=1.0,Key=W)\r\n";
        File.WriteAllText(sgGus, goodGus, new UTF8Encoding(false));
        File.WriteAllText(sgInp, goodInp, new UTF8Encoding(false));
        FieldPanel.EnsureHllUserSettingsGuard(sgDir);
        string sgGusBak = Path.Combine(sgCfg, @"_HLLOfflineBackup\GameUserSettings.ini.bak");
        Assert(File.Exists(sgGusBak), "C# SettingsGuard did not create GameUserSettings.ini.bak");
        // Corrupt live files (0-byte + EULA reset) -> must restore intact!
        File.WriteAllText(sgGus, goodGus.Replace("LastSeenEULAVersion=1", "LastSeenEULAVersion=0"), new UTF8Encoding(false));
        File.WriteAllBytes(sgInp, new byte[0]);
        FieldPanel.EnsureHllUserSettingsGuard(sgDir);
        Assert(File.ReadAllText(sgGus, new UTF8Encoding(false)) == goodGus, "C# SettingsGuard failed to restore EULA=0 reset GameUserSettings.ini");
        Assert(File.ReadAllText(sgInp, new UTF8Encoding(false)) == goodInp, "C# SettingsGuard failed to restore 0-byte Input.ini");

        Console.WriteLine("PASS: 8 tabs (RowCount==1 across 8 langs), Steam+Epic dual-platform (GameProcessNames, DetectGamePlatform incl. Chinese path, ValidateLaunchEnvironment, 8x4 banner/feedback 0-clip), 15 maps / 89 layers 1-to-1 with main.lua + all reachable via cascaded UI, Driel UK attacker, FactionTeam1/2 + presets + Swap + Civil War badge, Game.ini comment-preserving roundtrip, quick_launch.txt + live travel|, DefRearGrDist/AllowBombTankDestroyGR/FreeTeamSwitch/InstantFreeBuild/FreeSatchelPlace, TankBattle T1/T2 asymmetric counts + C# SettingsGuard, 0-overlap/0-clip layout across all 8 tabs & 8 langs, save/reload/clamp/legacy/UE4SS roundtrip");
    }
}
